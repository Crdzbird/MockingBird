# Building

Back to the [README](../README.md).

- [Prerequisites](#prerequisites)
- [Build and test](#build-and-test)
- [Benchmarks](#benchmarks)
- [Options](#options)
- [The build rules](#the-build-rules)
- [ONNX Runtime for the core build](#onnx-runtime-for-the-core-build)
- [Sanitizers](#sanitizers)
- [The Go and Python bindings](#the-go-and-python-bindings)
- [Building for the web](#building-for-the-web)
- [Running the Flutter demo on a device](#running-the-flutter-demo-on-a-device)

## Prerequisites

| Tool | Version | Notes |
|---|---|---|
| CMake | 3.24 or newer | |
| C++ compiler | Clang 17, GCC 13 or MSVC 2022, or newer | C++20, C11 |
| ONNX Runtime | 1.20 or newer | only for the neural detectors; see [below](#onnx-runtime-for-the-core-build) |

Everything else is vendored under `third_party/`: miniaudio, libfvad, PFFFT,
libopus and RNNoise are compiled into the library on every build.

## Build and test

```bash
cmake -S . -B build -DMOCKINGBIRD_ENABLE_TESTS=ON -DMOCKINGBIRD_ENABLE_NEURAL_VAD=ON
cmake --build build -j
./build/test_mockingbird
```

`test_mockingbird` runs 186 doctest cases with the neural detectors (168
without), including fuzz, stress and fault-injection cases.
`MOCKINGBIRD_TEST_AUDIO_OUTPUT=1` turns on a case that plays, muted, through the
machine's real output on every device backend.

On Windows, build with `--config Release` and run
`build/Release/test_mockingbird.exe`.

## Benchmarks

The same build makes two benchmarks. Results are in
[performance.md](performance.md).

```bash
./build/bench_mockingbird 20
./build/bench_latency 20
```

- `bench_mockingbird [seconds]` pushes synthetic audio through the engine faster
  than real time and prints the CPU share per feature. The argument is the
  seconds of audio per configuration (default 30).
- `bench_latency [seconds] [pushed]` delivers speech at the pace of a microphone and prints
  the p50, p95, p99 and maximum packet latency, and when the first
  `SPEECH_BEGIN` arrives (default 20).

`MOCKINGBIRD_BENCH_ONLY=<text>` runs only the configurations whose name contains
that text. `MOCKINGBIRD_BENCH_FIXTURES=<folder>` reads the models and clips from
another folder, for a benchmark copied to a device.

## Options

| Option | Default | Effect |
|---|---|---|
| `MOCKINGBIRD_BUILD_SHARED` | ON | build `libmockingbird.dylib` / `libmockingbird.so` (the bindings need this) |
| `MOCKINGBIRD_BUILD_STATIC` | ON | build `libmockingbird.a` (the tests link this) |
| `MOCKINGBIRD_VERSIONED_SONAME` | ON | give the shared library a versioned file name; the Linux and Windows plugins turn it off |
| `MOCKINGBIRD_RELOCATABLE` | OFF | on Linux, give the shared library only an `$ORIGIN` run path, so it looks for dependencies next to itself; the Linux plugin turns it on |
| `MOCKINGBIRD_ENABLE_NEURAL_VAD` | OFF | compile the neural detectors: Silero VAD, YAMNet, keywords and speaker verification; needs ONNX Runtime |
| `ONNXRUNTIME_ROOT` | empty | an extracted ONNX Runtime release to build against |
| `MOCKINGBIRD_ENABLE_TESTS` | OFF | build `test_mockingbird`, `bench_mockingbird` and `bench_latency` |
| `MOCKINGBIRD_ENABLE_EXAMPLES` | ON | build `examples/smoke.cpp` |
| `MOCKINGBIRD_ENABLE_LOG` | OFF | print init, model and backend diagnostics to stderr or logcat; release builds are silent without it |
| `MOCKINGBIRD_WASM_SIMD` | OFF | build WebAssembly with SIMD; only for Emscripten |

## The build rules

The root `CMakeLists.txt` holds the options and the targets. The rest is in
small modules under `cmake/`:

| Module | What it does |
|---|---|
| `mockingbird_sources.cmake` | globs `src/`; shared by the root, Android, Linux and Windows builds |
| `mockingbird_vendored.cmake` | the vendored libraries, compiled with their warnings off |
| `mockingbird_warnings.cmake` | the warning flags |
| `mockingbird_target.cmake` | what every build of the engine needs, shared, static or WebAssembly |
| `mockingbird_find_onnxruntime.cmake` | finds ONNX Runtime and links it |
| `mockingbird_onnxruntime.cmake` | downloads the [reduced ONNX Runtime](models.md#the-reduced-onnx-runtime) for the platform packages |
| `mockingbird_wasm.cmake` | the WebAssembly module and its JavaScript glue |

`tests/CMakeLists.txt` and `bench/CMakeLists.txt` hold the test and benchmark
targets. The project version is read from the public header.

## ONNX Runtime for the core build

On macOS, `brew install onnxruntime` is found automatically. Elsewhere, extract
a release from
[Microsoft's releases page](https://github.com/microsoft/onnxruntime/releases)
and pass its folder as `-DONNXRUNTIME_ROOT=...`, which is what CI does on Linux
and Windows. On Windows the build copies that release's `onnxruntime.dll` next
to the test program.

If `MOCKINGBIRD_ENABLE_NEURAL_VAD` is on but ONNX Runtime is not found, CMake
prints a warning and builds without the neural detectors.

## Sanitizers

```bash
cmake -S . -B build-asan -DMOCKINGBIRD_ENABLE_TESTS=ON \
      -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g" \
      -DCMAKE_C_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer -g"
cmake --build build-asan -j && ./build-asan/test_mockingbird
```

```bash
cmake -S . -B build-tsan -DMOCKINGBIRD_ENABLE_TESTS=ON \
      -DCMAKE_CXX_FLAGS="-fsanitize=thread -fno-omit-frame-pointer -g" \
      -DCMAKE_C_FLAGS="-fsanitize=thread -fno-omit-frame-pointer -g"
cmake --build build-tsan -j && ./build-tsan/test_mockingbird
```

## The Go and Python bindings

With the library built in `build/`:

```bash
cd bindings/go
go test ./...
go run ./example -preset everything -file ../../tests/fixtures/hello.wav
```

```bash
cd bindings/python
python3 -m unittest discover -s tests -v
python3 example.py --preset everything --file ../../tests/fixtures/hello.wav --tap
```

The Go example accepts `-preset` (`voice`, `everything`, `anomaly`,
`denoised-voice`, `music`), `-file` for a 16-bit mono WAV, and per-feature
flags: `-vad`, `-anomaly`, `-soundclass`, `-rnnoise`, `-codec`, `-sensitivity`,
`-gate`, `-seconds`.

Python's `push_pcm` accepts `bytes`, `array('h')`, `memoryview` and numpy
`int16` arrays. More in [bindings/go/README.md](../bindings/go/README.md) and
[bindings/python/README.md](../bindings/python/README.md).

## Building for the web

The engine compiles to WebAssembly with Emscripten. The worker then runs inline
on the caller's thread, so a page needs no cross-origin isolation, and the build
leaves out the capture backends; the Flutter web package captures through Web
Audio and pushes PCM in. The neural detectors run in the browser too, through a
minimal ONNX Runtime linked into the module.

```bash
scripts/build_ort_wasm.sh ~/src/onnxruntime   # once: ONNX Runtime for WebAssembly
ORT_WASM=build-ort-wasm scripts/build_wasm.sh # both builds of the engine, with ONNX Runtime
node tests/wasm/smoke.mjs                     # pushes the speech fixture through the build
node tests/wasm/smoke.mjs simd ogg            # the SIMD build, with Ogg Opus
node tests/wasm/neural.mjs build-wasm-simd    # Silero and YAMNet, against the native results
```

`build_ort_wasm.sh` builds ONNX Runtime from a v1.32.0 checkout as two static
WebAssembly libraries, with and without SIMD, reduced to the operators in
`scripts/ort_ops.config`. It uses the Emscripten on `PATH` instead of
downloading its own, so both sides share a toolchain. That runtime reads only
the `.ort` format, so the web loads `silero_vad.ort` and `yamnet_3s.ort`, which
`scripts/convert_models_ort.sh` writes from the `.onnx` models; it also
regenerates the operator list. Without `ORT_WASM`, `build_wasm.sh` builds the
engine with no neural detectors.

`build_wasm.sh` builds the engine twice. `MOCKINGBIRD_WASM_SIMD=ON` compiles with
WebAssembly SIMD and lets Emscripten translate the SSE and AVX intrinsics in
RNNoise and PFFFT, and ONNX Runtime has its own SIMD build. Each build has its
own glue file. The web package loads the SIMD pair where `WebAssembly.validate`
accepts a SIMD module and the plain pair elsewhere. On the bundled fixtures the
browser builds give exactly the native detections: the same speech starts and
the same sound classes in the same order.

The web package's own tests run the module in Chrome with a synthetic
microphone, and the capture worklet on its own in Node:

```bash
cd packages/mockingbird_web
CHROME_EXECUTABLE=../../scripts/chrome_fake_mic.sh flutter test --platform chrome
node --test test/worklet
```

The player works on the web through the same C code with the HOST_PCM backend,
as [architecture.md](architecture.md#playback-path) describes. Browsers allow
sound only after a user gesture, so call `MockingbirdPlayer.start` from one (a
button press). Started without one, the player waits silently and a later
`resume` from a gesture lets it play. Rebuild the module with `build_wasm.sh`
after a change to the player's or decoder's entry points.

`src/web/` holds the shim the JavaScript side calls: config fields, event,
packet and stats records are reached by numbered accessors, so no struct layout
is duplicated outside C++.

## Running the Flutter demo on a device

The example app in `packages/mockingbird/example` is a live demo with presets
(Balanced, Voice only, Everything, Anomaly watch, Sound ID), a sensitivity
slider that retunes the running engine, an RNNoise toggle, a level meter and the
full stats card.

Toolchain used for the current release: Flutter 3.50.2, Dart 3.14, Xcode 27,
Android NDK r30, compileSdk 37, minSdk 21. The example uses Gradle 9.9.4 and
Android Gradle plugin 9.4.1, with the built-in Kotlin that version 9 of the
plugin provides; the Android package is migrated to it too.

```bash
cd packages/mockingbird/example
flutter devices                      # list targets
flutter run -d macos
flutter run -d <iphone-or-simulator-id>
flutter run -d <android-device-id>
flutter run -d chrome
```

The integration tests exercise the native library on the chosen device,
including the Silero and YAMNet loads through ONNX Runtime:

```bash
flutter test integration_test -d <device-id>
```

On an iOS simulator under heavy load, Flutter can miss the moment the app
starts and then wait forever after "Xcode build done". If that happens, run the
tests again, or use `python3 ../../../scripts/ios_integration_tests.py
<simulator-udid>` from the example directory, as CI does: it notices and starts
over.

The first run on a fresh device or simulator downloads YAMNet and the speaker
model, 13.5 MB together. That happens in one test with a ten-minute timeout, so
a slow network fails there and not in the model or speaker tests, which then
open the kept files and only time the engine.

Notes for Android devices:

- A debug APK carries every ABI plus debug assets and is about 270 MB. Android
  refuses an install without roughly twice that free. For a phone that is low on
  space, build `flutter build apk --release --split-per-abi` and install
  `build/app/outputs/flutter-apk/app-arm64-v8a-release.apk`, which is far
  smaller ([size](models.md#the-reduced-onnx-runtime)).
- Grant the microphone before launching if you want to skip the prompt: `adb
  shell pm grant io.mockingbird.example android.permission.RECORD_AUDIO`.

Unit tests and analysis for the Dart package:

```bash
cd packages/mockingbird
flutter analyze
flutter test
```
