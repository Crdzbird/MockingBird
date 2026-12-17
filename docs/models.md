# Models

Back to the [README](../README.md).

- [The models](#the-models)
- [How a model is found](#how-a-model-is-found)
- [Keyword spotting](#keyword-spotting)
- [The reduced ONNX Runtime](#the-reduced-onnx-runtime)
- [Speaker verification](#speaker-verification)
- [ONNX Runtime telemetry](#onnx-runtime-telemetry)

## The models

| Model | File | Size |
|---|---|---|
| Silero VAD v6.2 (from the v6.2.3 release) | `silero_vad.onnx` | about 2 MB |
| YAMNet, 3 s window, int8 weights | `yamnet_3s.onnx` | about 5 MB |
| Keyword front end: mel spectrogram, int8 weights | `melspectrogram.onnx` | about 0.3 MB |
| Keyword front end: Google speech embedding | `embedding_model.onnx` | about 1.3 MB |
| Speaker embedding: CAM++ from 3D-Speaker, int8 weights | `models/speaker_campplus.onnx` | about 8.4 MB, downloaded on first use |
| RNNoise | compiled into the library | |

YAMNet's convolution and dense weights are stored as int8 with one scale per
output channel; `scripts/quantize_yamnet.py` turns the float export into the
shipped file. Inference still runs in float. On the bundled audio fixtures and
synthesized speech, its top-1 class matches the float model on 98% of frames
scored 0.2 or higher, and every mismatch was a near tie between related
classes such as Cat and Animal. The file shrank from 16.1 MB to 5.0 MB for
about 0.1 percentage points more CPU, 2.44% of an M3 Max core instead of 2.32%
at the 1 s cadence.

Silero VAD and YAMNet are in `tests/fixtures/` for the core tests and the Go and
Python examples. The Flutter package bundles Silero VAD and the keyword front end
in `packages/mockingbird/assets/`. YAMNet and the speaker model live in `models/`
and the package downloads them on first use, pinned to one commit and checked
against their SHA-256; see [models/README.md](../models/README.md), which also
covers the `.onnx` sources of the bundled models.

The YAMNet class names are in `tests/fixtures/yamnet_class_map.txt` and, for
Flutter, through `MockingbirdModels.yamnetLabels()`.

## How a model is found

The engine resolves a model path in this order:

1. The path the host gives: a config field, or the call that names the model.
2. An environment variable.
3. A file with the default name in the working directory.

| Model | Set with | Environment variable | Default name |
|---|---|---|---|
| Silero VAD | `neural_vad_model_path` | `MOCKINGBIRD_NEURAL_VAD_MODEL` | `silero_vad.onnx` |
| YAMNet | `sound_class_model_path` | `MOCKINGBIRD_SOUND_CLASS_MODEL` | `yamnet_3s.onnx` |
| Keyword mel spectrogram | `mockingbird_set_keyword_frontend` | `MOCKINGBIRD_KEYWORD_MELSPECTROGRAM_MODEL` | `melspectrogram.onnx` |
| Keyword embedding | `mockingbird_set_keyword_frontend` | `MOCKINGBIRD_KEYWORD_EMBEDDING_MODEL` | `embedding_model.onnx` |
| Speaker embedding | `mockingbird_set_speaker_model` | `MOCKINGBIRD_SPEAKER_MODEL` | `speaker_campplus.onnx` |

## Keyword spotting

`mockingbird_add_keyword` listens for a wake word or short command. The
engine runs openWakeWord's pipeline: every 80 ms a mel spectrogram model turns
the newest audio into eight frames, Google's speech embedding model turns the
last 76 frames into one embedding, and each keyword's small classifier scores
the last 16 embeddings. The two front-end models come from openWakeWord's
v0.5.1 release; the mel model's convolution weights are stored as int8 with
`scripts/quantize_yamnet.py`, which changed no detection in the check below,
while the same treatment of the embedding model lost three of 105 phrases, so
it stays float.

The keyword classifiers are yours to supply. openWakeWord's pretrained ones
("hey jarvis", "alexa" and others) carry a non-commercial licence (CC BY-NC-SA
4.0), so none ship with Mockingbird; openWakeWord's training notebook makes a
new one from synthetic speech, and any model with its layout (16 embeddings of
96 values in, one score out) works. The Flutter packages need it
[converted to `.ort`](#the-reduced-onnx-runtime).

Checked with `hey_jarvis_v0.1.onnx` on 105 phrases spoken by the 35 English
macOS voices over light noise, and on the 10.1 minutes of LibriSpeech speech
from `bench/accuracy`: the engine fired on 81 of the phrases and never on the
LibriSpeech speech, the same detections, step for step, as openWakeWord's own
Python package.

The embedding model is most of the cost, so it runs only while the input is
above the silence gate and, when voice detection is on, for 1.5 s after the
last voiced frame. The mel model keeps running, and when listening resumes
the engine computes the embeddings the classifiers need from the kept mel
frames, so the scores are the same as if it had run throughout.

## The reduced ONNX Runtime

The Flutter packages link ONNX Runtime 1.30.0 built from source with only the
operators and types the models need (`scripts/ort_ops.config`, written by
`scripts/convert_models_ort.sh`), the `--minimal_build extended` option and no
telemetry client. It reads ONNX Runtime's `.ort` format only, so every model
the package bundles or downloads is a `.ort` file, and a keyword model must be
converted with `python3 -m onnxruntime.tools.convert_onnx_models_to_ort` and
use the operators an openWakeWord classifier uses.

| Platform | How it arrives |
|---|---|
| Android, Linux, Windows | one static library per ABI or architecture, downloaded at build time by `cmake/mockingbird_onnxruntime.cmake` and checked against its SHA-256 |
| iOS and macOS with Swift Package Manager | a static xcframework, a binary target pinned by checksum |
| iOS and macOS with CocoaPods | Microsoft's `onnxruntime-c` pod |
| Web | linked into the WebAssembly module (see [building.md](building.md#building-for-the-web)) |

The ONNX Runtime builds workflow (`.github/workflows/onnxruntime.yml`) makes
every archive with `scripts/build_ort_static.sh` and `scripts/build_ort_apple.sh`
and publishes them as assets of the `onnxruntime-1.30.0-mockingbird.1` release.
On a Pixel 7 Pro the example's release APK for arm64 went from 63.2 MB with
Microsoft's AAR to 33.5 MB. In the same benchmark run Silero VAD cost 0.54 to
0.63% of a core instead of 0.94 to 1.07%, because the `.ort` model comes
optimised, YAMNet 2.50% instead of 2.36%, and keyword spotting 3.0% either
way.

## Speaker verification

`mockingbird_speaker_embedding` turns a few seconds of someone talking into
a 192-value voice print, and `mockingbird_set_target_speaker` makes the
engine compare every utterance voice detection finds with it, reporting
`MOCKINGBIRD_EVT_SPEAKER` with the similarity and whether it reached the
threshold. Apps keep the print to enroll the same person again without
recording. It recognises a voice; it does not pull one voice out of several
talking at once.

The model is CAM++ from Alibaba's 3D-Speaker, trained on about 200,000
Chinese and English speakers (Apache-2.0), with its convolution weights stored
as int8. Its input is the Kaldi filterbank sherpa-onnx feeds it, which
`src/detect/kaldi_fbank.cpp` reproduces: on the same audio the engine's voice
prints match a reference built on kaldi-native-fbank to a cosine similarity of
1.000000. On the 40 LibriSpeech test-clean speakers (`bench/accuracy`), with
the default threshold of 0.5, it accepted at most one impostor in 7,800
trials at any length or noise level tested, and turned away its own speaker
0% of the time on 4 s of clean speech, 6.5% on 2 s at 10 dB SNR and 50% on
1 s at 0 dB; a threshold of 0.4 halves those rejections or better, for at most
0.7% false accepts.

## ONNX Runtime telemetry

The official ONNX Runtime 1.30 builds for Android, iOS, macOS and Linux include
Microsoft's 1DS telemetry client. Unless a process opts out before its first
ONNX Runtime environment exists, it keeps a persistent device id and uploads
usage events to `mobile.events.data.microsoft.com`. Mockingbird opts out: before
it creates its environment it sets `ORT_DISABLE_TELEMETRY=1`, unless the host
already set the variable, and it disables telemetry events on the environment,
which also covers the Windows ETW provider. An app that wants ONNX Runtime's
telemetry sets `ORT_DISABLE_TELEMETRY=0` before the first engine starts. An app
that uses ONNX Runtime itself and creates its own environment first decides for
the whole process.
