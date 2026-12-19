# Architecture

Back to the [README](../README.md).

- [How it works](#how-it-works)
- [Threads](#threads)
- [Source layout](#source-layout)
- [Playback path](#playback-path)
- [The C ABI rules](#the-c-abi-rules)
- [Wake signals](#wake-signals)
- [Queued lifecycle calls](#queued-lifecycle-calls)
- [The port variants](#the-port-variants)
- [Capture mode](#capture-mode)

## Components

| Stage | Component | Notes |
|---|---|---|
| Capture | Oboe (Android), Core Audio (Apple), miniaudio (Linux, Windows) | int16 mono at 8, 16, 32 or 48 kHz |
| Preprocess (optional) | RNNoise 0.2, full model | recurrent noise suppression, bridged to its native 48 kHz |
| Voice detection | libfvad (fast) or Silero v6 through ONNX Runtime (neural) | language-agnostic |
| Anomaly gate | RMS, spectral flux and centroid z-scores (PFFFT) | adaptive rolling background |
| Sound classification | YAMNet through ONNX Runtime | all 521 AudioSet classes |
| Keyword spotting (optional) | openWakeWord's front end through ONNX Runtime | your own openWakeWord keyword models |
| Speaker verification (optional) | CAM++ speaker embeddings through ONNX Runtime | is each utterance the enrolled person |
| Encode | libopus, raw or in Ogg, or PCM | per segment |
| Decode (optional) | libopus decoder with packet loss concealment | any Opus packet, 8 to 48 kHz, mono or stereo |
| Play (optional) | jitter buffer on Core Audio, Oboe, miniaudio, or Web Audio | Opus or PCM packets ordered by timestamp |

## How it works

Three threads, a fourth for slow models, and two lock-free queues. Audio flows one way, and the two queues
are the only coupling between real-time work and the host.

```mermaid
flowchart TB
    MIC["Microphone<br/>miniaudio / Oboe / Core Audio"] --> RING
    HOST["Host PCM<br/>mockingbird_push_pcm"] --> RING
    RING(["SPSC PCM ring<br/>lock-free, drops newest when full"])

    subgraph WORKER["T2: worker thread"]
        direction TB
        RING --> LVL["Level meter and silence gate"]
        LVL --> RN["RNNoise (optional)"]
        RN --> VAD["Voice: libfvad or Silero"]
        RN --> ANO["Anomaly: RMS / flux / centroid z-scores"]
        RN --> KWS["Keywords (optional)"]
        VAD --> SEG["Segmenter<br/>pre-roll, hangover"]
        ANO --> SEG
        SEG --> ENC["Encoder: Opus, Ogg Opus or PCM"]
    end

    subgraph SLOW["T4: slow lane, live capture only"]
        YAM["YAMNet: 521 AudioSet classes"]
        SPK["Speaker verification (optional)"]
    end
    RN --> YAM
    SEG --> SPK

    ENC --> POOL(["Packet pool<br/>bounded, drops oldest and reports OVERRUN"])
    SEG --> EVQ(["Event queue"])
    YAM --> EVQ
    KWS --> EVQ
    SPK --> EVQ

    POOL --> DRAIN["mockingbird_drain"]
    EVQ --> POLL["mockingbird_poll_event"]

    subgraph HOSTAPP["T3: host (Go channels, Dart streams, Python iterators)"]
        DRAIN --> PKT["packets, zero-copy until release"]
        POLL --> EV["events"]
        STATS["mockingbird_get_stats"] --> ST["stats"]
    end
```

## Threads

- T1, the capture thread, is allocation-free and never blocks. It only pushes
  samples into the ring.
- T2, the worker, runs every frame through the same fixed order: retune, level
  meter, denoise, PCM tap, voice and anomaly detectors, sound classifier,
  keywords, segmenter, speaker verification, health accounting. Timestamps are
  computed from the frame index and the first capture time, so identical input
  gives identical output on every run. During live capture it asks the system
  for an audio thread's priority.
- T4, the slow lane, runs the models that would hold up a frame: YAMNet, and
  speaker verification with the loading of its model. T2 hands it a copy of the
  audio, takes the result back and raises the event itself, so events still come
  from one thread. An inference that is due while the last one runs is skipped
  and counted. Pushed PCM has no T4: the models run inline on T2, which keeps
  the output a function of the input alone.
- T3, the host, drains at its own pace. A slow host never applies backpressure
  to T1 or T2; the packet pool drops the oldest packet and raises
  `MOCKINGBIRD_EVT_OVERRUN`.

In the WebAssembly build there is no worker thread: the same worker code runs
inline on the caller's thread.

The engine and each player also have a lifecycle thread. It starts on the first
[queued lifecycle call](#queued-lifecycle-calls) and does nothing else.

## Source layout

```
src/
  api/                  one translation unit per C entry point group, and
                        guarded.hpp, the exception boundary
  state/                what the threads share: counters, capture clock, worker
                        wake, live tuning, event outbox, host wake
  worker/               the worker: drain loop, detector bank, tunables,
                        segmenter, packet emitter, speaker verifier, health window
  detect/               libfvad VAD, Silero VAD, anomaly gate, YAMNet, keywords,
                        speaker model
  capture/              backend factory, miniaudio, Core Audio, Oboe
  preprocess/           RNNoise and the integer-ratio resamplers
  encode/               Opus, Ogg Opus and PCM encoders
  decode/               the libopus decoder behind the C ABI's checks
  play/                 the player: slot queue, jitter buffer, renderer and the
                        Core Audio, Oboe and miniaudio outputs
  platform/             the iOS audio session shared by capture and playback
  web/                  the WebAssembly shim (Emscripten builds only)
  engine.hpp            the engine state behind the opaque handle
  config_validation.*   config checks and derived sizes
```

`engine.hpp` holds one struct or class from `state/` per concern. Each says in
its first lines which thread writes it and which read it.

## Playback path

A player takes packets back, from this engine or from a sender across a network.
It orders them in a jitter buffer, conceals a missing one with the Opus decoder,
drops late ones, keeps a steady delay, and plays them on the device's output
with volume, mute, pause and resume. It follows route changes and respects
interruptions; [platforms.md](platforms.md) has the rules for iOS audio sessions
and Android audio focus.

```c
mockingbird_player_config_t pc;
mockingbird_player_config_defaults(&pc);           /* 16 kHz mono, 60 ms target delay */
mockingbird_player_t* player = NULL;
mockingbird_player_create(&pc, &player);
mockingbird_player_start(player);
/* for each packet, in any order the network delivers them: */
mockingbird_player_push(player, MOCKINGBIRD_CODEC_OPUS, pkt.data, pkt.size,
                        pkt.capture_ts_us, pkt.flags);
mockingbird_player_destroy(player);
```

Playback runs the other way from capture and adds no thread. The host pushes
packets into fixed slots and hands their indices to the output's audio thread
through two lock-free rings. That thread orders them in the jitter buffer,
decodes or conceals one packet at a time, applies volume and mute, and fills the
device's buffer. It never allocates, locks or blocks. A flush or stop is a
generation number the audio thread applies before it next reads, and the
counters it keeps are atomics any thread may read.

With the HOST_PCM backend the same render step runs inside
`mockingbird_player_read` on the host's thread. The web plays this way: Web Audio
pulls 20 ms buffers and schedules them 40 to 250 ms ahead, depending on how
punctual the page's timers prove to be.

`mockingbird_decoder_create` and `mockingbird_decoder_decode` are the bare
decoder for a host that only wants PCM, with `mockingbird_decoder_conceal` for a
packet that never arrived.

## The C ABI rules

The header `include/mockingbird/mockingbird.h` is the contract: an opaque handle,
plain structs, status codes, and no C++ types across the boundary.

- One `mockingbird_destroy` per `mockingbird_create`.
- Packet data is borrowed until the matching `mockingbird_release`. A generation
  cookie in the packet guards against a stale or double release.
- No C++ exception crosses the boundary. `src/api/guarded.hpp` is the one place
  that turns a throw into a status: `MOCKINGBIRD_ERR_NO_MEMORY` for a failed
  allocation, `MOCKINGBIRD_ERR_INTERNAL` for anything else.
- Invalid input returns a status code and never crashes.

## Wake signals

Instead of draining on a timer, a host can register a wake callback with
`mockingbird_set_wake_callback`. It fires on an engine thread when an event or
packet is queued and stays quiet until the host calls `mockingbird_ack_wake`, so
the host acks, drains both queues, and waits for the next wake. The Flutter
package uses this to react within a frame without a timer.

Once `mockingbird_set_wake_callback(engine, NULL, NULL)` returns, the callback is
not running and never runs again, so its resources can be freed.

## Queued lifecycle calls

Opening or closing a microphone or an output can take a few hundred
milliseconds, and `mockingbird_start`, `mockingbird_player_start` and the other
lifecycle calls do it on the calling thread. A host that must not wait, a UI
thread for example, queues them instead:

- `mockingbird_submit` starts, stops and closes an engine.
- `mockingbird_player_submit` starts, pauses, resumes, stops and closes a player.

The call returns at once. The engine's or player's own lifecycle thread runs
queued calls in the order submitted and reports each result through a
`mockingbird_done_cb`. Packets pushed while a start is queued wait in the
player's queue and play once the output runs, and destroy runs whatever is still
queued before it frees.

```c
static void on_done(void* user, uint32_t op, int32_t status) { /* op ran, with status */ }

mockingbird_player_submit(player, MOCKINGBIRD_PLAYER_OP_START, on_done, NULL);
mockingbird_player_push(player, MOCKINGBIRD_CODEC_OPUS, pkt.data, pkt.size,
                        pkt.capture_ts_us, pkt.flags);   /* fine before on_done */
```

Closing a stream is slow too, and destroy would do it on the calling thread.
Submit `MOCKINGBIRD_PLAYER_OP_CLOSE` or `MOCKINGBIRD_ENGINE_OP_CLOSE` first: it
stops if needed and releases the device on the lifecycle thread.

## The port variants

A runtime whose callbacks can die with it uses the `_port` variants:
`mockingbird_set_wake_port`, `mockingbird_submit_port` and
`mockingbird_player_submit_port`. They take a `mockingbird_post_cb` and a port,
and the engine posts a message rather than calling host code.

A Dart isolate frees its `NativeCallable`s when it shuts down (hot restart, a
destroyed Flutter engine) even if nothing unregistered them, and an engine still
running then called freed code. With `NativeApi.postCObject` and a `SendPort`'s
`nativePort`, a dead isolate leaves only a closed port, which the post ignores.

A wake is a null message and a done is the int64 `op << 32 | (uint32)status`.

```c
mockingbird_set_wake_port(engine, (mockingbird_post_cb)post_cobject, port);
```

## Capture mode

`capture_performance` chooses how the platform runs live capture. The values
start with `MOCKINGBIRD_CAPTURE_PERFORMANCE_`:

| Value | Android (Oboe) | iOS, macOS (Core Audio) | Linux, Windows (miniaudio) |
|---|---|---|---|
| `DEFAULT` (0, the default) | `PerformanceMode::None`, the platform's normal path | one engine frame on iOS, the device's own buffer on macOS | low-latency profile |
| `LOW_LATENCY` | `LowLatency`, AAudio MMAP where the device has it | 5 ms buffers | low-latency profile |
| `POWER_SAVING` | `PowerSaving`, large buffers | 60 ms buffers | conservative profile |

The Core Audio sizes are requests; the hardware uses the closest it has, and
voice processing on macOS picks its own. `HOST_PCM` ignores the field. It is
fixed for the engine's life, and `mockingbird_update_config` refuses a change.

Version 0.2.2 always used `LOW_LATENCY`. On a Pixel 7 Pro running the camera at
the same time it stalled the audio DSP (`VERY LATE! Force window jump` in logcat)
and only about a quarter of the audio reached the engine.

Two counters in the stats tell lost audio apart:

- `capture_gaps` and `capture_gap_ms` count audio the platform never delivered,
  more than 200 ms behind the capture clock.
- `frames_dropped_capture` counts a worker falling behind the PCM ring, which
  holds 32768 samples by default, two seconds at 16 kHz.
