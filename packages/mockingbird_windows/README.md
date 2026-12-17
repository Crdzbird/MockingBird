# mockingbird_windows

The Windows implementation of the
[mockingbird](https://pub.dev/packages/mockingbird) plugin. It is endorsed, so
depending on `mockingbird` includes it automatically.

## What it bundles

- The Mockingbird engine compiled from source with MSVC into `mockingbird.dll`:
  capture, RNNoise, libfvad, the anomaly gate, the Opus and Ogg Opus encoders,
  and the ONNX Runtime detectors (Silero VAD and YAMNet).
- A reduced ONNX Runtime 1.32.0 for x64 or ARM64, linked into the engine library, so
  the app carries no separate ONNX Runtime. The build downloads it from this
  project's GitHub release once per build tree and checks its SHA-256.
- Microphone capture through miniaudio's WASAPI backend.

The DLL sits next to the app's executable, and a copy of ONNX Runtime that ships
with Windows is never loaded. The Dart side reaches the C ABI through `DynamicLibrary.open`.
There are no platform channels.

## Requirements

- Visual Studio 2022 with the C++ desktop workload, which also provides CMake.
- Microphone access allowed for desktop apps under Settings, Privacy and
  security, Microphone. Engines created with `MockingbirdBackend.hostPcm` do
  not touch the microphone.
