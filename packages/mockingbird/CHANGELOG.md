## 1.0.1

- On Android, apps that compile against SDK 36, the default in a new Flutter 3.50 app, build without changes. Versions 0.1.0 and 1.0.0 needed `compileSdk = 37` in the app.

## 1.0.0

- The first stable version. From here on, a change that breaks the Dart API or the C ABI means 2.0.0. New event types can still arrive in minor versions, so give a `switch` over `MockingbirdEvent` a `_` case.
- Coming from 0.1.0, the last version on pub.dev? [Upgrading from 0.1.0](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md#upgrading-from-010) lists what to check. The versions in between, 0.2.0 to 0.6.1, were never on pub.dev; their changes are below.
- The engine is the one in 0.6.1.

## 0.6.1

- On Android a player that was paused and quickly resumed could stop working: `resume` failed with a backend error, and kept failing until the player was recreated. Android sometimes goes on reporting a stopped stream as running and refuses to start it, so the player now opens a new one.
- `stop` and audio pushed by the host can no longer wait forever on a worker that missed its wakeup. The worker slept through libc++'s `std::atomic::wait`, which can lose one (llvm.org/PR109290); it now sleeps on the platform's own semaphore, at the same latency and CPU cost. An older build hung in a benchmark in just this way; it never happened again in 79 million tries, so the cause is likely rather than proven.
- The README starts from what the package does and how to use it. The details moved to a [Flutter guide](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md) and a [comparison](https://github.com/Crdzbird/MockingBird/blob/main/docs/comparison.md), and the project has a logo.
- The comparison with other packages is measured again, with their current versions, and against 0.2.3 and the last commit named Auris.

## 0.6.0

- On Android, Linux and Windows noise suppression costs much less: 0.64% of an M3 Max core instead of 2.25%, and everything on with Opus 2.9% instead of 4.5%. On the x86 machines of our CI it costs about a quarter of what it did on Windows and half on Linux. RNNoise now runs the int8 version of its weights there, as it already did on iOS and macOS, and the output is as good: the same SI-SDR to 0.01 dB on noisy LibriSpeech at 10, 5 and 0 dB.
- The native library is about 4 MB smaller on Android, Linux and Windows, and each web module is 4 MB smaller, because the float copy of those weights is gone.
- On x86 desktops and emulators RNNoise picks SSE4.1 or AVX2 kernels when the engine starts.
- The resamplers around RNNoise are 3.5 times faster.
- On the web, capture no longer drops its place between blocks when the browser opens the microphone at 44.1, 48 or 96 kHz instead of 16 kHz. Recordings made that way ran up to 3% long, with small jumps between blocks.
- `pushPcm` and `readPcm` allocate nothing in native memory once warm.

## 0.5.0

- With live capture, sound classification and speaker verification run on a thread of their own, so packets no longer wait behind them. The 99th percentile of a packet's delay with YAMNet on fell from 18 ms to about 1 ms on an M3 Max. `SPEAKER` events can now arrive shortly after `SEGMENT_END`; they still come from the worker and `stop` waits for them. Audio pushed by the host is processed as before, so offline output is unchanged.
- The neural voice detector opens speech on one window when the model is at least 90% sure, 13 ms sooner on average with 0.4% more false starts in noise.
- The capture worker asks the system for an audio thread's priority and wakes only when a whole frame has arrived.
- `MockingbirdCapturePerformance` now works on iOS and macOS: 5 ms buffers with `lowLatency`, 60 ms with `powerSaving`.
- On the web, events and packets arrive right after each chunk of audio instead of on a 50 ms timer, and playback runs 40 to 250 ms ahead, depending on the page, instead of always 120 ms.

## 0.4.0

- Silero VAD 6.3 replaces 6.2. On `bench/accuracy` it scores the same or higher F1 at every noise level and calls 29% of loud noise speech instead of 34%, at the same threshold. It costs 0.35% of an M3 Max core instead of 0.44%, and the bundled model is 2.2 MB instead of 3.4 MB. A 6.2 model an app brings itself still loads.
- The reduced ONNX Runtime is 1.32.0, with CocoaPods too.
- Vendored libraries: miniaudio 0.11.26 and PFFFT 1.3.2. Oboe is 1.11.2.
- The example builds with Android Gradle plugin 9.4.1 and Gradle 9.9.4, and uses flutter_bloc 9.1.4, material_ui 1.14.0 and permission_handler 13.1.1.

## 0.3.0

- The documentation is split: the repository README is a short entry point, with architecture, building, models, platforms, performance and contributing pages under `docs/`.
- CI runs the example's integration tests on an Android emulator and an iOS simulator, and the web tests in Chrome.
- The engine is easier to follow: its shared state is grouped by concern under `src/state/`, the C ABI has one exception boundary (`src/api/guarded.hpp`), and the build rules are small modules shared by every platform build. The C ABI and the audio it produces are unchanged.
- A call that runs out of memory now always reports `MOCKINGBIRD_ERR_NO_MEMORY`; most used to report `MOCKINGBIRD_ERR_INTERNAL`.

## 0.2.3

- Capture keeps real time on Android while the camera runs. Capture used Oboe's `LowLatency` mode; on a Pixel 7 Pro (Android 17) running the camera at the same time, the audio DSP stalled (`IsochronousClockModel ... VERY LATE! Force window jump` in logcat) and only about a quarter of the audio arrived: 2743 live packets in 244 s, covering 62 s of sound, in bursts 350 to 650 ms apart. The new `MockingbirdPerformanceConfig.capture` (`MockingbirdCapturePerformance.normal`, `lowLatency`, `powerSaving`) chooses the mode, and the default `normal` uses Oboe's `PerformanceMode::None`, the regular input path. `lowLatency` restores the old behaviour. Linux and Windows map it to miniaudio's profiles; iOS, macOS and the web ignore it. It cannot change on a running engine.
- `stats.capture.gaps` and `stats.capture.gapTime` count audio the platform never delivered, so a stalled DSP or a late callback no longer goes unseen. The default PCM ring (`MockingbirdQueueConfig.pcmRingFrames`) grows from 16384 to 32768 samples, two seconds at 16 kHz.
- Fixes a crash on Android, iOS, macOS, Linux and Windows when the isolate that started an engine went away without `dispose`, for example on a hot restart or when the Flutter engine was destroyed: the isolate freed its wake `NativeCallable`, and the engine's worker then called it (`Callback invoked after it has been deleted`, from `notify_host` in `PacketEmitter::commit`). The engine now posts its wakes and lifecycle results to a `RawReceivePort` and never calls Dart code, so a dead isolate leaves only a closed port. `stop`, `stopAsync` and `dispose` also release the wake before checking the stop's status, so a failed stop no longer leaves it registered.

## 0.2.2

- `MockingbirdPlayer.start`, `pause`, `resume` and `stop` no longer block the calling isolate while the output opens or closes. The native work runs on the player's own thread and the returned Future completes when it is done; the signatures are unchanged. On an iOS 27.2 simulator the first `start` in a process used to hold the isolate for 127 to 245 ms and now holds it for 5 to 6 ms; on an Android 36 emulator, 36 to 109 ms before and 8 to 36 ms now.
- The player runs its lifecycle calls in the order they are made. A `stop` made while `start` is still opening the output now runs once it is open; before, it returned at once and the start then left the player running. A `pause` or `resume` made during `start` runs after it, two overlapping `start` calls open the output once, and `dispose` waits for whatever is pending. Packets pushed before `start` completes are queued and play once the output runs.
- `MockingbirdEngine.startAsync` and `stopAsync` open and close the microphone on the engine's own thread and complete once capture runs, or has stopped and its last events are drained. On an iOS 27.2 simulator `start` holds the isolate for about 190 ms and `stop` for 34 to 176 ms; `startAsync` and `stopAsync` hold it for 6 ms at most. `start` and `stop` are unchanged and still block.
- `dispose` on a player or an engine releases the output or the microphone on the native thread before destroying, so it no longer blocks either. On a Pixel 7 Pro (Android 17) a player's `dispose` held the isolate for 106 to 108 ms and now 1 to 3 ms, and an engine's for 133 to 137 ms and now 4 to 14 ms. There, `start` on a capture engine holds it for 165 to 209 ms and `startAsync` for 1 to 7 ms.
- The example app imports `package:material_ui`, which Flutter 3.50 replaces `package:flutter/material.dart` with, and builds with Android Gradle Plugin 9.3.1 and its built-in Kotlin, so it needs Flutter 3.47 or later. The packages themselves still support Flutter 3.44.

## 0.2.1

- `MockingbirdEngine.create` throws a `MockingbirdException` with `unsupported` for Opus or Ogg Opus with `frameMs: 30`. Opus has no 30 ms frame, so such an engine used to start and emit no packets. Opus takes 10 or 20 ms frames; PCM keeps 30.
- The example's integration tests download YAMNet and the speaker model in a test of their own with a ten-minute timeout, so a slow first download on a fresh simulator no longer times out the speaker test.

## 0.2.0

- Playback: `MockingbirdPlayer` plays the engine's Opus packets, or raw Opus or PCM with your own timestamps, on the device output through a jitter buffer that conceals missing packets, drops late ones and keeps a steady delay, with volume, mute, pause, resume, a stats stream and typed `MockingbirdException`s. It holds audio focus on Android and follows interruptions and route changes. `MockingbirdDecoder` decodes and conceals Opus packets on their own. The example plays back what it captured.
- The native platforms link a reduced ONNX Runtime 1.30.0 built for Mockingbird's models: statically into the engine on Android, Linux and Windows, and as a static xcframework with Swift Package Manager. The arm64 release APK of the example shrinks from 63.2 MB to 33.5 MB. Models are now `.ort` files everywhere, so keyword models must be converted to `.ort`; the bundled `.onnx` assets are gone. The Swift Package Manager floor on macOS drops from 14.0 to 12.0.
- Speaker verification: `engine.speakerEmbedding` makes a voice print from a few seconds of speech, `engine.setTargetSpeaker` compares every utterance with it, and `MockingbirdSpeakerEvent` says whether it matched. The CAM++ model downloads on first use through `MockingbirdModels.speakerModelPath()`.
- YAMNet is no longer bundled: `MockingbirdModels.soundClassPath()` downloads it on first use (5 MB), checks its SHA-256 and keeps it, so apps that never classify sounds ship 5 MB smaller. Downloads try each source three times, resume broken transfers, accept `onProgress`, and can use your own servers through `MockingbirdModels.mirrors`. `MockingbirdModels.soundClassAsset` is gone.
- Keyword spotting: `engine.addKeyword` listens for wake words and short commands with openWakeWord-compatible models and reports `MockingbirdKeywordEvent`. The shared front end ships as two assets, 1.6 MB together; `MockingbirdModels.keywordMelspectrogramPath()`, `keywordEmbeddingPath()` and `fromAsset()` return the paths. It runs only while there is sound and, with voice detection on, recent voice, and scores the same as if it ran throughout.
- With the neural tier, `MockingbirdSpeechBeginEvent.timestampUs` is where speech began rather than the frame that confirmed it, a window or two later.
- The neural tier works on the web: `MockingbirdModels` returns paths to `.ort` models stored in the module's memory. Cached native model files are replaced when the bundled model changes size.
- `MockingbirdConfig.voiceProcessing` turns on the platform's echo cancellation, gain control and noise suppression; `stats.capture.voiceProcessing` reports what applied.
- `MockingbirdDevices.input()` lists microphones and `engine.selectInputDevice` picks one.
- Interruptions and route changes arrive as `MockingbirdCaptureInterruptedEvent`, `MockingbirdCaptureResumedEvent` and `MockingbirdRouteChangedEvent`; on Android a disconnected stream now reopens on the new device instead of going silent.
- `MockingbirdBackend.auto` now means Core Audio on Apple and Oboe on Android, as documented, instead of miniaudio.
- An engine that captures from the microphone can be started again after `stop`; the second start used to fail with an invalid-state error.
- ONNX Runtime telemetry is switched off: its 1.30 builds would otherwise upload usage events and a device id to Microsoft. The engine sets `ORT_DISABLE_TELEMETRY=1` before its first ONNX Runtime environment, unless the app set it, and disables telemetry events on it.
- `engine.segments` delivers each finished segment with all its packets, and `MockingbirdSegment.toFile()` turns one into a WAV or Ogg Opus file.
- The bundled YAMNet model stores its weights as int8: 5.0 MB instead of 16.1 MB, with the same class on 98% of confident frames in our checks. The release APK for arm64 drops from 73.8 MB to 63.2 MB.
- On native platforms the engine wakes Dart as soon as it queues an event or packet, so events no longer wait for a 50 ms timer; `start(pollInterval:)` now paces only `stats`, every 250 ms by default. The web keeps its 50 ms timer.
- Linux and Windows support through `mockingbird_linux` and `mockingbird_windows`; the bundled models now ship to both.
- `MockingbirdCodec.oggOpus` and `MockingbirdEncoderConfig.oggOpus()`: a segment's packets, concatenated, form a playable `.opus` file.
- `MockingbirdWav.fromPcm16` wraps a PCM segment in a WAV header.
- The packet that closes a segment now has `isLast` set; it was never set before.
- `segments.maxMs` is enforced: a segment that reaches it closes and the next active frame opens a new one with fresh begin events.
- `segments.postRollMs` is honoured: a segment keeps the longer of the hangover and the post-roll after the detectors go quiet.
- Each segment's encoder state starts fresh, so every segment decodes on its own.
- A flickering voice inside one segment no longer repeats `MockingbirdSpeechBeginEvent` without an end in between.
- On Android, a stream that disconnects while the engine or a player is being destroyed no longer runs Oboe's error callback on freed memory.
- Each platform gets only its own assets: mobile and desktop apps no longer carry the web module and its worklet (5.6 MB), and web apps no longer carry the models. `MockingbirdModels.yamnetLabels()` throws `UnsupportedError` on the web like the other model calls.
- The native libraries and the WebAssembly no longer contain absolute paths of the machine that built them.
- The example runs in the browser at https://crdzbird.github.io/MockingBird/.

## 0.1.0

First release.

- Microphone capture on Android (Oboe), iOS and macOS (Core Audio), or host-pushed PCM.
- Fast VAD (libfvad) and neural VAD (Silero v6), anomaly gate, YAMNet sound classification.
- Optional RNNoise denoising, Opus or PCM packets, segment pre-roll and hangover.
- One sensitivity dial, live retuning, silence gate, adaptive degradation, worker health stats.
- Events, packets and stats as Dart streams; no platform channels.
- Web support through `mockingbird_web`: the engine as WebAssembly with Web Audio capture.
- `Mockingbird.initialize()` to call once at startup.
