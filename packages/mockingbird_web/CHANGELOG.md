## 1.0.1

- Version bump to match the other packages; nothing changes here.

## 1.0.0

- The first stable version. The WebAssembly modules are rebuilt and behave as in 0.6.1.

## 0.6.1

- The WebAssembly modules are rebuilt from the 0.6.1 engine. They behave as in 0.6.0.

## 0.6.0

- Capture keeps its place between blocks when the browser opens the microphone at a rate other than 16 kHz. Audio captured at 44.1, 48 or 96 kHz used to run up to 3% long, with small jumps between blocks.
- The capture worklet copies nothing between blocks.
- Each module is 5.1 MB instead of 9.2 MB, and noise suppression costs about a fifth less with SIMD.

## 0.5.0

- Events and packets are delivered right after each chunk of audio instead of on a 50 ms timer.
- Playback is scheduled 60 ms ahead of the audio clock at first, up to 250 ms while the page's timers run late and down to 40 ms while they keep up. It was always 120 ms.
- The neural voice detector opens speech on one window when the model is at least 90% sure.

## 0.4.0

- The modules are built with Emscripten 7.0.5 and ONNX Runtime 1.32.0. Their speed is unchanged.
- The FFT behind the anomaly gate uses WebAssembly SIMD in the SIMD module.

## 0.3.0

- Version 0.3.0. The modules are rebuilt from the reorganised engine; behaviour is unchanged.

## 0.2.3

- Version 0.2.3. The browser chooses its own capture path, so `MockingbirdPerformanceConfig.capture` has no effect here and the capture gap counters stay 0. The modules are rebuilt so they report 0.2.3.

## 0.2.2

- Version 0.2.2. The web already opens its output asynchronously through Web Audio; `startAsync` and `stopAsync` on the engine run the same calls as `start` and `stop`. The modules are rebuilt so they report 0.2.2.

## 0.2.1

- The engine refuses Opus and Ogg Opus with 30 ms frames when it is created, with `MOCKINGBIRD_ERR_UNSUPPORTED`. Opus has no 30 ms frame, so such an engine used to run and emit no packets.
- The modules are rebuilt with it.

## 0.2.0

- Playback and Opus decoding in the browser: the player renders in the module and Web Audio plays it, scheduled 120 ms ahead; start it from a user gesture.
- Speaker verification in the browser.
- `downloadModel` fetches models with retries and a SHA-256 check and keeps them in Cache Storage for later visits.
- Keyword spotting in the browser: the reduced ONNX Runtime now carries the operators of the keyword front end and of openWakeWord keyword models, which load as `.ort` files.
- Silero VAD and YAMNet run in the browser: both builds link a minimal ONNX Runtime, and `storeModel` puts the `.ort` models in the module's memory. Each build now has its own glue file.
- Voice processing becomes `getUserMedia` constraints, and the applied settings are read back into the stats. `listInputDevices` uses `enumerateDevices`, and a selected device is opened exactly.
- A second build of the engine with WebAssembly SIMD, picked automatically where the browser supports it: noise suppression costs 1.89% of a core instead of 3.59%, and the whole web pipeline 2.24% instead of 3.90%.
- The module factory now receives its options as an argument. Before, `locateFile` was silently ignored and the engine only loaded because it sat next to the script.
- WebAssembly engine with the Ogg Opus encoder and segment-end fixes.

## 0.1.0

First release.
