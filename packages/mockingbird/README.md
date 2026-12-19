# mockingbird

Native audio capture and detection for Flutter. Mockingbird listens to the
microphone (or to PCM you push), optionally denoises it, detects human voice in
any language and non-speech acoustic events, classifies what it hears, and hands
you only the audio that matters as encoded packets. Everything runs in the
Mockingbird C++ engine, reached through `dart:ffi`. There are no platform
channels on the hot path.

| Stage | What runs | Notes |
|---|---|---|
| Capture | Oboe on Android, Core Audio on iOS and macOS, miniaudio on Linux and Windows | int16 mono at 8, 16, 32 or 48 kHz |
| Denoise (optional) | RNNoise 0.2, full model | bridged to its native 48 kHz |
| Voice detection | libfvad (fast) or Silero v6 (neural) | language-agnostic |
| Anomaly gate | RMS, spectral flux and centroid z-scores | adaptive rolling background |
| Sound classification | YAMNet, 521 AudioSet classes | 3 s window, 1 s cadence |
| Encode | Opus, Ogg Opus or PCM | per segment, with pre-roll |

Supported platforms: Android, iOS, macOS, Linux, Windows and web. The web build
runs the whole engine as WebAssembly, the neural detectors included, through a
minimal ONNX Runtime linked into the module. Try the example app in the
browser at https://crdzbird.github.io/MockingBird/.

## Install

```bash
flutter pub add mockingbird
```

