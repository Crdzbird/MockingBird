<p align="center">
  <img src="https://raw.githubusercontent.com/Crdzbird/MockingBird/main/brand/banner.png" alt="Mockingbird: on-device audio detection for Flutter, Go, Python and C" width="100%">
</p>

[![pub package](https://img.shields.io/pub/v/mockingbird.svg)](https://pub.dev/packages/mockingbird)
[![CI](https://github.com/Crdzbird/MockingBird/actions/workflows/ci.yml/badge.svg)](https://github.com/Crdzbird/MockingBird/actions/workflows/ci.yml)
[![license: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](https://github.com/Crdzbird/MockingBird/blob/main/LICENSE)

Mockingbird listens to the microphone and tells your Flutter app what it hears:
when someone starts and stops talking, in any language, and which sounds are
around, from music to a barking dog. It hands you only the audio that matters,
already compressed, so you never record or upload silence.

Everything runs on the device. No audio is sent anywhere, and there is no account
or API key.

**[Try it in your browser](https://crdzbird.github.io/MockingBird/)**

<img src="https://raw.githubusercontent.com/Crdzbird/MockingBird/main/packages/mockingbird/screenshots/demo.png" alt="The demo app hearing a human voice" width="300">

## What you can build

- Voice notes and dictation that start and stop by themselves
- A voice assistant that sends speech, and nothing else, to your server
- A wake word or short voice commands
- A baby, pet or machine monitor that reacts to sounds
- Calls and recordings with the background noise removed
- A check that the person speaking is the one who enrolled

Mockingbird does not turn speech into text. It finds the speech, and you pass it
to the recognizer of your choice.

## Install

```bash
flutter pub add mockingbird
```

Then allow the microphone on the platforms you ship to:

| Platform | Minimum version | What to add |
|---|---|---|
| Android | API 21 | `RECORD_AUDIO` in the manifest ([details](https://pub.dev/packages/mockingbird_android)) |
| iOS | 15.0 | `NSMicrophoneUsageDescription` in `Info.plist` ([details](https://pub.dev/packages/mockingbird_ios)) |
| macOS | 12.0 | the same key, and the audio-input entitlement ([details](https://pub.dev/packages/mockingbird_macos)) |
| Windows | 10 | nothing ([details](https://pub.dev/packages/mockingbird_windows)) |
| Linux | x64 or arm64 | nothing ([details](https://pub.dev/packages/mockingbird_linux)) |
| Web | any current browser | serve the page over https ([details](https://pub.dev/packages/mockingbird_web)) |

On Android and iOS, ask the user for the microphone before you start, for example
with [permission_handler](https://pub.dev/packages/permission_handler). macOS and
browsers ask on their own. The package needs Flutter 3.44 or newer.

## Quick start

Create an engine, start it and listen:

```dart
import 'package:mockingbird/mockingbird.dart';

await Mockingbird.initialize();
final engine = MockingbirdEngine.create(const MockingbirdConfig())..start();

engine.events.listen((event) {
  switch (event) {
    case MockingbirdSpeechBeginEvent():
      print('someone is talking');
    case MockingbirdSpeechEndEvent():
      print('they stopped');
    default:
      break;
  }
});
```

When you are done, call `await engine.dispose()`.

That uses the cheapest voice detector, which suits quiet places. For far fewer
false alarms in noise, plus sound names, noise removal and Opus compression, turn
everything on and set one sensitivity from 0 to 1:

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

The sound model (5 MB) downloads once, the first time you ask for it, and works
offline after that. For the download, release builds need the `INTERNET`
permission on Android and the network client entitlement on macOS. You can also
[bundle or host the model yourself](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md#models-on-first-use).

## Common tasks

**Save each thing someone says as a file**

```dart
engine.segments.listen((segment) {
  File('speech_${segment.id}.${segment.fileExtension}')
      .writeAsBytesSync(segment.toFile());
});
```

You get a WAV file by default, or an Ogg Opus file with
`MockingbirdEncoderConfig.oggOpus()`.

**Stream only the speech to a server**

```dart
engine.packets.listen((packet) => socket.add(packet.data));
```

**Name the sounds**

```dart
final labels = await MockingbirdModels.yamnetLabels();
engine.events.listen((event) {
  if (event case MockingbirdSoundClassEvent(:final classId, :final confidence)) {
    print('${labels[classId]} ${(confidence * 100).round()}%');
  }
});
```

**Change the sensitivity while it runs**

```dart
engine.updateConfig(MockingbirdConfig.sensitive(0.8));
```

**Use a file or a network stream instead of the microphone**

```dart
final engine = MockingbirdEngine.create(
  const MockingbirdConfig(backend: .hostPcm),
)..start();
engine.pushPcm(samples); // Int16List, mono, 16 kHz
```

The [Flutter guide](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md)
covers the rest:
[playing audio back](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md#playback),
[wake words](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md#keywords),
[recognizing a speaker](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md#speaker-verification),
[microphone choice, echo cancellation and background capture](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md#the-microphone)
and
[every setting](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md#configuration).

## How it works

1. **Capture.** Audio comes from the microphone, or from you.
2. **Clean up**, if you ask for it. RNNoise removes background noise.
3. **Detect.** A voice detector looks for speech. A second check notices sudden
   or unusual sounds. YAMNet can name what it hears, out of 521 kinds of sound.
4. **Deliver.** A segment opens when something is detected, starting slightly
   before it so the first syllable is not cut. While it is open you receive
   packets of audio, as Opus or plain PCM. In silence you receive nothing.

The work happens in a C++ engine on its own thread, reached through `dart:ffi`,
so it does not block your UI. On the web the same engine runs as WebAssembly.

## What it costs

| | On an Apple M3 Max |
|---|---|
| Fast voice detection | 0.14% of one CPU core |
| Neural voice detection | 0.74% |
| Everything on | 3.13% |
| Added to a macOS app | 22 MB |

Expect about three times the CPU on a recent iPhone and five to eight times on a
mid-range Android phone.
[How to keep it cheap](https://github.com/Crdzbird/MockingBird/blob/main/docs/flutter.md#keeping-it-cheap-on-phones).

## Is it the right package?

| You need | Use |
|---|---|
| Voice and sound detection, noise removal and compressed audio in one package | mockingbird |
| Speech to text, or text to speech | [sherpa_onnx](https://pub.dev/packages/sherpa_onnx) |
| The most accurate sound names | sherpa_onnx; its sound model scored higher in our tests |
| To record everything to a file | [record](https://pub.dev/packages/record) |
| Voice detection and nothing else | mockingbird, [vad_plus](https://pub.dev/packages/vad_plus) or [vad](https://pub.dev/packages/vad) |

The [full comparison](https://github.com/Crdzbird/MockingBird/blob/main/docs/comparison.md)
has features, CPU, memory, size and accuracy, and how each was measured.

## Example app

The [example](https://github.com/Crdzbird/MockingBird/tree/main/packages/mockingbird/example)
is the demo above, for every platform: presets, a sensitivity slider, a level
meter, the latest sound, and playback of the last ten seconds it captured.

## Help

Report problems and ask questions in the
[issue tracker](https://github.com/Crdzbird/MockingBird/issues). Mockingbird is
MIT licensed, and everything it bundles has a permissive license.
