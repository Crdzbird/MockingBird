# Contributing

Back to the [README](../README.md).

- [Code rules](#code-rules)
- [Commit messages](#commit-messages)
- [Before you push](#before-you-push)
- [What CI runs](#what-ci-runs)
- [Regenerating the Dart FFI bindings](#regenerating-the-dart-ffi-bindings)
- [Adding a C++ source file](#adding-a-c-source-file)
- [Adding a C ABI entry point](#adding-a-c-abi-entry-point)
- [The native copies inside the platform packages](#the-native-copies-inside-the-platform-packages)
- [The Flutter packages and pub.dev](#the-flutter-packages-and-pubdev)
- [Releasing a version](#releasing-a-version)

## Code rules

These apply to C++, Dart, Go and Python alike:

- One type per file. A file holds one class, struct or enum and the free
  functions that belong to it. Nested private helpers are fine.
- At most 100 lines per file. Split by concern, not by line count: a class whose
  implementation needs more goes into one file per method group.
- No comments inside function bodies. A file starts with one to three lines
  saying what it is for and why it exists; everything else is carried by names
  and structure.
- Dart follows `very_good_analysis` with warnings as errors, uses modern
  language features (sealed classes, patterns, extension types), and never uses
  `unawaited`. Awaiting is the rule.
- Go passes `golangci-lint`. Python keeps to the standard library.
- Includes in `src/` are root-relative (`"detect/detector.hpp"`,
  `"worker/worker.hpp"`).

## Commit messages

Write them as a changelog entry a colleague would write: what changed, why, and
what was verified. No attribution trailers, no emoji, no generated-by lines.

## Before you push

Run what your change touches. The full set the maintainers run before a core
change is:

```bash
cmake --build build --target mockingbird test_mockingbird bench_mockingbird bench_latency -j
./build/test_mockingbird
./build-asan/test_mockingbird
./build-tsan/test_mockingbird
./build/bench_mockingbird
./build/bench_latency
examples/conformance/run.sh
```

[building.md](building.md#sanitizers) shows how to make the two sanitizer builds.

The conformance harness must report the same digest before and after a core
change; the reference for the bundled fixture is `0x88587912845f408a`. A change
that moves it has altered the engine's output and needs a deliberate decision.

For a binding change, also run that binding's tests, and for the Flutter package
run `flutter analyze`, `flutter test`, and the integration tests on at least one
device.

## What CI runs

On every pull request and every push to the main branch:

- the version check, `python3 scripts/set_version.py --check`
- the C++ tests on macOS without the neural detectors, and on Linux (GCC) and
  Windows (MSVC) with them
- the sanitizer builds
- a check that the native copies match the root
- the Go tests, also with the race detector, and the Python tests, on macOS and
  Linux
- Dart analysis and tests
- the example app's integration tests on Linux, Windows, an Android emulator and
  an iOS simulator, with a release build on Linux, Windows and Android
- the web package's tests in Chrome
- the conformance harness

## Regenerating the Dart FFI bindings

The Dart binding is generated from `include/mockingbird/mockingbird.h`. After
changing the header:

```bash
cd packages/mockingbird_platform_interface && dart run ffigen --config ffigen.yaml
```

## Adding a C++ source file

Put it under `src/`. No build file needs an edit: every CMake build globs the
tree through `cmake/mockingbird_sources.cmake`, and the podspecs and Swift
packages glob it on their own. A new `tests/*.cpp` is picked up the same way.
Then refresh the [native copies](#the-native-copies-inside-the-platform-packages).

Because every build sees every file, a file meant for one platform guards itself
with `__APPLE__`, `__EMSCRIPTEN__` or its negation, or `MOCKINGBIRD_HAVE_OBOE`.
The files in `src/web/`, the inline worker driver and the host-only backend
factory are guarded by `__EMSCRIPTEN__` this way.

## Adding a C ABI entry point

1. Declare it in `include/mockingbird/mockingbird.h`.
2. Wrap its body in `guarded` from `src/api/guarded.hpp` if anything in it can
   throw.
3. Name it in the Swift anchor of both Apple plugins so the static linker keeps
   its object.
4. Add it to `scripts/wasm_exports.txt`.
5. Regenerate the Dart bindings.
6. Give the web package a `dart:js_interop` member for it.

## The native copies inside the platform packages

A pub.dev package must be self-contained, so `mockingbird_android`,
`mockingbird_ios`, `mockingbird_macos`, `mockingbird_linux` and
`mockingbird_windows` each carry a copy of `include/`, `src/`, `cmake/` and the
vendored third-party sources, and their build files point at that copy. The
Linux and Windows copies also hold the root `CMakeLists.txt`. The repository root
stays the only place to edit. After any change there, run:

```bash
scripts/sync_native.sh
```

and commit the result; CI fails when the copies drift.

## The Flutter packages and pub.dev

The plugin is eight packages, all on pub.dev:
[mockingbird](https://pub.dev/packages/mockingbird),
[mockingbird_platform_interface](https://pub.dev/packages/mockingbird_platform_interface),
[mockingbird_android](https://pub.dev/packages/mockingbird_android),
[mockingbird_ios](https://pub.dev/packages/mockingbird_ios),
[mockingbird_macos](https://pub.dev/packages/mockingbird_macos),
[mockingbird_linux](https://pub.dev/packages/mockingbird_linux),
[mockingbird_windows](https://pub.dev/packages/mockingbird_windows) and
[mockingbird_web](https://pub.dev/packages/mockingbird_web).

In this repository they form a pub workspace (the `pubspec.yaml` at the root),
so `flutter pub get` anywhere in it resolves them against each other while their
pubspecs declare the hosted versions pub.dev needs. A project outside the
workspace that needs the local sources, such as the comparison benchmark, adds
`dependency_overrides` with paths.

## Releasing a version

Versions follow semantic versioning since 1.0.0. Removing or changing something
in the C ABI, the Dart API or the Go and Python bindings needs a new major
version. Additions, new event types included, need a minor one.

1. Add a section for the new version at the top of every package's changelog.
2. Write the version everywhere:

   ```bash
   python3 scripts/set_version.py X.Y.Z
   ```

   The header holds the version, and CMake and the engine read it from there. The
   script writes the header and every file that repeats it: the pubspecs, the
   podspecs, the generated Dart bindings and the Python package. With `--check`
   it changes nothing and fails if a file disagrees or a package changelog does
   not start with that version's section.
3. Rebuild the WebAssembly, as [building.md](building.md#building-for-the-web)
   describes, and run `scripts/sync_native.sh`.
4. Run `dart pub publish --dry-run` in each package.
   CI also builds an untouched new app with `scripts/build_new_app.sh`, because
   the example sets SDK versions that a new app does not.
5. Publish in dependency order: `mockingbird_platform_interface`; then
   `mockingbird_android`, `mockingbird_ios`, `mockingbird_macos`,
   `mockingbird_linux`, `mockingbird_windows` and `mockingbird_web`; then
   `mockingbird`. Each one must be visible on pub.dev before the packages that
   depend on it are uploaded.
6. Tag the commit `vX.Y.Z` and create a GitHub release from the changelog.