Then grant the microphone on each platform you ship to. The platform packages
document the exact keys:
[mockingbird_android](https://pub.dev/packages/mockingbird_android),
[mockingbird_ios](https://pub.dev/packages/mockingbird_ios),
[mockingbird_macos](https://pub.dev/packages/mockingbird_macos),
[mockingbird_linux](https://pub.dev/packages/mockingbird_linux),
[mockingbird_windows](https://pub.dev/packages/mockingbird_windows),
[mockingbird_web](https://pub.dev/packages/mockingbird_web). You need the
`RECORD_AUDIO` permission on Android, `NSMicrophoneUsageDescription` on iOS and
macOS, the audio-input entitlement on macOS, microphone access for desktop apps
in the Windows privacy settings, and a secure context on the web. Linux has no
prompt.
Engines that only receive pushed PCM need none of it.

| Platform | Minimum |
|---|---|
| Android | API 21, compileSdk 37, NDK r28 or newer (16 KB pages) |
| iOS | 15.0 |
| macOS | 12.0 |
| Linux | x64 or arm64, CMake 3.24; the first build downloads a reduced ONNX Runtime |
| Windows | Windows 10, x64 or ARM64, Visual Studio 2022; the first build downloads a reduced ONNX Runtime |
| Web | a browser with AudioWorklet and ES modules; no cross-origin isolation needed |

Call `Mockingbird.initialize()` once at startup. It loads the WebAssembly module
on the web and returns immediately elsewhere:

```dart
Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await Mockingbird.initialize();
  runApp(const MyApp());
}
```

## Quick start

```dart
import 'package:mockingbird/mockingbird.dart';

final engine = MockingbirdEngine.create(const MockingbirdConfig())..start();

engine.events.listen((event) {
  switch (event) {
    case MockingbirdSpeechBeginEvent():
      print('voice');
    case MockingbirdSoundClassEvent(:final category, :final confidence):
      print('$category ${(confidence * 100).round()}%');
    default:
      break;
  }
});

// later
await engine.dispose();
```

The default config captures from the microphone with fast VAD and the anomaly
gate. To turn everything on with one dial:

```dart
final engine = MockingbirdEngine.create(
  MockingbirdConfig.sensitive(
    0.6,
    neuralVadModelPath: await MockingbirdModels.neuralVadPath(),
    soundClassModelPath: await MockingbirdModels.soundClassPath(),
    denoise: true,
    encoder: const MockingbirdEncoderConfig.opus(),
    performance: const MockingbirdPerformanceConfig.mobile(),
  ),
)..start();
```

`MockingbirdConfig.sensitive` maps one value in `0..1` onto every detector's
threshold and selects the neural VAD. `MockingbirdModels` returns paths the
engine can open: it copies the bundled Silero model to an app-writable path,
and downloads YAMNet (5 MB) the first time you ask for it.

## Models on first use

YAMNet and the speaker model are not bundled. `MockingbirdModels` downloads
each the first time it is asked for, from a pinned commit of this repository
through raw.githubusercontent.com, then jsDelivr, with three attempts per
source, resuming a broken transfer where it stopped. A file is used only after
its size and SHA-256 match the catalog, and it is kept, so later calls and
later launches work offline. Pass `onProgress` to show progress; a
`MockingbirdDownloadException` means no source could be reached.

```dart
final yamnet = await MockingbirdModels.soundClassPath(
  onProgress: (received, total) => print('$received of $total bytes'),
);
```

To serve the files yourself, copy them from `models/` in the repository to
your host and list it first:

```dart
MockingbirdModels.mirrors = [Uri.parse('https://cdn.example.com/models/')];
```

An app that must never download can bundle the files as its own assets and
pass `MockingbirdModels.fromAsset('assets/yamnet_3s.ort')` instead.

Downloads need network access: on macOS add the
`com.apple.security.network.client` entitlement, and on Android the
`android.permission.INTERNET` permission, which debug builds have by default
and release builds do not.

## Configuration

Settings are grouped by concern. Every group has defaults, so you only set what
you want to change.

| Group | Type | Knobs |
|---|---|---|
| `voiceProcessing` | `MockingbirdVoiceProcessing` | the platform's echo cancellation, gain control and noise suppression (`MockingbirdVoiceProcessing.all()`) |
| `vad` | `MockingbirdVadConfig` | tier (`fast` or `neural`), aggressiveness, neural threshold, hangover, model path |
| `anomaly` | `MockingbirdAnomalyConfig` | z-score triggers, background window |
| `soundClass` | `MockingbirdSoundClassConfig` | threshold, cadence, model path |
| `segments` | `MockingbirdSegmentConfig` | pre-roll, post-roll, maximum length |
| `encoder` | `MockingbirdEncoderConfig` | `pcm16`, `opus` (`MockingbirdEncoderConfig.opus()`) or `oggOpus` (`MockingbirdEncoderConfig.oggOpus()`), bitrate, VBR, complexity |
| `queues` | `MockingbirdQueueConfig` | ring sizes and the ungated PCM tap |
| `performance` | `MockingbirdPerformanceConfig` | silence gate, adaptive degradation, wake batching, capture mode (`MockingbirdPerformanceConfig.mobile()`) |

## Streams

| Stream | Yields |
|---|---|
| `engine.events` | `MockingbirdEvent`, a sealed hierarchy: `MockingbirdSpeechBeginEvent`, `MockingbirdSpeechEndEvent`, `MockingbirdAnomalyEvent`, `MockingbirdSegmentBeginEvent`, `MockingbirdSegmentEndEvent`, `MockingbirdSoundClassEvent`, `MockingbirdOverrunEvent`, `MockingbirdBackendErrorEvent`, `MockingbirdDegradationEvent` |
| `engine.packets` | `MockingbirdPacket`: encoded audio in a `Uint8List` you own, with `isPreroll`, `isPostroll`, `isKeyframe`, `isLast` |
| `engine.segments` | `MockingbirdSegment`: one finished segment with all its packets; `toFile()` gives a WAV or Ogg Opus file |
| `player.stats` | `MockingbirdPlayerStats` for a running `MockingbirdPlayer`, see [Playback](#playback) |
| `engine.stats` | `MockingbirdStats`: counters, input level in dBFS, queue fill, and `worker` health |

`MockingbirdEvent` is sealed, so a `switch` over it is exhaustive and each
subtype carries a typed payload: `MockingbirdSoundClassEvent.category`,
`MockingbirdAnomalyEvent.reasons`, `MockingbirdDegradationEvent.level`.

On Android, iOS, macOS, Linux and Windows the engine wakes Dart by posting to
a `RawReceivePort` as soon as it queues an event or packet; on the web, where
the engine runs on the main thread, each chunk of audio is followed by a wake.
Dart drains both queues right away, so a detection reaches `engine.events` within a
frame. The wake carries no data and repeats only after Dart has drained, so a
burst of frames costs one wake. `pollInterval` on `start` then only paces
`engine.stats`, every 250 ms by default. Every object
on the Dart side is a copy the engine no longer owns. A native error while
draining surfaces as a `MockingbirdException` on `engine.events`. The engine
posts messages and never calls Dart code, so an isolate that goes away
without `dispose` (a hot restart, a destroyed Flutter engine) cannot crash the
app from the engine's threads.

```dart
engine.packets.listen((p) => socket.add(p.data));
```

A segment closes after the longer of the VAD hangover and the post-roll, or
when it reaches its maximum length, and the packet that closes it has `isLast`
set. `engine.segments` does the grouping for you: it delivers each segment once
it has ended, and `toFile()` returns a WAV file for `pcm16` or an Ogg Opus file
for `oggOpus`.

```dart
engine.segments.listen((s) {
  File('utterance_${s.id}.${s.fileExtension}').writeAsBytesSync(s.toFile());
});
```

Segments are only kept while something listens, and one that was already under
way when listening began is skipped. When `stop` cuts a segment short it still
arrives, with `complete` false for `pcm16` and raw Opus; Ogg Opus writes its
end-of-stream page at stop, so those segments are always complete files.

## The microphone

**Voice processing.** `voiceProcessing` asks the platform for its own echo
cancellation, gain control and noise suppression, the processing voice calls
use. It applies to live capture only:

| Platform | What runs |
|---|---|
| iOS, macOS | the VoiceProcessingIO audio unit, which always cancels echo and suppresses noise; gain control is optional |
| Android | the VOICE_COMMUNICATION input preset, which applies the device's echo canceller, gain control and noise suppressor where it has them |
| Web | the `getUserMedia` constraints of the same names |
| Linux, Windows | nothing; the platforms have no such processing |

`stats.capture.voiceProcessing` reports what is in effect, which can be less
than asked for.

**Capture mode.** `MockingbirdPerformanceConfig.capture` chooses how the
platform runs the microphone:

| Value | Android (Oboe) | iOS, macOS (Core Audio) | Linux, Windows (miniaudio) |
|---|---|---|---|
| `normal` (default) | `PerformanceMode::None`, the regular input path with larger buffers | one engine frame on iOS, the device's own buffer on macOS | low-latency profile |
| `lowLatency` | `PerformanceMode::LowLatency`, AAudio MMAP where available; the only mode before 0.2.3 | 5 ms buffers | low-latency profile |
| `powerSaving` | `PerformanceMode::PowerSaving` | 60 ms buffers | conservative profile |

The web ignores it. `normal` is the default because low-latency
input shares the audio DSP with the camera pipeline on phones such as the
Pixel 7 Pro, where it stalled and delivered only about a quarter of the audio
while the camera ran. It cannot change on a running engine: `updateConfig`
throws. `stats.capture.gaps` and `stats.capture.gapTime` count audio the
platform never delivered, and `framesDroppedCapture` counts audio the engine
itself could not keep up with.

**Choosing a device.** `MockingbirdDevices.input()` lists the microphones, and
`engine.selectInputDevice(id)` picks one for the next `start`; `null` follows
the system default. Android has no native listing: get the devices with
`AudioManager.getDevices` and pass `AudioDeviceInfo.getId()` as the id. Browsers
only show device names after the page has been granted the microphone.

**Interruptions and route changes.** A phone call, Siri or another app
recording sends `MockingbirdCaptureInterruptedEvent`, and
`MockingbirdCaptureResumedEvent` follows when capture is back. Plugging or
unplugging a headset, or a new default input on macOS, sends
`MockingbirdRouteChangedEvent` and capture continues on the new device.
`stats.capture.restarts` counts the recoveries. An engine can be stopped and
started again any number of times.

**Starting without blocking.** Opening and closing the microphone takes a
moment: on an iOS 27.2 simulator `start` held the calling isolate for about
190 ms and `stop` for 35 to 165 ms, so a UI drops frames meanwhile. `await engine.startAsync()` and
`await engine.stopAsync()` open and close the microphone on the engine's own
thread instead and complete once capture runs, or has stopped and its last
events are drained. They run in the order you call them, so a `stopAsync` made
while `startAsync` is still opening the microphone runs once it is open; do not
mix them with `start` and `stop` while one is pending. `dispose` stops a
running engine and releases the microphone off the isolate too.

**In the background.** Capture keeps running while the app is in the
background only if the platform allows it: on iOS, add `audio` to
`UIBackgroundModes` in `Info.plist`; on Android 14 and later, run a foreground
service of type `microphone`. The engine needs nothing else.

## Retune without restarting

```dart
engine.updateConfig(MockingbirdConfig.sensitive(0.8));
```

Thresholds change on the running engine; detector state survives, so an
utterance in progress is not cut. Structural fields (backend, sample rate,
codec, queue sizes) must match the config the engine was created with.

## Feed your own audio

```dart
final engine = MockingbirdEngine.create(
  const MockingbirdConfig(backend: .hostPcm),
)..start();
engine.pushPcm(samples, captureTsUs: ts); // Int16List, mono, at sampleRateHz
```

Files, network audio and test vectors go through the same pipeline as the
microphone. Output timestamps depend only on frame position, so the same input
always gives the same packets and events.

## Playback

`MockingbirdPlayer` plays the engine's Opus packets, or raw Opus bytes from
anywhere, on the device's output. Packets go through a small jitter buffer
ordered by their timestamp: the first one waits `targetDelay`, a missing one
is concealed by the Opus decoder, a late or duplicate one is dropped, and a
backlog past `maxDelay` is cut back to the target, so live audio over a
network keeps a steady delay.

```dart
final player = MockingbirdPlayer.create(
  const MockingbirdPlayerConfig(targetDelay: Duration(milliseconds: 80)),
);
await player.start();
player.stats.listen((s) => print('${s.state.name} played ${s.played} '
    'concealed ${s.concealed} underruns ${s.underruns}'));

engine.packets.listen(player.push);
player.pushOpus(bytesFromTheNetwork, ptsUs: senderTimestampUs);

player.volume = 0.8;
player.muted = true;
await player.pause();
await player.resume();
await player.dispose();
```

`push` places an engine packet at its capture time, which runs on one clock
for the whole session; `pushOpus` and `pushPcm` take the timestamp from you,
and `last: true` ends a talkspurt so the player goes quiet without counting an
underrun. A failed call throws `MockingbirdException` with the C status, for
example `MockingbirdStatus.unsupported` for an Ogg Opus packet, which is a
file format and plays with any system player instead.

| Stats field | Meaning |
|---|---|
| `received`, `played` | packets accepted, packets decoded and played |
| `concealed` | missing packets replaced by concealment |
| `dropped`, `late` | late, duplicate, over `maxDelay`, without a slot or undecodable; `late` is the late and duplicate share |
| `underruns` | times the output ran dry while playing |
| `buffered`, `bufferedPackets` | what waits to play |
| `state` | `stopped`, `idle`, `buffering`, `playing`, `paused` or `interrupted` |
| `outputRestarts` | route changes the output followed |

The output follows a new route (headphones, Bluetooth, a new default device).
On Android the player holds audio focus while it runs: a transient loss, a
call for example, pauses it until focus returns, ducking lowers it, and a
permanent loss or unplugged headphones pause it until you call `resume`. On
iOS an interruption pauses it until iOS says to resume, and the route going
away pauses it until `resume`. On the web it plays through Web Audio; call
`start` from a user gesture, as browsers allow sound only after one.

`start`, `pause`, `resume` and `stop` open and close the output on the
player's own thread, so they never block the calling isolate; each returns a
Future that completes once the call has taken effect. They run in the order you
make them: a `stop` made while `start` is still opening the output runs once
it is open, a second `start` meanwhile does nothing, and `dispose` waits for
whatever is pending and releases the output off the isolate as well. Packets pushed before `start` completes are queued, not
lost, and play as soon as the output runs; they count toward the delay like
any backlog, so call `flush()` when `start` completes if a live stream should
begin at its newest packet instead.

`MockingbirdBackend.hostPcm` opens no device: `read(frames)` renders the
output for an app that plays audio itself. `MockingbirdDecoder` is the bare
decoder, for one stream in order:

```dart
final decoder = MockingbirdDecoder.create(sampleRateHz: 16000);
final pcm = decoder.decode(packet.data);
final filler = decoder.conceal(); // for a packet that never arrived
decoder.dispose();
```

## Sound classes

```dart
final labels = await MockingbirdModels.yamnetLabels(); // 521 AudioSet names
engine.events.listen((e) {
  if (e case MockingbirdSoundClassEvent(:final classId, :final isHumanVoice)) {
    print('${labels[classId]} voice=$isHumanVoice');
  }
});
```

`MockingbirdSoundCategory.of(classId)` folds the 521 classes into speech,
humanOther, animal, music, nature and other. AudioSet is English-biased;
non-English speech often lands on "Conversation" or "Narration", and both map to
speech.

## Keywords

Wake words and short commands, with openWakeWord-compatible keyword models
you bundle as assets. The front end they share ships with the package.

```dart
final engine = MockingbirdEngine.create(const MockingbirdConfig())
  ..setKeywordFrontend(
    melspectrogram: await MockingbirdModels.keywordMelspectrogramPath(),
    embedding: await MockingbirdModels.keywordEmbeddingPath(),
  );
final heyMockingbird = engine.addKeyword(
  await MockingbirdModels.fromAsset('assets/hey_mockingbird.ort'),
  threshold: 0.5,
);
engine.events.listen((e) {
  if (e case MockingbirdKeywordEvent(:final keywordId) when keywordId == heyMockingbird) {
    print('heard it');
  }
});
engine.start();
```

openWakeWord's pretrained keywords are licensed for non-commercial use only;
its training notebook makes your own from synthetic speech. Bundle the
model's `.ort` conversion, made with
`python3 -m onnxruntime.tools.convert_onnx_models_to_ort`. Keyword spotting needs 16 kHz input,
and the first score arrives about 1.3 s after `start`.

## Speaker verification

Enroll a person once, then learn for every utterance whether it was them:

```dart
final engine = MockingbirdEngine.create(const MockingbirdConfig())
  ..setSpeakerModel(await MockingbirdModels.speakerModelPath());
final voicePrint = engine.speakerEmbedding(fiveSecondsOfTheirVoice);
engine
  ..setTargetSpeaker(voicePrint)
  ..start();
engine.events.listen((e) {
  if (e case MockingbirdSpeakerEvent(:final isTarget, :final segmentId)) {
    print('segment $segmentId is ${isTarget ? '' : 'not '}them');
  }
});
```

The voice print is a `Float32List`; store it and pass it to
`setTargetSpeaker` in later sessions instead of recording again. The model,
CAM++ from 3D-Speaker (8.4 MB), downloads on first use. Speaker verification
needs 16 kHz input and voice detection. It recognises a voice; it does not
separate voices that overlap. On LibriSpeech's 40 test speakers, at the
default threshold of 0.5, it accepted at most one impostor in 7,800 trials,
and recognised its speaker every time on 4 s of clean speech and 93.5% of the
time on 2 s at 10 dB SNR; pass `threshold: 0.4` to reject fewer of their
utterances, for at most 0.7% false accepts.

## How it compares

The pub.dev packages below each cover part of the same job. The first table is
about scope; the second is measured.

| | mockingbird | vad_plus 0.4.0 | vad 0.0.8 | sherpa_onnx 2.0.4 | flutter_nnnoiseless 1.4.2 | record 7.2.0 |
|---|---|---|---|---|---|---|
| Microphone capture | yes | yes | yes, through `record` | no | no | yes |
| Push your own PCM | yes | yes | yes | yes | yes | no |
| Voice detection | libfvad or Silero v6 | Silero v6 | Silero v4 or v5, model fetched from a CDN at runtime | Silero or TEN | RNNoise probability | no |
| Noise suppression | RNNoise | no | platform flags via the recorder | gtcrn, dpdfnet | RNNoise | platform flags |
| Sound classification | YAMNet, 521 classes | no | no | CED and zipformer audio tagging | no | no |
| Keyword spotting | openWakeWord models | no | no | open-vocabulary zipformer | no | no |
| Speaker verification | CAM++, per utterance | no | no | yes, with speaker identification | no | no |
| Non-speech event gate | yes | no | no | no | no | no |
| Encoded output | Opus, Ogg Opus or PCM with a WAV helper, per segment with pre-roll | PCM speech segments | PCM speech segments | PCM speech segments | PCM | AAC, Opus, WAV, FLAC, PCM |
| Retune while running | yes | no | no | no | no | no |
| Silence gate and adaptive load shedding | yes | no | no | no | no | no |
| Native path | `dart:ffi` | `dart:ffi` | `dart:ffi`, JS on web | `dart:ffi` | Rust bridge | platform channels |
| Platforms | Android, iOS, macOS, Windows, Linux, web | Android, iOS, macOS | Android, iOS, macOS, Windows, Linux, web | Android, iOS, macOS, Windows, Linux, web | Android, iOS, macOS, Windows, Linux, web | Android, iOS, macOS, Windows, Linux, web |
| License | MIT | MIT | MIT | Apache-2.0 | LGPL-3.0 | BSD-3-Clause |

sherpa_onnx also ships speech recognition and synthesis, which Mockingbird
does not attempt. Its keyword spotter takes
keywords as text; Mockingbird's needs a trained model per keyword.

### Measured

Each package ran in its own release-mode Flutter macOS app on an Apple M3 Max,
processing the same 80 s of 16 kHz audio (speech, music, an animal, silence)
pushed in the chunk size the package expects. The figure is process CPU time
divided by audio time: the share of one core needed to keep up with real time.
Memory is the peak resident size during the run. Each figure is the median of
five rounds in which the apps took turns, on Flutter 3.50.2. The harness and
inputs are in
[`bench/flutter_compare`](https://github.com/Crdzbird/MockingBird/tree/main/bench/flutter_compare).

| Task | Package and model | Share of one core | Peak RSS |
|---|---|---|---|
| Neural voice detection | mockingbird, Silero v6.3 | 0.74% | 118 MB |
| | sherpa_onnx, Silero v6.3 | 0.30% | 135 MB |
| | vad_plus, Silero v6 | 1.37% | 143 MB |
| | vad, Silero v5 | 1.97% | 162 MB |
| Noise suppression | mockingbird, RNNoise 0.2 full model | 1.16% | 118 MB |
| | flutter_nnnoiseless, RNNoise classic model | 0.60% | 109 MB |
| | sherpa_onnx, gtcrn | 3.96% | 147 MB |
| Sound classification, 1 s cadence | mockingbird, YAMNet int8 (521 classes) | 2.00% | 132 MB |
| | sherpa_onnx, CED tiny fp32 | 1.20% | 178 MB |
| | sherpa_onnx, CED tiny int8 | 1.04% | 175 MB |
| Fast voice detection | mockingbird, libfvad | 0.14% | 108 MB |
| Anomaly gate | mockingbird | 0.09% | 116 MB |
| Everything on, with Opus | mockingbird | 3.13% | 156 MB |

The same app built from this engine's past, in the same rounds. Auris is its
former name, at the last commit that used it:

| Task | Auris | 0.2.3 | 0.6.1 |
|---|---|---|---|
| Neural voice detection | 0.69% | 0.75% | 0.74% |
| Noise suppression | 1.10% | 1.27% | 1.16% |
| Sound classification | 1.86% | 2.00% | 2.00% |
| Everything on, with Opus | 3.02% | 3.18% | 3.13% |
| Peak RSS, everything on | 182 MB | 166 MB | 156 MB |
| Added to an empty app, arm64 | 59.1 MB | 22.0 MB | 22.1 MB |

On iOS and macOS the CPU cost has not improved: every row is within 0.2 points
of where it was. What did change there is the size, the memory and the delay
of live packets. With YAMNet on, the slowest 1% took 18 ms in both older
versions and take 0.5 ms now. On Android, Linux and Windows noise suppression
also costs about a quarter of what it did.
[Performance](https://github.com/Crdzbird/MockingBird/blob/main/docs/performance.md)
has those figures.

The same engine as WebAssembly, run under V8 (the engine inside Chrome) on the
same input. The web build is single-threaded. It ships twice: with WebAssembly
SIMD, which Chrome 91, Firefox 89 and Safari 16.4 and later run and which the
package picks automatically, and without it for older browsers.

| Task | mockingbird_web (WebAssembly) | SIMD | Without SIMD |
|---|---|---|---|
| Fast voice detection | libfvad | 0.01% | 0.02% |
| Anomaly gate | | 0.01% | 0.02% |
| Noise suppression | RNNoise 0.2 full model | 0.97% | 2.56% |
| Fast VAD, anomaly gate, RNNoise and Opus | | 1.25% | 2.73% |

The neural tier's model has changed twice. On this fixture, which repeats one
utterance four times between music and an animal, the engine opens:

| Silero model | Speech segments | Packets sent |
|---|---|---|
| v5 | 27 | 1,731 |
| v6.2, in 0.2.3 | 12 | 1,124 |
| v6.3, since 0.4.0 | 16 | 1,257 |

The four segments v6.3 adds over v6.2 are false: it takes the music clip for
speech once each time it plays. Over the much larger set in
[`bench/accuracy`](https://github.com/Crdzbird/MockingBird/tree/main/bench/accuracy)
it is the better model, calling 28.6% of loud noise speech where v6.2 called
33.7%, so it is the one that ships. If your app hears a lot of music, try both.

Notes on the numbers:

- mockingbird works on a thread of its own, which macOS seems to run on an
  efficiency core when the app is not capturing. The engine's benchmark takes
  about twice the CPU time when it is held to one. Otherwise neural voice detection costs
  0.33% there. sherpa_onnx ran on the app's main thread.
- The mockingbird rows include the whole pipeline around the detector:
  segmentation with pre-roll, packetisation, the event queue and the Dart poll
  loop. The sherpa_onnx VAD row is the bare detector with no capture or packet
  path.
- The noise suppression rows run different RNNoise builds. Mockingbird compiles
  the 0.2 full model and bridges 16 kHz to 48 kHz and back; flutter_nnnoiseless
  is a Rust port with the smaller classic model.
- CED tiny is a smaller network than YAMNet with its own label set. The rows
  compare the cost of classifying once a second; the accuracy section below
  compares the labels.
- The `vad` package runs its frame loop in Dart on the main isolate, which is
  where its extra cost comes from.
- The web rows measure the push loop alone, because the WebAssembly build
  processes each chunk inline; the Flutter rows also include the Dart poll loop
  and the FFI copies. The native fast VAD and anomaly rows are at the noise
  floor of the harness either way.

### Accuracy

On public datasets, with the method and full tables in
[`bench/accuracy`](https://github.com/Crdzbird/MockingBird/tree/main/bench/accuracy):
11 minutes of LibriSpeech speech mixed with ESC-50 noise for voice detection,
scored frame by frame, and 1,880 ESC-50 clips in 47 categories for sound
classification, scored zero-shot through the AudioSet labels.

| Voice detection, F1 | Clean | 10 dB SNR | 0 dB SNR |
|---|---|---|---|
| mockingbird, fast tier (libfvad) | 0.903 | 0.862 | 0.855 |
| mockingbird, neural tier (Silero v6.3), 300 ms hangover | 0.877 | 0.868 | 0.847 |
| mockingbird, neural tier, 768 ms hangover | 0.900 | 0.892 | 0.873 |
| vad_plus (Silero v6.2), 768 ms redemption | 0.907 | 0.897 | 0.873 |
| vad (Silero v5) | 0.902 | 0.899 | 0.863 |
| sherpa_onnx (Silero v5) | 0.887 | 0.882 | 0.838 |

The fast tier calls 77% of the noise speech at 0 dB; the neural tier calls 29%.
The neural tier's default hangover ends speech 470 ms sooner than vad_plus's
default, at the cost of the pauses inside sentences; matched, it is within one
F1 point of vad_plus.

| Sound classification | Top-1 | Top-3 |
|---|---|---|
| mockingbird, YAMNet with int8 weights | 69.5% | 88.4% |
| YAMNet with float weights | 69.3% | 88.5% |
| sherpa_onnx, CED tiny | 82.9% | 95.9% |

Release bundle size on macOS for arm64, measured as the whole `.app` with the
package's default assets, against an empty Flutter app built the same way:

| Package | Added over the empty app |
|---|---|
| flutter_nnnoiseless | 7.3 MB |
| mockingbird | 22.1 MB |
| vad | 32.6 MB |
| vad_plus | 36.0 MB |
| sherpa_onnx | 61.0 MB |

sherpa_onnx loads its models from disk, so its model files (22 MB for CED tiny)
are not in that figure. `vad` downloads its model at first run, and mockingbird
its YAMNet model. vad and vad_plus were linked with the ONNX Runtime versions
they ask for, from Microsoft's GitHub releases, because the download hosts their
packages point at did not work in December 2026.

## Keeping it cheap on phones

- The silence gate (`silenceGateDbfs`, default -60) skips RNNoise and YAMNet
  while the input is quiet; VAD and the anomaly gate stay live. A quiet room
  with every feature on costs about 0.4% of a desktop core.
- `MockingbirdPerformanceConfig.mobile()` turns on adaptive degradation, which
  steps YAMNet's cadence down under load and back up when calm, and batches
  worker wake-ups to cut thread switches.
- `MockingbirdSoundClassConfig.intervalMs` is the biggest single lever: 1000 ms
  is the default, 500 ms roughly doubles the classifier's cost.
- `engine.stats` reports `worker.busyPpm`, wake-ups and the peak frame time, so
  you can see the cost on the device you ship to.

Expect roughly three times the desktop figures above on a recent iPhone and five
to eight times on a mid-range Android phone.

## Web

The web build is the same engine compiled to WebAssembly, running
single-threaded in the page and fed by an AudioWorklet. Every API above works,
the neural tier, YAMNet and keywords included, through a minimal ONNX Runtime
linked into the module. `MockingbirdModels` puts the models in the module's
memory, and keeps downloaded ones in the browser's cache. The player renders
in the module and Web Audio plays it, scheduled 40 to
250 ms ahead depending on how punctual the page's timers are. See
[mockingbird_web](https://pub.dev/packages/mockingbird_web) for the details and
for hosting the files on a CDN.

## Example app

The [example](example) is a complete demo on `flutter_bloc`: presets switch
detector recipes, a slider retunes the running engine, an RNNoise toggle, a
level meter, the latest recognised sound and the full stats card. It keeps
the last ten seconds of Opus packets it captured and plays them back through
`MockingbirdPlayer`, with the player's counters. It runs on macOS, iOS,
Android, Linux, Windows and the web, with every preset on every platform.

## Engine

The engine is the Mockingbird C++ library, with a pure C ABI, bindings for Go
and Python, and a conformance harness that checks the three language surfaces
produce byte-identical output. Its repository,
https://github.com/Crdzbird/MockingBird, has the build, the tests, the benchmark
and the design notes. Report problems at
https://github.com/Crdzbird/MockingBird/issues. Everything is MIT licensed; the
vendored dependencies are BSD, MIT or public domain.
