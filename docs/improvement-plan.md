# Improvement plan: 0.2.3 to 0.6

What can improve over version 0.2.3, in five phases. Each phase is one branch
and one pull request with its own version, changelog, README and example
changes, merged only when every CI job is green. Results are added to the last
section as each phase lands.

## Where 0.2.3 stands

Measured on an Apple M3 Max with `bench_mockingbird 20`, three runs.

| Area | 0.2.3 | Why it matters |
|---|---|---|
| Everything on, with Opus | 4.6 to 4.7% of a core | already lean; RNNoise is half of it |
| RNNoise | 2.3% of a core, 79% of that inside its network | the resamplers around it take 4% |
| YAMNet | 1.7% of a core, in one burst of about 17 ms a second | it runs on the worker, so packets and events wait behind it |
| Speaker verification | one burst per utterance, on the worker | the same stall, longer |
| Worker thread | default priority, woken for every capture callback | late wakes under load, and wakes with less than a frame to process |
| iOS capture | never asks for an I/O buffer size | `capture` has no effect on Apple platforms |
| Web events | drained by a 50 ms timer | up to 50 ms added to every event |
| Web playback | a fixed 120 ms ahead | 120 ms added to every packet |
| CI | no Android build, no iOS build, no web tests | a break there is found by hand |
| Source lists | one in the root, a second by hand for Android | a missed file breaks only the APK |
| Version bump | about 25 files by hand | easy to miss one |
| README | 1009 lines | hard to find anything |

## Phase 1: foundation and maintainability (0.3.0)

- One source list, `cmake/mockingbird_sources.cmake`, for every CMake build.
- `scripts/set_version.py` writes the version everywhere; CI checks it.
- The engine's 50 loose fields grouped by who owns them.
- One exception guard for the C ABI in place of a try block per function.
- The README becomes a short entry point; the detail moves to `docs/`.
- CI builds the Android APK, builds and tests on an iOS simulator, and runs
  the web package in Chrome.
- `bench_latency`, which later phases are measured with.

## Phase 2: dependencies (0.4.0)

| Dependency | 0.2.3 | Target |
|---|---|---|
| ONNX Runtime, our reduced build | 1.30.0 | 1.32.0, with CocoaPods too |
| Oboe | 1.11.0 | 1.11.2 |
| miniaudio | 0.11.25 | 0.11.26 |
| PFFFT | Pommier's original | the maintained fork, 1.3.2 |
| Silero VAD | 6.2 | 6.3 |
| libopus, RNNoise, libfvad, doctest | 1.6.1, 0.2, 1.0, 2.5.3 | already the newest releases |
| Android Gradle Plugin, Gradle | 9.3.1, 9.8.0 | 9.4.1, the newest Flutter knows, and 9.9.4 |
| Android NDK | 30.0.14904198, which is r30 beta 1 | 30.0.16248370, the stable r30; done in phase 1 |
| Emscripten | 6.0.13 | 7.0.5 |
| Dart packages | ffigen 22, material_ui 1.11 and others | newest |

## Phase 3: latency (0.5.0)

- YAMNet and speaker verification move off the worker for live capture.
  Pushed PCM keeps them inline, so offline output stays deterministic.
- The worker gets an audio-class priority and wakes only for a whole frame.
- Capture modes set the I/O buffer on iOS and macOS.
- The web drains right after each chunk and sizes its playback lead to the
  page instead of always using 120 ms.
- A faster speech onset, kept only if accuracy holds.

## Phase 4: performance (0.6.0)

- RNNoise's AVX2 kernels on x86 desktops, chosen at run time.
- Resamplers without a modulo per tap.
- ONNX Runtime tensors bound once, not rebuilt for every inference.
- Leaf FFI calls and no temporary native buffer per push in Dart; no
  allocation per audio quantum in the web worklet.

## Phase 5: benchmarks (0.6.1)

- CPU, latency, memory and size against vad, vad_plus, sherpa_onnx and
  flutter_nnnoiseless at their newest versions.
- The same against the engine's own past: the last commit under its former
  name, Auris (1b977d4), and 0.2.3.

## Rules for every phase

- A change that claims to be faster is measured before and after, and dropped
  if the gain is within noise.
- The conformance digest stays `0x88587912845f408a` unless a phase says why.
- Nothing is published to pub.dev.

## Results

### Phase 1: 0.3.0

| | 0.2.3 | 0.3.0 |
|---|---|---|
| Root `CMakeLists.txt` | 670 lines | 103, plus modules every build shares |
| Files listing the C++ sources | 2 | 1, a glob |
| try blocks in `src/api` | 25 | 2 |
| Files edited by hand for a version | about 25 | 0 |
| README | 1009 lines | 210, with six pages under `docs/` |
| Platforms whose Flutter tests run in CI | Linux, Windows | those, Android, iOS and the web |

Latency as 0.2.3 leaves it, the number phase 3 starts from, from
`bench_latency 20` on an Apple M3 Max:

