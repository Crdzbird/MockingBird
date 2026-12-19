# Comparison with other packages

Which pub.dev package does what, what each costs, and how accurate it is.
Measured in December 2026.

The pub.dev packages below each cover part of the same job. The first table is
about scope; the second is measured.

| | mockingbird | vad_plus 0.4.0 | vad 0.0.8 | sherpa_onnx 2.0.4 | flutter_nnnoiseless 1.4.2 | record 7.2.0 |
|---|---|---|---|---|---|---|
| Microphone capture | yes | yes | yes, through `record` | no | no | yes |
| Push your own PCM | yes | yes | yes | yes | yes | no |
| Voice detection | libfvad or Silero v6 | Silero v6 | Silero v4 or v5, model fetched from a CDN at runtime | Silero or TEN | RNNoise probability | no |
| Noise suppression | RNNoise | no | platform flags via the recorder | gtcrn, dpdfnet | RNNoise | platform flags |
| Sound classification | YAMNet, 521 classes | no | no | CED and zipformer audio tagging | no | no |
| Keyword spotting | openWakeWord models | no | no | open-vocabulary zipformer | no | no |
| Speaker verification | CAM++, per utterance | no | no | yes, with speaker identification | no | no |
| Non-speech event gate | yes | no | no | no | no | no |
| Encoded output | Opus, Ogg Opus or PCM with a WAV helper, per segment with pre-roll | PCM speech segments | PCM speech segments | PCM speech segments | PCM | AAC, Opus, WAV, FLAC, PCM |
| Retune while running | yes | no | no | no | no | no |
| Silence gate and adaptive load shedding | yes | no | no | no | no | no |
| Native path | `dart:ffi` | `dart:ffi` | `dart:ffi`, JS on web | `dart:ffi` | Rust bridge | platform channels |
| Platforms | Android, iOS, macOS, Windows, Linux, web | Android, iOS, macOS | Android, iOS, macOS, Windows, Linux, web | Android, iOS, macOS, Windows, Linux, web | Android, iOS, macOS, Windows, Linux, web | Android, iOS, macOS, Windows, Linux, web |
| License | MIT | MIT | MIT | Apache-2.0 | LGPL-3.0 | BSD-3-Clause |

sherpa_onnx also ships speech recognition and synthesis, which Mockingbird
does not attempt. Its keyword spotter takes
keywords as text; Mockingbird's needs a trained model per keyword.

## Measured

Each package ran in its own release-mode Flutter macOS app on an Apple M3 Max,
processing the same 80 s of 16 kHz audio (speech, music, an animal, silence)
pushed in the chunk size the package expects. The figure is process CPU time
divided by audio time: the share of one core needed to keep up with real time.
Memory is the peak resident size during the run. Each figure is the median of
five rounds in which the apps took turns, on Flutter 3.50.2. The harness and
inputs are in
[`bench/flutter_compare`](../bench/flutter_compare).

| Task | Package and model | Share of one core | Peak RSS |
|---|---|---|---|
| Neural voice detection | mockingbird, Silero v6.3 | 0.74% | 118 MB |
| | sherpa_onnx, Silero v6.3 | 0.30% | 135 MB |
| | vad_plus, Silero v6 | 1.37% | 143 MB |
| | vad, Silero v5 | 1.97% | 162 MB |
| Noise suppression | mockingbird, RNNoise 0.2 full model | 1.16% | 118 MB |
| | flutter_nnnoiseless, RNNoise classic model | 0.60% | 109 MB |
| | sherpa_onnx, gtcrn | 3.96% | 147 MB |
| Sound classification, 1 s cadence | mockingbird, YAMNet int8 (521 classes) | 2.00% | 132 MB |
| | sherpa_onnx, CED tiny fp32 | 1.20% | 178 MB |
| | sherpa_onnx, CED tiny int8 | 1.04% | 175 MB |
| Fast voice detection | mockingbird, libfvad | 0.14% | 108 MB |
| Anomaly gate | mockingbird | 0.09% | 116 MB |
| Everything on, with Opus | mockingbird | 3.13% | 156 MB |

The same app built from this engine's past, in the same rounds. Auris is its
former name, at the last commit that used it:

| Task | Auris | 0.2.3 | 0.6.1 |
|---|---|---|---|
| Neural voice detection | 0.69% | 0.75% | 0.74% |
| Noise suppression | 1.10% | 1.27% | 1.16% |
| Sound classification | 1.86% | 2.00% | 2.00% |
| Everything on, with Opus | 3.02% | 3.18% | 3.13% |
| Peak RSS, everything on | 182 MB | 166 MB | 156 MB |
| Added to an empty app, arm64 | 59.1 MB | 22.0 MB | 22.1 MB |

