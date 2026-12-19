# Performance

Back to the [README](../README.md).

- [CPU cost](#cpu-cost)
- [Latency](#latency)
- [Settings that matter](#settings-that-matter)
- [The web build](#the-web-build)
- [Against its own past](#against-its-own-past)
- [Against other packages](#against-other-packages)
- [Accuracy](#accuracy)
- [Measured and not adopted](#measured-and-not-adopted)

[building.md](building.md#benchmarks) says how to build and run the benchmarks.

## CPU cost

`bench_mockingbird` on a Release build, Apple M3 Max, one core, 16 kHz input:

| Configuration | Share of one core |
|---|---|
| passthrough, fast VAD, anomaly gate | 0.01% |
| Opus encode, complexity 5 | 0.35% |
| neural VAD (Silero v6.3) | 0.33% |
| RNNoise 0.2, full model, including the 16 to 48 kHz bridge | 0.64% |
| YAMNet, 1000 ms cadence (default) | 1.69% |
| one keyword | 1.84% |
| four keywords | 1.90% |
| everything on, with Opus, without keywords | 2.91% |
| everything on, quiet room at -75 dBFS | 0.32% |

Each row is the median of three runs of 0.6.0, and 0.6.1 costs the same. The shared embedding model is
nearly all of a keyword's cost, so more keywords add little. In a quiet room only
its mel model runs, at 0.24%. On a Pixel 7 Pro one keyword costs 2.7% of a core.

Expect roughly three times these figures on a recent iPhone and five to eight
times on a mid-range Android phone.

On the x86 machines GitHub runs our CI on, one run each:

| | Linux, 0.5.0 | Linux, 0.6.0 | Windows, 0.5.0 | Windows, 0.6.0 |
|---|---|---|---|---|
| RNNoise | 1.37% | 0.66% | 4.84% | 1.23% |
| neural VAD | 0.40% | 0.44% | 1.22% | 1.09% |
| YAMNet, 1000 ms cadence | 1.15% | 1.46% | 2.36% | 2.45% |
| everything on, with Opus | 3.13% | 2.98% | 8.03% | 4.81% |

Those machines are shared and differ from run to run, so small differences mean
nothing: only RNNoise changed between these versions.

The cost of the reduced ONNX Runtime against Microsoft's build is in
[models.md](models.md#the-reduced-onnx-runtime).

## Latency

`bench_latency` pushes speech at microphone pace. A packet's latency is the time
from the push that completed its 20 ms frame to its arrival at the host, so 0
means the engine added nothing. On an Apple M3 Max, in milliseconds:

| Configuration | p50 | p99 | p99 before 0.5.0 |
|---|---|---|---|
| fast VAD | 0.2 | 0.3 | 0.3 |
| neural VAD | 0.3 | 0.4 | 0.6 |
| neural VAD and YAMNet | 0.3 | 0.6 | 18.4 |
| everything on | 0.7 | 1.1 | 18.9 |

Both p99 columns come from the same quiet stretch of the same machine; on a busy
one every row gains a few milliseconds. Before 0.5.0 packets waited behind
YAMNet. Live capture now runs it, and speaker verification, on a thread of their
own. Audio pushed with `mockingbird_push_pcm` still runs them inline, so its
output depends on nothing but its input; `bench_latency 20 pushed` measures that.

The time from the first sample of speech to `SPEECH_BEGIN` is the detector's
decision, not a queue: about 70 ms for the fast tier and 130 ms for the neural
tier on the benchmark's clip. The neural tier opens on two 32 ms windows of
speech, or on the first one when the model is at least 90% sure. That saves 13 ms
on average over 60 LibriSpeech utterances and adds 0.4% to the false starts in
2.4 hours of ESC-50 noise. Opening on any single window would save 35 ms and add
74%.

## Settings that matter

The two that matter most are YAMNet's cadence (`sound_class_interval_ms`) and the
silence gate (`silence_gate_dbfs`, default -60; about -50 also sheds quiet room
tone). Input below the gate skips RNNoise and YAMNet while voice detection and
the anomaly gate stay live, which is why a quiet room costs so little in the
table above.

`enable_adaptive_degradation` lets the engine step YAMNet's cadence down by two,
then four, then suspend it whenever the busier of the two threads exceeds
`degrade_busy_ppm` or the capture ring drops frames, and step it back after
about three calm seconds. It is off by default because it reacts to wall-clock
timing, which would make faster-than-real-time offline runs non-deterministic.

`worker_batch_frames` wakes the worker only once that many frames are queued.
The CPU work is the same, in fewer thread wakeups, at the cost of up to N-1
frames of added latency. `worker_wakeups` in the stats shows the effect.

## The web build

Under V8 on an M3 Max, as a share of one core:

| Configuration | SIMD | Without SIMD |
|---|---|---|
| Silero VAD and YAMNet together | 6.6% | 12.2% |
| fast VAD, anomaly gate, RNNoise and Opus | 1.25% | 2.73% |

Fast voice detection and the anomaly gate cost about the same as native. SIMD
halves the cost of noise suppression and of the networks.

## Against its own past

`bench/history.sh` builds older commits next to the working tree and runs both
benchmarks on each in turn. Every build links the same ONNX Runtime, and each
engine uses its own models. Medians of three rounds on an M3 Max, where Auris is
the engine's former name, at commit 1b977d4:

| | Auris | 0.2.3 | 0.6.1 |
|---|---|---|---|
| RNNoise | 2.39% | 2.46% | 0.68% |
| neural VAD | 0.52% | 0.52% | 0.41% |
| YAMNet, 1000 ms cadence | 1.50% | 1.63% | 1.64% |
| everything on, with Opus | 4.64% | 4.68% | 2.93% |
| everything on, quiet room | 0.47% | 0.48% | 0.36% |
| packet delay, neural VAD and YAMNet, p99 | 17.9 ms | 18.5 ms | 0.5 ms |
| packet delay, everything on, p99 | 17.9 ms | 18.6 ms | 0.7 ms |

This is the CMake build, as on Linux, Windows and Android. Apple packages ran
RNNoise's cheaper weights all along, so there only the packet delay improved.

A thread on an efficiency core needs about twice the CPU time of the tables here.

## Against other packages

`bench/flutter_compare` measures the Flutter package against the pub.dev
packages that cover parts of the same job (vad_plus, vad, sherpa_onnx,
flutter_nnnoiseless), each in its own release-mode app on the same input, and
the WebAssembly build under V8 on the same input. The results and how to read
them are in [comparison.md](comparison.md).

## Accuracy

`bench/accuracy` measures whether the detectors are right, on LibriSpeech and
ESC-50. In noise at 0 dB SNR the neural tier keeps false alarms at a third of
non-speech frames where the fast tier calls three quarters of it speech; with
the hangover matched it is within one F1 point of vad_plus on the same Silero
model. YAMNet with int8 weights classifies ESC-50 as well as the float model,
69.5% top-1 across 47 categories. The full tables and method are in
[bench/accuracy/README.md](../bench/accuracy/README.md). The checks for keywords
and speaker verification are in [models.md](models.md).

## Measured and not adopted

With the same harness, so the numbers can be rechecked:

- The CoreML execution provider for the ONNX detectors. YAMNet went from 1.5% to
  26% of wall time from per-inference dispatch overhead, and Silero from 0.6% to
  2.4% with unsupported-dimension errors. `MOCKINGBIRD_ORT_EP=coreml`
  re-measures with a newer ONNX Runtime; the CPU provider stays the default.
- XNNPACK and NNAPI on a Pixel 7 Pro, with ONNX Runtime 1.30's Android
  package and `bench_mockingbird` built for arm64. Against the CPU provider
  (Silero 0.87%, YAMNet 2.4 to 2.6%, one keyword 2.7% of a core), XNNPACK was
  within run-to-run noise for Silero and YAMNet and slower for keywords at
  3.4%; NNAPI was slower for all three, YAMNet worst at 17%.
  `MOCKINGBIRD_ORT_EP=xnnpack` or `nnapi` re-measures; set
  `MOCKINGBIRD_BENCH_FIXTURES` to the fixtures copied to the device.
- Opus NEON intrinsics against the portable path: 0.37% to 0.40% either way,
  within run-to-run noise, so the Apple builds keep `OPUS_DISABLE_INTRINSICS`.
- The arm64 dot-product extension for RNNoise: on its own, the int8 network
  costs about 0.1% of a core less with it. Builds for baseline arm64 emulate the
  instruction and there is no run-time dispatch.
- Building the Apple packages with `-O3` instead of Xcode's `-Os`: about 0.1% of
  a core with RNNoise on and nothing without it.
- Reusing ONNX Runtime's input tensors between inferences: creating them takes
  0.27 of the 82 microseconds a Silero window takes.
- Flushing denormals to zero in Silero: the same time on noise, dither and
  digital silence.
