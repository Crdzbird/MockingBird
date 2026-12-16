# Platform integration notes

Back to the [README](../README.md).

- [Android](#android)
- [iOS and macOS](#ios-and-macos)
- [Linux and Windows](#linux-and-windows)

These are the requirements that make the native library link and capture
correctly on each platform. They are already encoded in the build files under
`packages/`; this page explains why they are there. The web is covered in
[building.md](building.md#building-for-the-web), and the copies of the engine
sources inside each package in
[contributing.md](contributing.md#the-native-copies-inside-the-platform-packages).

## Android

Package: `packages/mockingbird_android`.

- NDK r28 or newer (the plugin pins r30) with `-Wl,-z,max-page-size=16384` and
  `-Wl,-z,common-page-size=16384` for the 16 KB page alignment Android 15
  requires. Oboe 1.10 and ONNX Runtime 1.26 and later ship aligned libraries.
- Oboe 1.11.2 comes through Prefab. ONNX Runtime is the
  [reduced static build](models.md#the-reduced-onnx-runtime), linked into
  `libmockingbird.so` with `--exclude-libs,ALL`, so the app carries no
  `libonnxruntime.so` and an app that loads another ONNX Runtime does not clash
  with it.
- `abiFilters arm64-v8a, x86_64`.
- Playback needs no permission; `RECORD_AUDIO` is only for capture.
- Audio focus is a Java API with no NDK counterpart, so the plugin's Kotlin side
  (`MockingbirdAudioFocus`) holds it on a method and an event channel, the only
  channels in the plugin. `MockingbirdPlayer.start` requests `AUDIOFOCUS_GAIN`
  for `USAGE_MEDIA` and `CONTENT_TYPE_SPEECH`, accepting a delayed grant, and
  `stop` abandons it. A transient loss pauses the player until focus returns,
  `CAN_DUCK` lowers it to a fifth, and a permanent loss or
  `ACTION_AUDIO_BECOMING_NOISY` (headphones unplugged) pauses it until the app
  resumes. An app driving the C ABI without Flutter requests focus itself.
- The Oboe output resamples with Oboe's converter and reopens on a new route
  when its stream disconnects.
- The plugin's CMake file builds the engine from the copy in
  `android/src/main/native`, with the shared rules in that copy's `cmake/`.

## iOS and macOS

Packages: `packages/mockingbird_ios` and `packages/mockingbird_macos`.

- CocoaPods: the podspec copies the C and C++ tree into the pod and compiles it
  inline, so the symbols land in the host app. Linkage is static
  (`use_frameworks! :linkage => :static`) because ONNX Runtime ships a static
  xcframework.
- FFI symbol export. `DynamicLibrary.process()` searches the executable's
  dynamic symbol table. With static linkage the linker keeps only objects
  referenced at link time, and the C ABI is only referenced at runtime from
  Dart. Two pieces keep the symbols: `MockingbirdPlugin.register()` references
  the ABI under a never-true guard, and the podspec adds `-Wl,-export_dynamic`
  to the consumer target.
- Swift Package Manager. Each plugin ships a `Package.swift` next to its
  podspec. SwiftPM needs a target's sources inside the package, so
  `Sources/mockingbird_native/` holds a copy of the engine tree, refreshed by
  `scripts/sync_native.sh`. Three details matter:
  - `rnnoise/src` must not be on the header search path. RNNoise vendors a fork
    of celt whose headers shadow those of opus and miscompile it silently.
  - Under SwiftPM the C engine is its own module, so `MockingbirdPlugin.swift`
    does `#if canImport(mockingbird_native) import mockingbird_native`.
  - ONNX Runtime is a binary target: the reduced static xcframework, pinned by
    URL and checksum. The CocoaPods build uses Microsoft's `onnxruntime-c` pod
    (`~> 1.30`, the newest version CocoaPods has), which reads the same `.ort` models. Both paths need iOS 15 and
    macOS 12.
- Microphone capture. On iOS a RemoteIO unit cannot capture until an
  `AVAudioSession` with the record category is active; the Core Audio backend
  does this. `permission_handler` needs `PERMISSION_MICROPHONE=1` in the app
  Podfile or it reports denied. On macOS a HALOutput unit must be bound to the
  default input device or it captures silence; the backend does this too. The
  demo requests authorization through `AVCaptureDevice.requestAccess`, and the
  app carries the audio-input entitlement and usage string.
- The iOS audio session. Capture and playback share one `AVAudioSession`
  (`src/platform/apple_audio_session.mm`), counted by holder: `Record` for
  capture alone, exactly as before; `Playback` for a player alone, which plays
  with the ring/silent switch on silent; `PlayAndRecord` with
  `DefaultToSpeaker` and `AllowBluetoothA2DP` when both run; and
  `PlayAndRecord` in `VoiceChat` mode for voice processing. The session goes
  inactive, letting other apps resume, only when the last holder lets go. The
  player's output is a RemoteIO unit: an interruption (a call, Siri, an alarm)
  stops it and it restarts when iOS sets `ShouldResume`; the old route going
  away (headphones unplugged, Bluetooth off) pauses it until the app resumes,
  and a new route is followed. An app that plays in the background adds
  `audio` to `UIBackgroundModes`; the app sets its own session only if it
  needs a category the engine does not choose. On macOS the default output
  unit moves to a new default device by itself.

## Linux and Windows

Packages: `packages/mockingbird_linux` and `packages/mockingbird_windows`.

- Both are FFI plugins: Flutter runs the plugin's CMake file, which builds the
  engine with the root `CMakeLists.txt` copied into `native/` and bundles the
  shared library with the app.
- ONNX Runtime is the [reduced static build](models.md#the-reduced-onnx-runtime),
  for x64 or arm64, linked into `libmockingbird.so` or `mockingbird.dll`. That
  library is the only one the plugin bundles; there is no separate ONNX Runtime
  library next to the app. The archive is downloaded once per build tree, and the
  build fails if its SHA-256 differs from the pinned value. Setting
  `MOCKINGBIRD_ORT_DIR` to a folder of unpacked archives, as
  `scripts/build_ort_static.sh` leaves them, skips the download.
- On Linux the archive's symbols stay hidden, as on Android, and
  `libmockingbird.so` carries only an `$ORIGIN` run path, so nothing in the
  binary points at the build machine.
- On Windows the static ONNX Runtime uses MSVC's release C runtime, so the engine
  does too, in debug builds as well. It shares only C types with its host.
- Capture is miniaudio: PulseAudio or ALSA on Linux, loaded at run time, and
  WASAPI on Windows. The engine builds with Clang or GCC on Linux and with MSVC
  on Windows.
