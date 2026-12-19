# Package comparison benchmark

Measures Mockingbird against the pub.dev packages that cover parts of the same
job, each in its own Flutter macOS app so no two packages share a process or an
ONNX Runtime build.

| App | Package | Scenarios |
|---|---|---|
| `mockingbird_bench` | `mockingbird` (path dependency on this repository) | fast VAD, neural VAD, anomaly gate, RNNoise, YAMNet, everything on |
| `vad_plus_bench` | `vad_plus` | Silero VAD |
| `vad_bench` | `vad` | Silero VAD |
| `sherpa_bench` | `sherpa_onnx` | Silero VAD, gtcrn denoiser, CED tiny audio tagging |
| `nnnoiseless_bench` | `flutter_nnnoiseless` | RNNoise denoise |
| `web_bench.mjs` | `mockingbird_web` (the WebAssembly build, under Node's V8) | fast VAD, anomaly gate, RNNoise, everything the web build has |

## Method

- Input: the three fixtures in `tests/fixtures` (speech, music, a cat) joined
  with one second of silence after each and repeated four times, about 80 s of
  16 kHz mono audio. Every app builds the same buffer from the same files.
- Each scenario pushes that buffer through the package as a host would, in the
  chunk size the package expects, yielding to the event loop so callbacks and
  pollers run.
- Measured per scenario: process CPU time from `clock_gettime` with
  `CLOCK_PROCESS_CPUTIME_ID` (every thread the package uses), wall time,
  resident memory before and at peak, and the package's own counters (frames
  processed, segments, events) so the run can be checked for drops.
- `cpu_share` is CPU seconds divided by audio seconds: the fraction of one core
  the package needs to keep up with real time.
- Apps are built in release mode for arm64 only, so Dart code runs ahead-of-time
  compiled and every bundle is weighed the same way. The footprint of a package
  is its `.app` minus the empty app's.
- The apps take turns, several rounds each, so a busy moment on the machine
  lands on every package. `summary.py` prints the median and the range, and
  stops if a run detected nothing, which means its model did not load.

## Running

The sherpa-onnx models are not committed. Fetch them once:

```bash
cd bench/flutter_compare/models
curl -sL -o ced.tar.bz2 https://github.com/k2-fsa/sherpa-onnx/releases/download/audio-tagging-models/sherpa-onnx-ced-tiny-audio-tagging-2024-04-19.tar.bz2
tar xjf ced.tar.bz2 && rm ced.tar.bz2
curl -sL -o gtcrn_simple.onnx https://github.com/k2-fsa/sherpa-onnx/releases/download/speech-enhancement-models/gtcrn_simple.onnx
cp ../../../tests/fixtures/silero_vad.onnx .
```

Then run every app, or some, or this engine's past next to them:

```bash
./run.sh
./run.sh sherpa_bench vad_bench
REFS="8456757 1b977d4" ROUNDS=5 ./run.sh
```

8456757 is 0.2.3 and 1b977d4 the last commit under the engine's former name,
Auris. Results land in `results/<label>.jsonl`, one JSON line per scenario and
round, and the bundle sizes in `results/sizes.json`. The `vad` package downloads
its model from a CDN at runtime, so that app needs network access.

`runtime/` holds stand-ins for two sources of ONNX Runtime that stopped working:
Microsoft's CocoaPods host, whose certificate names another host, and its Swift
package repository, which is gone. vad, vad_plus and Auris need them. Each gets
the version it asks for, from Microsoft's GitHub releases.

[`bench/history.sh`](../history.sh) compares the engine with its past without
Flutter around it: CPU cost and packet latency through the C ABI.

The web build is measured separately, because it has no Flutter app around it
and processes each chunk inline on the caller's thread:

```bash
node bench/flutter_compare/web_bench.mjs
```

It loads `packages/mockingbird_web/assets/mockingbird.js`, builds the same
fixture, and records the push loop's wall time as the CPU time, into
`results/mockingbird_web.jsonl`.
