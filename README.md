# Mockingbird

Mockingbird is a native audio engine with a plain C ABI. It captures microphone
audio, optionally denoises it, detects human voice in any language and
non-speech acoustic events, classifies what it hears, and streams only the
relevant audio out as encoded packets. The same engine is used from
Dart/Flutter, Go and Python through the bindings in this repository, and from
any other language that can call C.

It runs live on Android, iOS, macOS, Linux, Windows and, as WebAssembly, in the
browser. The core is fuzzed, stress-tested and fault-injected, and it runs clean
under AddressSanitizer, UndefinedBehaviorSanitizer and ThreadSanitizer.

- Source: https://github.com/Crdzbird/MockingBird
- Live demo in the browser: https://crdzbird.github.io/MockingBird/
- Flutter package: https://pub.dev/packages/mockingbird
- Issues: https://github.com/Crdzbird/MockingBird/issues

## Documentation

| Page | What is in it |
|---|---|
| [docs/architecture.md](docs/architecture.md) | threads and queues, playback, the C ABI rules, wake signals, queued lifecycle calls, capture mode |
| [docs/building.md](docs/building.md) | prerequisites, options, tests, benchmarks, sanitizers, the web build, the Flutter demo |
| [docs/models.md](docs/models.md) | the models and how they are found, keywords, speaker verification, ONNX Runtime and its telemetry |
| [docs/platforms.md](docs/platforms.md) | Android, iOS, macOS, Linux and Windows integration notes |
| [docs/performance.md](docs/performance.md) | CPU cost, latency, accuracy, and what was measured and not adopted |
| [docs/contributing.md](docs/contributing.md) | code rules, checks before a push, native copies, releases |
| [docs/improvement-plan.md](docs/improvement-plan.md) | the plan for the versions after 0.2.3 |
| [Flutter](packages/mockingbird/README.md), [Go](bindings/go/README.md), [Python](bindings/python/README.md) | API notes for each binding |
| [mockingbird.h](include/mockingbird/mockingbird.h) | the C API, documented call by call |

## What it does

| Stage | Component | Notes |
|---|---|---|
| Capture | Oboe (Android), Core Audio (Apple), miniaudio (Linux, Windows) | int16 mono at 8, 16, 32 or 48 kHz |
| Preprocess (optional) | RNNoise 0.2, full model | recurrent noise suppression, bridged to its native 48 kHz |
| Voice detection | libfvad (fast) or Silero v6 through ONNX Runtime (neural) | language-agnostic |
| Anomaly gate | RMS, spectral flux and centroid z-scores (PFFFT) | adaptive rolling background |
| Sound classification | YAMNet through ONNX Runtime | all 521 AudioSet classes |
| Keyword spotting (optional) | openWakeWord's front end through ONNX Runtime | your own openWakeWord keyword models |
| Speaker verification (optional) | CAM++ speaker embeddings through ONNX Runtime | is each utterance the enrolled person |
| Encode | libopus, raw or in Ogg, or PCM | per segment |
| Decode (optional) | libopus decoder with packet loss concealment | any Opus packet, 8 to 48 kHz, mono or stereo |
| Play (optional) | jitter buffer on Core Audio, Oboe, miniaudio, or Web Audio | Opus or PCM packets ordered by timestamp |

A segment opens when the voice detector or the anomaly gate triggers. Packets
flow only while a segment is open, so the host receives speech and events, not
the silence in between.

- One sensitivity dial in `0..1` sets every detector's thresholds; each can also
  be set on its own. `mockingbird_update_config` retunes a running engine with
  no teardown, no model reload and no loss of detector state.
- Input level per frame in dBFS, and an optional ungated PCM stream for
  waveforms or full archives alongside the gated packets.
- A silence gate that skips the expensive stages on quiet input, opt-in adaptive
  degradation under load, and worker health counters in the stats.
- Deterministic output. Timestamps depend only on frame position, never on
  wall-clock time, and a conformance harness checks that the Go, Dart and Python
  bindings produce byte-identical output.
- Live or offline: capture from the microphone, or push your own PCM to run
  files, network audio or test vectors through the same pipeline.
- Whole utterances. Each segment ends on a packet flagged LAST, a length cap
  splits long ones, and with Ogg Opus a segment's packets form a playable
  `.opus` file. The Flutter package also hands over each finished segment as a
  WAV or Ogg Opus file.
- Platform echo cancellation, gain control and noise suppression on request,
  input device listing and selection, and capture that survives interruptions
  and headset or default-device changes, with an event for each.
- Playback of packets from this engine or from a sender across a network.
- Nothing leaves the device. The engine writes nothing to disk, logs no audio,
  and switches off ONNX Runtime's telemetry.

## Quick start

### Flutter

Apps need nothing from this repository: `flutter pub add mockingbird`. The
version on pub.dev is older than these sources; see
[what is published](docs/contributing.md#the-flutter-packages-and-pubdev).
The package is a federated plugin. Dart reaches the C ABI through `dart:ffi` with
no platform channels on the hot path, and events, packets and stats arrive as
streams.

```dart
import 'package:mockingbird/mockingbird.dart';

await Mockingbird.initialize();
final engine = MockingbirdEngine.create(
  MockingbirdConfig.sensitive(
    0.6,
    neuralVadModelPath: await MockingbirdModels.neuralVadPath(),
    soundClassModelPath: await MockingbirdModels.soundClassPath(),
    denoise: true,
    performance: const MockingbirdPerformanceConfig.mobile(),
  ),
)..start();
engine.events.listen((event) => switch (event) {
      MockingbirdSpeechBeginEvent() => print('voice'),
      MockingbirdSoundClassEvent(:final category, :final confidence) =>
        print('$category ${(confidence * 100).round()}%'),
      _ => null,
    });
```

### C, Go and Python

These need the native library. Build it once from the root, with the
[prerequisites](docs/building.md#prerequisites) installed. The Go and Python
bindings look for it in `build/`, so keep that directory name.

```bash
git clone https://github.com/Crdzbird/MockingBird.git
cd MockingBird
cmake -S . -B build -DMOCKINGBIRD_ENABLE_NEURAL_VAD=ON
cmake --build build -j
```

C, with [wake signals, queued calls and playback](docs/architecture.md) described
separately:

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

Go, module `github.com/Crdzbird/MockingBird/bindings/go`, with the two models from
`tests/fixtures/`:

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

Python, pure ctypes with no build step, CPython 3.10 or newer:

```python
import mockingbird

with mockingbird.Engine(mockingbird.Config()) as engine:
    engine.start()
    for event in engine.events(timeout=10):
        match event:
            case mockingbird.Event(type=mockingbird.EventType.SPEECH_BEGIN):
                print("voice, any language")
```

## Repository layout

```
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
| ONNX Runtime | 1.32.0, reduced and built by `.github/workflows/onnxruntime.yml` for the Flutter packages; CocoaPods `onnxruntime-c ~> 1.30`; Homebrew for the core build | MIT, linked rather than vendored |
| doctest | 2.5.3 | MIT, tests only |