| | p50 | p99 | Speech reported after |
|---|---|---|---|
| fast VAD | 0.2 ms | 3.3 ms | 74 ms |
| neural VAD | 0.3 ms | 3.5 ms | 134 ms |
| neural VAD and YAMNet | 0.3 to 0.4 ms | 18 to 22 ms | 132 to 144 ms |
| everything | 0.8 ms | 19 ms | 152 ms |

The conformance digest did not change.

### Phase 2: 0.4.0

Everything in the phase's table moved to its target. What changed beyond the
version numbers:

| | Before | After |
|---|---|---|
| Neural VAD, false alarms at 0 dB | 33.7% | 28.6% |
| Neural VAD, F1 clean, 10 dB, 0 dB | 0.876, 0.867, 0.842 | 0.877, 0.868, 0.847 |
| Neural VAD, share of an M3 Max core | 0.44% | 0.35% |
| Bundled Silero model | 3.4 MB | 2.2 MB |

- The new FFT gives the same bits on x86. On arm64 it uses fused multiply-add,
  so raw spectra differ in the last bits; the conformance digest is unchanged.
- The web modules run at the same speed as before, within noise, and are 1.4%
  larger.
- NDK r31 is a beta, so r30 stays. AGP 9.5 is newer than the Flutter tooling
  knows, so 9.4.1 is used.

### Phase 3: 0.5.0

| | Before | After |
|---|---|---|
| Packet delay with YAMNet on, p99 | 18.4 ms | 0.6 ms |
| Packet delay with everything on, p99 | 18.9 ms | 1.1 ms |
| Web events and packets | up to 50 ms late | right after each chunk |
| Web playback lead | 120 ms | 40 to 250 ms, 60 ms at first |
| Neural speech onset | | 13 ms sooner on average |

- Opening speech on any single window looked free on the published benchmark.
  Over all of ESC-50 it added 74% false starts, so the engine does that only
  when the model is at least 90% sure, which adds 0.4%.
- Pushed audio keeps the slow models inline, and the conformance digest is
  unchanged.
- The latency of the Core Audio and Oboe buffers depends on the device and is
  not measured here.

### Phase 4: 0.6.0

| | Before | After |
|---|---|---|
| RNNoise, with its resamplers | 2.25% of an M3 Max core | 0.64% |
| Everything on, with Opus | 4.5% | 2.9% |
| Resamplers, 16 to 48 kHz and back, per 20 ms | 19.8 us | 5.8 us |
| Engine library, macOS arm64 | 6.6 MB | 2.5 MB |
| Each web module | 9.2 MB | 5.1 MB |
| `pushPcm`, `readPcm` in Dart | 0.12 us, 0.32 us | 0.04 us, 0.04 us |

- Most of the gain was not in the plan. The engine shipped RNNoise's weights
  twice, as float and as int8, and ran the float ones everywhere but on iOS and
  macOS, where nothing changes. On LibriSpeech in ESC-50 noise both give the same
  SI-SDR to 0.01 dB, so only the int8 weights remain.
- The x86 kernels cut the cost of RNNoise alone by about 40% under Rosetta.
  On CI's x86 machines RNNoise went from 4.84% to 1.23% of a core on Windows and
  from 1.37% to 0.66% on Linux, one run each.
- The resamplers now sum in float, in four lanes, so their output is not
  bit-identical: 0.08% of samples round to the next int16 value. The conformance
  digest is unchanged.
- The web capture worklet lost its place between blocks when it had to resample,
  which made audio captured at 48 kHz 0.8% too long. A test against a direct
  resampling of the whole signal now runs in CI.
- Dropped after measuring: binding ONNX Runtime tensors once, flushing
  denormals, and `-O3` for Apple builds. The figures are in
  [performance.md](performance.md#measured-and-not-adopted).

### Phase 5: 0.6.1

Auris to 0.6.1, on an M3 Max:

| | Auris | 0.2.3 | 0.6.1 |
|---|---|---|---|
| Everything on, CMake build | 4.64% | 4.68% | 2.93% |
| Everything on, Flutter macOS app | 3.02% | 3.18% | 3.13% |
| Packet delay with YAMNet on, p99 | 17.9 ms | 18.5 ms | 0.5 ms |
| Flutter macOS app, over an empty one | 59.1 MB | 22.0 MB | 22.1 MB |

- In the Flutter app mockingbird uses less CPU for neural voice detection than
  vad and vad_plus, and more than sherpa_onnx's bare detector. It classifies
  sounds at a higher CPU cost than sherpa_onnx's CED tiny. The tables are in
  [the package README](../packages/mockingbird/README.md#how-it-compares).
- CPU cost on iOS and macOS did not improve over these phases.
- The old Auris app hung once, its worker asleep with audio queued.
  `std::atomic::wait` can lose a wakeup in libc++, and the engine still parked on
  it, so 0.6.1 parks on the platform's semaphore. 79 million attempts did not
  reproduce the hang, so this is the likely cause, not a proven one.
- The first version of the comparison timed 0.2.3 without its models.
  `summary.py` now rejects a run that detects nothing.