On iOS and macOS the CPU cost has not improved: every row is within 0.2 points
of where it was. What did change there is the size, the memory and the delay
of live packets. With YAMNet on, the slowest 1% took 18 ms in both older
versions and take 0.5 ms now. On Android, Linux and Windows noise suppression
also costs a quarter to a half of what it did.
[Performance](performance.md#cpu-cost) has those figures.

The same engine as WebAssembly, run under V8 (the engine inside Chrome) on the
same input. The web build is single-threaded. It ships twice: with WebAssembly
SIMD, which Chrome 91, Firefox 89 and Safari 16.4 and later run and which the
package picks automatically, and without it for older browsers.

| Task | mockingbird_web (WebAssembly) | SIMD | Without SIMD |
|---|---|---|---|
| Fast voice detection | libfvad | 0.01% | 0.02% |
| Anomaly gate | | 0.01% | 0.02% |
| Noise suppression | RNNoise 0.2 full model | 0.97% | 2.56% |
| Fast VAD, anomaly gate, RNNoise and Opus | | 1.25% | 2.73% |

The neural tier's model has changed twice. On this fixture, which repeats one
utterance four times between music and an animal, the engine opens:

| Silero model | Speech segments | Packets sent |
|---|---|---|
| v5 | 27 | 1,731 |
| v6.2, in 0.2.3 | 12 | 1,124 |
| v6.3, since 0.4.0 | 16 | 1,257 |

The four segments v6.3 adds over v6.2 are false: it takes the music clip for
speech once each time it plays. Over the much larger set in
[`bench/accuracy`](../bench/accuracy)
it is the better model, calling 28.6% of loud noise speech where v6.2 called
33.7%, so it is the one that ships. If your app hears a lot of music, try both.

Notes on the numbers:

- mockingbird works on a thread of its own, which macOS seems to run on an
  efficiency core when the app is not capturing. The engine's benchmark takes
  about twice the CPU time when it is held to one. Otherwise neural voice detection costs
  0.33% there. sherpa_onnx ran on the app's main thread.
- The mockingbird rows include the whole pipeline around the detector:
  segmentation with pre-roll, packetisation, the event queue and the Dart poll
  loop. The sherpa_onnx VAD row is the bare detector with no capture or packet
  path.
- The noise suppression rows run different RNNoise builds. Mockingbird compiles
  the 0.2 full model and bridges 16 kHz to 48 kHz and back; flutter_nnnoiseless
  is a Rust port with the smaller classic model.
- CED tiny is a smaller network than YAMNet with its own label set. The rows
  compare the cost of classifying once a second; the accuracy section below
  compares the labels.
- The `vad` package runs its frame loop in Dart on the main isolate, which is
  where its extra cost comes from.
- The web rows measure the push loop alone, because the WebAssembly build
  processes each chunk inline; the Flutter rows also include the Dart poll loop
  and the FFI copies. The native fast VAD and anomaly rows are at the noise
  floor of the harness either way.

## Accuracy

On public datasets, with the method and full tables in
[`bench/accuracy`](../bench/accuracy):
11 minutes of LibriSpeech speech mixed with ESC-50 noise for voice detection,
scored frame by frame, and 1,880 ESC-50 clips in 47 categories for sound
classification, scored zero-shot through the AudioSet labels.

| Voice detection, F1 | Clean | 10 dB SNR | 0 dB SNR |
|---|---|---|---|
| mockingbird, fast tier (libfvad) | 0.903 | 0.862 | 0.855 |
| mockingbird, neural tier (Silero v6.3), 300 ms hangover | 0.877 | 0.868 | 0.847 |
| mockingbird, neural tier, 768 ms hangover | 0.900 | 0.892 | 0.873 |
| vad_plus (Silero v6.2), 768 ms redemption | 0.907 | 0.897 | 0.873 |
| vad (Silero v5) | 0.902 | 0.899 | 0.863 |
| sherpa_onnx (Silero v5) | 0.887 | 0.882 | 0.838 |

The fast tier calls 77% of the noise speech at 0 dB; the neural tier calls 29%.
The neural tier's default hangover ends speech 470 ms sooner than vad_plus's
default, at the cost of the pauses inside sentences; matched, it is within one
F1 point of vad_plus.

| Sound classification | Top-1 | Top-3 |
|---|---|---|
| mockingbird, YAMNet with int8 weights | 69.5% | 88.4% |
| YAMNet with float weights | 69.3% | 88.5% |
| sherpa_onnx, CED tiny | 82.9% | 95.9% |

## App size

Release bundle size on macOS for arm64, measured as the whole `.app` with the
package's default assets, against an empty Flutter app built the same way:

| Package | Added over the empty app |
|---|---|
| flutter_nnnoiseless | 7.3 MB |
| mockingbird | 22.1 MB |
| vad | 32.6 MB |
| vad_plus | 36.0 MB |
| sherpa_onnx | 61.0 MB |

sherpa_onnx loads its models from disk, so its model files (22 MB for CED tiny)
are not in that figure. `vad` downloads its model at first run, and mockingbird
its YAMNet model. vad and vad_plus were linked with the ONNX Runtime versions
they ask for, from Microsoft's GitHub releases, because the download hosts their
packages point at did not work in December 2026.
