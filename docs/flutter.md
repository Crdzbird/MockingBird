# Flutter guide

Everything the `mockingbird` package can do, one topic at a time. For what it is
and how to install it, start with the
[package README](../packages/mockingbird/README.md).

- [Models on first use](#models-on-first-use)
- [Configuration](#configuration)
- [Streams](#streams): events, packets, segments and stats
- [The microphone](#the-microphone): echo cancellation, capture modes, devices, interruptions, background
- [Retune without restarting](#retune-without-restarting)
- [Feed your own audio](#feed-your-own-audio)
- [Playback](#playback)
- [Sound classes](#sound-classes)
- [Keywords](#keywords)
- [Speaker verification](#speaker-verification)
- [Keeping it cheap on phones](#keeping-it-cheap-on-phones)
- [Web](#web)
- [Upgrading from 0.1.0](#upgrading-from-010)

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

Expect roughly three times the [measured desktop figures](comparison.md#measured) on a recent iPhone and five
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

## Upgrading from 0.1.0

Version 0.1.0 was the last one on pub.dev before 1.0.0. Most apps need no code
changes. Check these points:

- **The sound classification model is downloaded.**
  `MockingbirdModels.soundClassPath()` fetches 5 MB the first time, so release
  builds need network permission, and
  [bundling it](#models-on-first-use) is still possible.
  `MockingbirdModels.soundClassAsset` is gone.
- **Models are `.ort` files.** Only apps that bring their own `.onnx` models have
  to convert them, as [models.md](models.md) describes. The bundled ones are
  already converted.
- **There are new events.** `MockingbirdEvent` is sealed, so a `switch` over it
  that has no `_` case stops compiling until it handles the new ones. Add one:
  later minor versions can bring more events. The same goes for
  `MockingbirdCodec`, which gained `oggOpus`.
- **Opus with 30 ms frames is refused.** `MockingbirdEngine.create` throws a
  `MockingbirdException` for it. In 0.1.0 such an engine started and sent
  nothing. Use 10 or 20 ms.
- **Long segments are split.** `segments.maxMs` and `segments.postRollMs` now do
  what they say, so segments can end at other moments than before.
- **Speech begins earlier.** With the neural voice detector,
  `MockingbirdSpeechBeginEvent.timestampUs` is when speech started, not when the
  detector was sure of it.
- **`start(pollInterval:)` only paces `stats`** on native platforms, every 250 ms
  by default. Events and packets arrive as soon as they are ready.

`start` and `stop` work as before. `startAsync` and `stopAsync` do the same
without holding up the interface while the microphone opens. The
[changelog](../packages/mockingbird/CHANGELOG.md) lists everything that is new.
