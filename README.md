<p align="center">
  <img src="brand/banner.png" alt="Mockingbird: on-device audio detection for Flutter, Go, Python and C" width="100%">
</p>

[![pub package](https://img.shields.io/pub/v/mockingbird.svg)](https://pub.dev/packages/mockingbird)
[![CI](https://github.com/Crdzbird/MockingBird/actions/workflows/ci.yml/badge.svg)](https://github.com/Crdzbird/MockingBird/actions/workflows/ci.yml)
[![license: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

Mockingbird listens to audio and tells your app what it hears: when someone
starts and stops talking, in any language, and which sounds are around, from
music to a barking dog. It hands you only the audio that matters, cleaned up and
compressed if you like, and nothing while it is quiet.

Everything runs on the device. No audio is sent anywhere, and there is no account
or API key.

**[Try it in your browser](https://crdzbird.github.io/MockingBird/)**, or pick your
language:

| You write | Start here | Runs on |
|---|---|---|
| Flutter | [packages/mockingbird](packages/mockingbird/README.md) | Android, iOS, macOS, Windows, Linux, web |
| Go | [bindings/go](bindings/go/README.md) | macOS, Linux |
| Python | [bindings/python](bindings/python/README.md) | macOS, Linux |
| C, or anything that calls C | [mockingbird.h](include/mockingbird/mockingbird.h) | every platform above |

## What it does

| Mockingbird | How |
|---|---|
| **Finds speech** | in any language, with a very cheap detector or a neural one that holds up better in noise |
| **Names sounds** | speech, music, animals, alarms and more, 521 kinds in all |
| **Notices the unusual** | a bang or a sudden change, even if it cannot name it |
| **Removes noise** | before detecting, if you ask for it |
| **Hears keywords** | a wake word or a command, from a model you train |
| **Recognizes a speaker** | tells you whether it was the person you enrolled |
| **Delivers audio** | only while something is happening, as Opus or plain PCM, starting slightly before the sound |
| **Plays audio** | from itself or from the network, smoothing over late and missing packets |

It works from the microphone or from audio you give it, such as a file or a call.
It does not turn speech into text: it finds the speech, and you pass it to the
recognizer of your choice.

## How it works

```mermaid
flowchart LR
    A["Microphone<br/>or your audio"] --> B["Remove noise<br/>(optional)"]
    B --> C{"Speech or an<br/>unusual sound?"}
    C -- no --> D["Nothing is sent"]
    C -- yes --> E["Events and<br/>audio packets"]
    B --> F["Name the sound<br/>(optional)"] --> E
```

A C++ engine does the work on a thread of its own. Your app gets two streams:
**events** ("speech began", "this is music") and **packets** of audio. Packets
belong to a **segment**, the stretch of audio from when something was detected
until it stopped.

The result depends only on the audio: the same input gives the same output from
every language, byte for byte, and a test checks that. The engine writes nothing
to disk and logs no audio.

## Quick start

### Flutter

```bash
flutter pub add mockingbird
```

```dart
import 'package:mockingbird/mockingbird.dart';

await Mockingbird.initialize();
final engine = MockingbirdEngine.create(const MockingbirdConfig())..start();

engine.events.listen((event) {
  if (event is MockingbirdSpeechBeginEvent) print('someone is talking');
});
```

You also need the microphone permission. The
[package README](packages/mockingbird/README.md) covers that and the common tasks,
and the [Flutter guide](docs/flutter.md) covers everything. pub.dev still has
version 0.1.0; this page describes the next release.

### Build the library for Go, Python and C

Install the [prerequisites](docs/building.md#prerequisites), then build once. The
Go and Python bindings look for the library in `build/`, so keep that name.

```bash
git clone https://github.com/Crdzbird/MockingBird.git
cd MockingBird
cmake -S . -B build -DMOCKINGBIRD_ENABLE_NEURAL_VAD=ON
cmake --build build -j
```

### Python

CPython 3.10 or newer, with nothing else to build:

```python
import mockingbird

with mockingbird.Engine(mockingbird.Config()) as engine:
    engine.start()
    for event in engine.events(timeout=10):
        match event:
            case mockingbird.Event(type=mockingbird.EventType.SPEECH_BEGIN):
                print("voice, any language")
```

### Go

The models are in `tests/fixtures/`:

```go
e, err := mockingbird.New(mockingbird.Sensitive(0.6,
    mockingbird.WithNeuralVADModel("silero_vad.onnx"),
    mockingbird.WithSoundClassModel("yamnet_3s.onnx"),
    mockingbird.WithPerformance(mockingbird.MobilePerformance())))
if err != nil { /* handle */ }
if err := e.Start(); err != nil { /* handle */ }
for ev := range e.Events() {
    if ev.Type == mockingbird.EventSpeechBegin { /* voice, any language */ }
}
```

### C

```c
#include <mockingbird/mockingbird.h>

mockingbird_config_t cfg;
mockingbird_config_defaults(&cfg);   /* the microphone, fast VAD, the anomaly gate */
/* or cfg.backend = MOCKINGBIRD_BACKEND_HOST_PCM, and call mockingbird_push_pcm */
mockingbird_engine_t* e = NULL;
if (mockingbird_create(&cfg, &e) != MOCKINGBIRD_OK) { /* handle */ }
if (mockingbird_start(e) != MOCKINGBIRD_OK) { /* handle */ }

/* repeat while the engine runs */
mockingbird_packet_t pkt;
while (mockingbird_drain(e, &pkt) == MOCKINGBIRD_OK) {
    /* use pkt.data[0..pkt.size), then release the borrowed slot */
    mockingbird_release(e, &pkt);
}
mockingbird_event_t ev;
while (mockingbird_poll_event(e, &ev) == MOCKINGBIRD_OK) { /* SPEECH_BEGIN, ANOMALY, ... */ }

mockingbird_stop(e);
mockingbird_destroy(e);
```

## Documentation

| I want to | Read |
|---|---|
| use it in a Flutter app | [Flutter guide](docs/flutter.md) |
| know what it costs and how accurate it is | [performance](docs/performance.md) |
| choose between this and another package | [comparison](docs/comparison.md) |
| set it up on a platform | [platforms](docs/platforms.md) |
| add keywords or know a speaker | [models](docs/models.md) |
| understand how it is built | [architecture](docs/architecture.md) |
| build and test it | [building](docs/building.md) |
| change it or release it | [contributing](docs/contributing.md) |

Questions and problems go to the
[issue tracker](https://github.com/Crdzbird/MockingBird/issues).

## Repository layout

```
brand/                 logo, banner and social preview image
include/mockingbird/   the C ABI, one header
src/                   the engine; docs/architecture.md describes its folders
cmake/                 the build rules, shared by every CMake build
third_party/           vendored, permissive-only dependencies
tests/                 the doctest suite and the audio and model fixtures
bench/                 CPU and latency benchmarks, package comparison, accuracy
models/                models the Flutter package downloads on first use
packages/              the Flutter plugin, eight packages, and the example app
bindings/go/           cgo binding, example and tests
bindings/python/       ctypes binding, example and tests
examples/conformance/  Go, Dart and Python byte-parity harness
examples/smoke.cpp     minimal C++ passthrough check
scripts/               version, sync, model and ONNX Runtime build scripts
```

## Licensing

Mockingbird is released under the MIT license (see [LICENSE](LICENSE)). Its
dependencies are permissive-only, with no GPL or LGPL code:

| Dependency | Version | License |
|---|---|---|
| miniaudio | 0.11.26 | public domain / MIT-0 |
| libfvad | 1.0 | BSD-3-Clause (WebRTC) and MIT |
| PFFFT | 1.3.2 of the maintained fork, float FFT only; see `third_party/pffft/VENDORED_FROM.txt` | BSD-like (FFTPACK-derived) |
| libopus | 1.6.1 release, DRED/OSCE weights and autotools output trimmed; see `third_party/opus/VENDORED_FROM.txt` | BSD-3-Clause |
| RNNoise | 0.2 release with the full `0b50c45` model; see `third_party/rnnoise/VENDORED_FROM.txt` | BSD-3-Clause (Xiph) |
| Silero VAD | v6.3 model | MIT |
| YAMNet | TensorFlow Hub model, converted | Apache-2.0 |
| CAM++ speaker embedding model | 3D-Speaker `speech_campplus_sv_zh_en_16k-common_advanced`, sherpa-onnx's export | Apache-2.0 |
| LibriSpeech clips in `tests/fixtures` | test-clean | CC BY 4.0 |
| openWakeWord mel spectrogram and speech embedding models | v0.5.1 release; the embedding model re-implements Google's `speech_embedding` | Apache-2.0 |
| ONNX Runtime | 1.32.0, reduced and built by `.github/workflows/onnxruntime.yml` for the Flutter packages; Homebrew for the core build | MIT, linked rather than vendored |
| doctest | 2.5.3 | MIT, tests only |
