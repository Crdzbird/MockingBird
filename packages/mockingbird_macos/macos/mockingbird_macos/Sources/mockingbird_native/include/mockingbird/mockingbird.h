/*
 * mockingbird.h - canonical C ABI for the Mockingbird audio capture + detection engine.
 *
 * This header is THE contract. Implementation details may change; this surface
 * must remain stable across minor versions. Bindings (Dart/Kotlin/Swift/Go/.NET/
 * Python/Rust/Node/WASM) are generated from this file alone.
 *
 * ============================================================================
 * THREADING MODEL
 * ============================================================================
 *
 *   T1  RT capture thread (library)    alloc-free, never blocks, no host calls
 *           | PCM ring buffer    SPSC, lock-free, fixed size
 *           v
 *   T2  Worker thread (library)        preprocess -> VAD + anomaly ->
 *           |                          maintain pre-roll, encode segment
 *           | Encoded packet queue   bounded, drop-oldest on full
 *           v
 *   T3  Host drain thread (caller)     mockingbird_drain / mockingbird_release at any pace
 *
 * The two queues are the ONLY coupling between real-time work and the host.
 * A slow host drains slower; the packet queue drops oldest and raises
 * MOCKINGBIRD_EVT_OVERRUN. T1 and T2 never feel backpressure.
 *
 * ============================================================================
 * OWNERSHIP / SAFETY CONTRACT  (binding authors MUST honor)
 * ============================================================================
 *
 * 1. Create and destroy pair up.
 *    Every successful mockingbird_create() pairs with exactly one mockingbird_destroy().
 *    mockingbird_destroy() is idempotent on NULL.
 *
 * 2. Packets are borrowed.
 *    mockingbird_packet.data is a BORROWED pointer into an engine-owned pool. It is
 *    valid only until the matching mockingbird_release(). The host MUST copy or
 *    forward the bytes, then release promptly. Holding packets indefinitely
 *    will exhaust the pool and force overruns.
 *
 * 3. No exception crosses the ABI.
 *    No C++ exception ever crosses this surface. All errors flow through
 *    mockingbird_status_t. No errno reads, no thread-local error state.
 *
 * 4. One host thread drains.
 *    mockingbird_drain / mockingbird_release / mockingbird_poll_event are safe to call from ONE
 *    host thread concurrent with T1/T2. They are NOT safe to call from
 *    multiple host threads at once on the same engine. The host is responsible
 *    for serializing these calls if it wishes to fan out.
 *
 *    Lifecycle calls are serialized by the host.
 *    mockingbird_create / mockingbird_start / mockingbird_stop / mockingbird_push_pcm / mockingbird_get_stats
 *    and especially mockingbird_destroy must not overlap in time on the same engine.
 *    mockingbird_destroy FREES the engine: calling it while any other call is still in
 *    flight (a push in progress, a drain on another thread) is a use-after-free
 *    the library cannot defend against: the guard protecting it lives inside the
 *    object being freed. start/stop are internally serialized against each other
 *    (no double-join), but the host still owns the destroy ordering.
 *
 * 5. The event callback stays short.
 *    The callback registered via mockingbird_set_event_callback fires on T2
 *    (the worker thread). It MUST be non-blocking and MUST NOT re-enter the
 *    engine except for mockingbird_drain / mockingbird_release. Garbage-collected
 *    runtimes must marshal across a thread-safe shim (Dart
 *    NativeCallable.listener, JNI AttachCurrentThread, .NET pinned GCHandle).
 *
 * 6. Microphone permission belongs to the host.
 *    mockingbird_start() will return MOCKINGBIRD_ERR_PERMISSION if the OS denies capture,
 *    but the engine does not prompt. Host obtains permission first.
 *
 * 7. No raw audio is logged or stored by the library, and nothing is sent
 *    anywhere. Before its first ONNX Runtime environment exists the engine
 *    sets ORT_DISABLE_TELEMETRY=1, unless the host set that variable first,
 *    and it disables ONNX Runtime's telemetry events.
 *    The PCM stream is treated as sensitive (potentially voice / private
 *    interior audio). Encoded packets are emitted only via mockingbird_drain.
 *    The library writes nothing to disk and writes no audio bytes to stderr
 *    or syslog.
 *
 * 8. Caller input is validated at the boundary.
 *    mockingbird_create() validates every field of mockingbird_config_t. Lengths and
 *    pointers in mockingbird_push_pcm are bounds-checked. Invalid input returns
 *    MOCKINGBIRD_ERR_INVALID_ARG; it never crashes the engine.
 */

#ifndef MOCKINGBIRD_H
#define MOCKINGBIRD_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#  if defined(MOCKINGBIRD_BUILDING) && defined(MOCKINGBIRD_BUILD_SHARED)
#    define MOCKINGBIRD_API __declspec(dllexport)
#  else
#    define MOCKINGBIRD_API
#  endif
#else
#  define MOCKINGBIRD_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * VERSION
 * ========================================================================== */

#define MOCKINGBIRD_VERSION_MAJOR 1
#define MOCKINGBIRD_VERSION_MINOR 0
#define MOCKINGBIRD_VERSION_PATCH 0

/* ============================================================================
 * STATUS CODES
 *
 * Each failure has its own code. The host is not an adversary of the audio
 * it captures, so there is no reason to collapse failures into one code.
 * ========================================================================== */

typedef enum mockingbird_status {
    MOCKINGBIRD_OK                    =  0,
    MOCKINGBIRD_ERR_INVALID_ARG       = -1,
    MOCKINGBIRD_ERR_INVALID_STATE     = -2,
    MOCKINGBIRD_ERR_NO_MEMORY         = -3,
    MOCKINGBIRD_ERR_BACKEND           = -4,
    MOCKINGBIRD_ERR_NOT_RUNNING       = -5,
    MOCKINGBIRD_ERR_ALREADY_RUNNING   = -6,
    MOCKINGBIRD_ERR_QUEUE_EMPTY       = -7,   /* drain/poll: nothing available now */
    MOCKINGBIRD_ERR_PERMISSION        = -8,
    MOCKINGBIRD_ERR_UNSUPPORTED       = -9,
    MOCKINGBIRD_ERR_INTERNAL          = -10
} mockingbird_status_t;

/* ============================================================================
 * OPAQUE ENGINE HANDLE
 * ========================================================================== */

typedef struct mockingbird_engine mockingbird_engine_t;

/* ============================================================================
 * ENUMS
 * ========================================================================== */

typedef enum mockingbird_backend {
    MOCKINGBIRD_BACKEND_AUTO       = 0,   /* pick best available for the platform */
    MOCKINGBIRD_BACKEND_MINIAUDIO  = 1,   /* portable default */
    MOCKINGBIRD_BACKEND_OBOE       = 2,   /* Android, low latency */
    MOCKINGBIRD_BACKEND_COREAUDIO  = 3,   /* iOS + macOS, low latency */
    MOCKINGBIRD_BACKEND_HOST_PCM   = 4    /* no internal capture; host pushes PCM */
} mockingbird_backend_t;

typedef enum mockingbird_sample_format {
    MOCKINGBIRD_SAMPLE_S16 = 0            /* v1: signed 16-bit interleaved only */
} mockingbird_sample_format_t;

typedef enum mockingbird_vad_tier {
    MOCKINGBIRD_VAD_FAST   = 0,           /* libfvad, runtime default */
    MOCKINGBIRD_VAD_NEURAL = 1            /* Silero via ONNX Runtime, build-flag gated */
} mockingbird_vad_tier_t;

typedef enum mockingbird_codec {
    MOCKINGBIRD_CODEC_PCM_S16LE = 0,      /* passthrough, host-side encode */
    MOCKINGBIRD_CODEC_OPUS      = 1,      /* raw Opus packets, live path */
    MOCKINGBIRD_CODEC_FLAC      = 2,      /* reserved, not built in */
    /* Opus in Ogg (RFC 7845), one page per packet. A segment's first packet
     * starts with the OpusHead and OpusTags pages and its LAST packet ends
     * the stream, so concatenating one segment's payloads in order gives a
     * playable .opus file. The stream serial is the segment id. */
    MOCKINGBIRD_CODEC_OGG_OPUS  = 3
} mockingbird_codec_t;

typedef enum mockingbird_event_type {
    /* Stamped where speech began. The neural tier confirms speech a window
     * or two after it starts and stamps the first window that crossed the
     * threshold, never earlier than the segment's first packet or the
     * previous SPEECH_END. */
    MOCKINGBIRD_EVT_SPEECH_BEGIN    = 1,
    MOCKINGBIRD_EVT_SPEECH_END      = 2,
    MOCKINGBIRD_EVT_ANOMALY         = 3,  /* point event; opens its own segment */
    MOCKINGBIRD_EVT_SEGMENT_BEGIN   = 4,
    MOCKINGBIRD_EVT_SEGMENT_END     = 5,
    MOCKINGBIRD_EVT_OVERRUN         = 6,  /* packet queue dropped oldest */
    MOCKINGBIRD_EVT_BACKEND_ERROR   = 7,
    /* Semantic sound classification from YAMNet. reason_mask carries the
     * AudioSet class index (0..520, see yamnet_class_map.txt);
     * confidence is the model's top-1 probability in [0, 1]. Opens a
     * segment when the class is a known anomaly / animal / alarm. */
    MOCKINGBIRD_EVT_SOUND_CLASS     = 8,
    MOCKINGBIRD_EVT_DEGRADATION     = 9,  /* reason_mask = new degradation level (0..3),
                                       confidence  = worker busy fraction 0..1 */
    /* The operating system took the microphone away, for a phone call or
     * another app's recording; no frames arrive until CAPTURE_RESUMED. */
    MOCKINGBIRD_EVT_CAPTURE_INTERRUPTED = 10,
    /* Capture is running again after an interruption or a route change. */
    MOCKINGBIRD_EVT_CAPTURE_RESUMED     = 11,
    /* The input device changed (a headset plugged or unplugged, the default
     * device switched); the engine reopened capture on the new route. */
    MOCKINGBIRD_EVT_ROUTE_CHANGED       = 12,
    /* A keyword added with mockingbird_add_keyword was heard. reason_mask is
     * the id mockingbird_add_keyword returned; confidence is the keyword
     * model's score in [0, 1]. Does not open a segment. */
    MOCKINGBIRD_EVT_KEYWORD             = 13,
    /* An utterance was compared with the target speaker set with
     * mockingbird_set_target_speaker. reason_mask is 1 when the similarity
     * reached the threshold and 0 when it did not; confidence is the cosine
     * similarity, clamped to [0, 1]. segment_id is the utterance's segment. */
    MOCKINGBIRD_EVT_SPEAKER             = 14
} mockingbird_event_type_t;

/* How the platform runs live capture, mockingbird_config_t.capture_performance.
 * DEFAULT is the platform's normal capture path: on Android, Oboe's
 * PerformanceMode::None, which reads through the regular input path with a
 * larger buffer and keeps real time while another heavy client (a camera
 * pipeline) shares the audio DSP. LOW_LATENCY asks for the fast path
 * (Oboe LowLatency, AAudio MMAP where the device has it; the 0.2.2
 * behaviour), which can stall and drop audio under that load. POWER_SAVING
 * asks for large buffers (Oboe PowerSaving). miniaudio maps DEFAULT and
 * LOW_LATENCY to its low-latency profile and POWER_SAVING to its
 * conservative one. Core Audio is asked for 5 ms I/O buffers with
 * LOW_LATENCY, 60 ms with POWER_SAVING and otherwise about one frame; voice
 * processing on macOS sizes its own. HOST_PCM ignores it. Not live-tunable:
 * mockingbird_update_config refuses a change with MOCKINGBIRD_ERR_INVALID_ARG. */
typedef enum mockingbird_capture_performance {
    MOCKINGBIRD_CAPTURE_PERFORMANCE_DEFAULT      = 0,
    MOCKINGBIRD_CAPTURE_PERFORMANCE_LOW_LATENCY  = 1,
    MOCKINGBIRD_CAPTURE_PERFORMANCE_POWER_SAVING = 2
} mockingbird_capture_performance_t;

/* Bits of mockingbird_config_t.voice_processing. */
enum {
    MOCKINGBIRD_VOICE_ECHO_CANCEL    = 1u << 0,  /* remove the device's own playback */
    MOCKINGBIRD_VOICE_GAIN_CONTROL   = 1u << 1,  /* automatic input gain */
    MOCKINGBIRD_VOICE_NOISE_SUPPRESS = 1u << 2   /* the platform's noise suppressor */
};

/* Packet flags. Bitmask. */
enum {
    MOCKINGBIRD_PKT_FLAG_PREROLL  = 1u << 0,  /* pre-segment frames captured before trigger */
    MOCKINGBIRD_PKT_FLAG_POSTROLL = 1u << 1,  /* trailing frames after detector closes */
    MOCKINGBIRD_PKT_FLAG_KEYFRAME = 1u << 2,  /* first encoded frame of a segment */
    MOCKINGBIRD_PKT_FLAG_LAST     = 1u << 3   /* terminal packet of a segment. Set on the
                                               * frame that closes it after trailing
                                               * silence or at segment_max_ms. When stop
                                               * cuts a segment short, only an encoder
                                               * with a container to finish (Ogg Opus)
                                               * emits a LAST packet; SEGMENT_END always
                                               * arrives. */
};

/* Anomaly trigger reason. Bitmask in mockingbird_event.reason_mask when
 * type == MOCKINGBIRD_EVT_ANOMALY. */
enum {
    MOCKINGBIRD_ANOMALY_RMS           = 1u << 0,
    MOCKINGBIRD_ANOMALY_SPECTRAL_FLUX = 1u << 1,
    MOCKINGBIRD_ANOMALY_CENTROID      = 1u << 2
};

/* ============================================================================
 * CONFIG
 *
 * All fields are validated by mockingbird_create. Out-of-range values
 * return MOCKINGBIRD_ERR_INVALID_ARG without partial construction.
 * ========================================================================== */

typedef struct mockingbird_config {
    /* --- Capture ----------------------------------------------------------- */
    mockingbird_backend_t        backend;
    uint32_t               sample_rate_hz;    /* 8000, 16000, 32000 or 48000 */
    uint16_t               channels;          /* v1: 1 (mono). Validated. */
    mockingbird_sample_format_t  sample_format;
    uint32_t               frame_ms;          /* 10, 20 or 30; OPUS and OGG_OPUS
                                               * take 10 or 20 only, and
                                               * mockingbird_create returns
                                               * MOCKINGBIRD_ERR_UNSUPPORTED
                                               * for 30, as for 32 kHz */

    /* --- Preprocess -------------------------------------------------------- */
    int  enable_rnnoise;                      /* 0 = off, 1 = on */

    /* --- VAD --------------------------------------------------------------- */
    int               enable_vad;             /* 0 = passthrough (all frames flow);
                                               * 1 = drive segments off VAD. */
    mockingbird_vad_tier_t  vad_tier;
    int               vad_aggressiveness;     /* libfvad: 0..3. Ignored for NEURAL. */
    float             vad_neural_threshold;   /* Silero P(speech) threshold, 0..1.
                                               * Ignored for FAST. */
    uint32_t          vad_hangover_ms;        /* trailing silence to confirm SPEECH_END */

    /* --- Anomaly gate ------------------------------------------------------ */
    int       enable_anomaly;
    float     anomaly_rms_z;                  /* z-score over rolling background */
    float     anomaly_flux_z;
    uint32_t  anomaly_background_ms;          /* rolling window length */

    /* --- Segmentation ------------------------------------------------------ */
    uint32_t  pre_roll_ms;                    /* frames retained ahead of trigger */
    uint32_t  post_roll_ms;                   /* trailing audio kept after the detectors
                                               * go quiet; the segment closes after the
                                               * longer of this and vad_hangover_ms */
    uint32_t  segment_max_ms;                 /* hard cap: the frame that reaches it is
                                               * LAST and the next active frame opens a
                                               * new segment; 0 = unbounded */

    /* --- Encoder ----------------------------------------------------------- */
    mockingbird_codec_t  codec;
    uint32_t       opus_bitrate_bps;          /* 6000..510000, for OPUS and OGG_OPUS */
    int            opus_vbr;                  /* 0 = CBR, 1 = VBR */
    int            opus_complexity;           /* 0..10 */

    /* --- Queues ------------------------------------------------------------ */
    uint32_t  pcm_ring_frames;                /* SPSC PCM ring capacity, frames */
    uint32_t  packet_queue_capacity;          /* bounded packet queue depth */

    /* --- Wait handle ------------------------------------------------------- */
    int       enable_wait_handle;             /* if set, mockingbird_wait_handle is valid */

    /* --- Detector model assets --------------------------------------------- */

    /* Filesystem path to the Silero VAD ONNX model. Read only when
     * vad_tier == MOCKINGBIRD_VAD_NEURAL AND the build was compiled with
     * MOCKINGBIRD_HAVE_NEURAL_VAD. NULL falls back to:
     *   1. MOCKINGBIRD_NEURAL_VAD_MODEL env var
     *   2. "silero_vad.onnx" in the current working directory
     * The path is borrowed only for the mockingbird_create call; the engine
     * copies any string it needs to retain. */
    const char* neural_vad_model_path;

    /* --- Sound classifier (YAMNet) ----------------------------------------- */

    /* 0 = disabled. When set, the engine buffers 3 s of audio at the
     * configured sample rate, runs YAMNet every sound_class_interval_ms,
     * and emits MOCKINGBIRD_EVT_SOUND_CLASS when the top-1 probability for an
     * "interesting" class (animal / alarm / glass / speech / cry) crosses
     * sound_class_threshold. Compiled only when MOCKINGBIRD_HAVE_SOUND_CLASS
     * is defined (same ONNX Runtime path as Neural VAD). */
    int      enable_sound_class;

    /* Filesystem path to the YAMNet ONNX model. NULL falls back to the
     * MOCKINGBIRD_SOUND_CLASS_MODEL env var, then "yamnet_3s.onnx" in the
     * current working directory. */
    const char* sound_class_model_path;

    /* Top-1 probability threshold for emitting MOCKINGBIRD_EVT_SOUND_CLASS.
     * 0 falls back to a sensible default (0.4). */
    float    sound_class_threshold;

    /* How often the classifier runs, in milliseconds. 0 falls back to 500. */
    uint32_t sound_class_interval_ms;

    /* Continuous PCM tap. Packets are segment-gated (they flow only while a
     * detector holds a segment open), so a host that also wants an UNGATED
     * stream (to draw a waveform, or to archive everything while still
     * receiving detections) enables the tap and drains it with
     * mockingbird_read_pcm.
     *
     * The tap carries the same frames the detectors and encoder consume, i.e.
     * AFTER RNNoise when enable_rnnoise is set. It is a bounded ring: if the
     * host does not drain fast enough the newest samples are dropped and
     * mockingbird_stats.tap_samples_dropped counts them. */
    int      enable_pcm_tap;

    /* Tap ring capacity in SAMPLES. 0 falls back to 1 second at the working
     * rate. Rounded up to a power of two internally. */
    uint32_t pcm_tap_frames;

    /* Silence gate. A frame whose input RMS (measured BEFORE noise suppression,
     * same value as mockingbird_stats_t.input_rms_dbfs) is below this level is
     * "quiet". Quiet frames skip RNNoise (they carry nothing to denoise), and
     * the sound classifier skips an inference whose entire 3 s window was
     * quiet (YAMNet would only ever answer "Silence"). VAD and the anomaly
     * detector are NOT gated: they are cheap and their behaviour must not
     * depend on level. Audio itself is never gated: every frame still flows
     * to the tap and the encoder.
     *   0        => default, -60 dBFS (conservative: digital silence / muted
     *               mic; raise to ~-50 to also skip quiet-room tone)
     *   <= -120  => disabled (nothing is ever quiet)
     * Live-tunable via mockingbird_update_config. */
    float    silence_gate_dbfs;

    /* Adaptive degradation. When the worker, or the thread that runs the slow
     * models of a live capture, cannot keep up (it spends more than
     * degrade_busy_ppm of wall time processing over a ~1 s window, or the
     * capture ring dropped frames), the engine sheds the most expensive
     * optional work in steps, and restores it after ~3 calm windows:
     *   level 1: sound-class inference cadence x2
     *   level 2: sound-class inference cadence x4
     *   level 3: sound-class inference suspended (audio still buffered, so
     *            recovery is immediate)
     * Each change emits MOCKINGBIRD_EVT_DEGRADATION (reason_mask = new level,
     * confidence = busy fraction) and is visible in
     * mockingbird_stats_t.degradation_level. Default OFF: the policy reacts to wall-
     * clock timing, so a host that pushes HOST_PCM faster than real time
     * (offline processing, the conformance harness) would otherwise get
     * timing-dependent output. Turn it on for live capture on constrained
     * devices. Live-tunable. */
    int      enable_adaptive_degradation;
    uint32_t degrade_busy_ppm;                /* 0 => 700000 (70%); max 1000000 */

    /* Worker wake batching. The capture thread normally wakes the worker on
     * every push (every 10-20 ms frame). With N > 1 it wakes the worker only
     * once at least N frames are queued, so the worker runs N frames per wake
     * and sleeps N times longer between them. CPU work is unchanged; what
     * drops is the wakeup rate, which on phones is what timer coalescing and
     * the scheduler reward with battery. Cost: up to (N-1) frames of added
     * detection latency. 0 or 1 = wake per push. Bounded so the ring can
     * always hold a batch; live-tunable. */
    uint32_t worker_batch_frames;

    /* Platform voice processing for live capture, a MOCKINGBIRD_VOICE_* mask;
     * 0 (the default) captures the raw microphone. iOS and macOS switch to
     * the VoiceProcessingIO unit, Android to the VOICE_COMMUNICATION input
     * preset, and the web passes the bits as getUserMedia constraints. Linux
     * and Windows have no platform processing and ignore it. Each platform
     * applies what it can; mockingbird_stats_t.voice_processing_active says
     * which bits are in effect. Ignored for HOST_PCM. Not live-tunable. */
    uint32_t  voice_processing;

    /* The platform's capture mode, see mockingbird_capture_performance_t.
     * Defaults to MOCKINGBIRD_CAPTURE_PERFORMANCE_DEFAULT (0). */
    mockingbird_capture_performance_t capture_performance;

    /* Reserved for future expansion. MUST be zeroed by mockingbird_config_defaults
     * and treated as zero by the engine. Allows additive growth without ABI
     * break. */
    uint32_t  _reserved[2];
} mockingbird_config_t;

/* ============================================================================
 * PACKET (borrowed view)
 *
 * The data pointer is owned by the engine pool. Valid only until the
 * matching mockingbird_release. After release the bytes may be overwritten.
 * ========================================================================== */

typedef struct mockingbird_packet {
    uint64_t       segment_id;                /* monotonic per engine */
    uint64_t       pts_us;                    /* offset from segment begin */
    uint64_t       capture_ts_us;             /* monotonic capture clock */
    uint32_t       flags;                     /* MOCKINGBIRD_PKT_FLAG_* bitmask */
    mockingbird_codec_t  codec;
    const uint8_t* data;                      /* borrowed */
    uint32_t       size;
    uint32_t       _reserved;                 /* engine-internal cookie.
                                               * Bindings: do not read or modify.
                                               * Pass the packet struct back to
                                               * mockingbird_release unchanged. */
} mockingbird_packet_t;

/* ============================================================================
 * EVENT
 * ========================================================================== */

typedef struct mockingbird_event {
    mockingbird_event_type_t  type;
    uint64_t            segment_id;           /* 0 if not segment-bound */
    uint64_t            timestamp_us;         /* capture clock */
    uint32_t            reason_mask;          /* ANOMALY: MOCKINGBIRD_ANOMALY_* bits.
                                               * SOUND_CLASS: YAMNet class index.
                                               * BACKEND_ERROR: a mockingbird_status_t
                                               *   stored as-is; REINTERPRET the
                                               *   bits as int32_t to recover the
                                               *   negative code (e.g. 0xFFFFFFFC
                                               *   == MOCKINGBIRD_ERR_BACKEND -4). */
    float               confidence;           /* 0..1 where meaningful */
    uint32_t            _reserved;
} mockingbird_event_t;

/* ============================================================================
 * STATS  (observability; never carries audio bytes)
 * ========================================================================== */

typedef struct mockingbird_stats {
    uint64_t  frames_captured;
    uint64_t  frames_dropped_capture;         /* SPSC ring overflow (should be 0) */
    uint64_t  packets_emitted;
    uint64_t  packets_dropped;                /* bounded queue drop-oldest */
    uint64_t  segments_opened;
    uint64_t  segments_closed;
    uint32_t  pcm_ring_fill_frames;
    uint32_t  packet_queue_fill;

    /* Input signal level of the most recently processed frame, in dBFS
     * (0.0 == full scale, negative below; floored at -120.0 for digital
     * silence). Measured on the captured frame BEFORE noise suppression, so it
     * reflects what the microphone actually received, which is the right value to drive
     * a level meter. Both are 0.0 until the first frame is processed. */
    float     input_rms_dbfs;
    float     input_peak_dbfs;

    /* Samples the continuous PCM tap had to drop because the host did not drain
     * it fast enough. Always 0 when enable_pcm_tap is 0. */
    uint64_t  tap_samples_dropped;

    /* Worker health. busy_ppm is the share of wall time the worker spent
     * processing frames over the most recent ~1 s window (parts per million;
     * 1000000 == saturated). max_frame_us is the longest single frame since
     * start. With live capture neither includes the sound classifier and
     * speaker verification, which run on a thread of their own. wakeups counts
     * worker thread parks/unparks; on mobile, wakeup rate is a better battery
     * proxy than CPU share. */
    uint32_t  worker_busy_ppm;
    uint32_t  worker_max_frame_us;
    uint64_t  worker_wakeups;

    /* Work-shedding counters. `skipped` counts inferences that were due but
     * gated (silence gate or degradation); preproc_frames_skipped counts
     * frames RNNoise did not run on because they were quiet. */
    uint64_t  sound_class_inferences;
    uint64_t  sound_class_inferences_skipped;
    uint64_t  preproc_frames_skipped;

    /* Current adaptive-degradation level (0 = nominal .. 3 = classifier
     * suspended). Always 0 unless enable_adaptive_degradation is set. */
    uint32_t  degradation_level;

    /* The MOCKINGBIRD_VOICE_* bits the capture backend applied, which can be
     * fewer than requested. 0 for HOST_PCM and before the first start. */
    uint32_t  voice_processing_active;

    /* Times capture was reopened after an interruption or route change. */
    uint32_t  capture_restarts;

    /* Audio the platform lost before it reached the engine, estimated from
     * the capture clock: each time a capture chunk arrives more than 200 ms
     * later than the audio delivered so far accounts for, capture_gaps
     * grows by one and capture_gap_ms by the missing time. A stalled audio
     * DSP, a late or dropped capture callback and an interruption all show
     * here; frames_dropped_capture counts the separate case of the worker
     * falling behind and the PCM ring overflowing. 0 for HOST_PCM. */
    uint32_t  capture_gaps;
    uint32_t  capture_gap_ms;

    uint32_t  _reserved[3];                   /* additive growth; always 0 */
} mockingbird_stats_t;

/* ============================================================================
 * EVENT CALLBACK TYPE
 *
 * Fires on T2 (worker thread). Non-blocking. Must not re-enter
 * the engine except mockingbird_drain / mockingbird_release. Pointer to evt is borrowed
 * for the duration of the call.
 * ========================================================================== */

typedef void (*mockingbird_event_cb)(const mockingbird_event_t* evt, void* user);

/* A wake carries no data: it says the event or packet queue gained an entry. */
typedef void (*mockingbird_wake_cb)(void* user);

/* Reports a call queued with mockingbird_submit or mockingbird_player_submit:
 * op is the call that ran and status its result. */
typedef void (*mockingbird_done_cb)(void* user, uint32_t op, int32_t status);

/* A host runtime's message post, for the _port variants below. The engine
 * calls post(port, message) instead of host code, so nothing breaks when
 * the host's runtime goes away without unregistering: a Dart isolate frees
 * every NativeCallable when it shuts down (hot restart, a destroyed Flutter
 * engine) and a callback still registered would then be freed code. post
 * must outlive every port and fail harmlessly on a closed one; Dart's
 * NativeApi.postCObject with a SendPort's nativePort does both. message
 * points to a Dart_CObject-compatible message, read during the call only:
 * null for a wake, and for a done the int64 op * 2^32 + (uint32_t)status. */
typedef int8_t (*mockingbird_post_cb)(int64_t port, void* message);

/* ============================================================================
 * LIFECYCLE
 * ========================================================================== */

/* Populate cfg with safe, documented defaults. Zeroes reserved fields.
 * Returns MOCKINGBIRD_ERR_INVALID_ARG if out_cfg is NULL. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_config_defaults(mockingbird_config_t* out_cfg);

/* Construct an engine. Validates every field of cfg.
 * On success *out_engine is non-NULL and ownership transfers to caller.
 * On failure *out_engine is set to NULL and nothing is allocated.
 *
 * Pair with mockingbird_destroy.
 * No exception escapes. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_create(const mockingbird_config_t* cfg,
                                      mockingbird_engine_t**      out_engine);

/* Tear down. Stops capture if running, flushes nothing, frees pools.
 * Safe on NULL. After this call the handle is invalid. */
MOCKINGBIRD_API void mockingbird_destroy(mockingbird_engine_t* engine);

/* ============================================================================
 * CONTROL
 * ========================================================================== */

/* Begin capture + detection. Idempotent: returns MOCKINGBIRD_ERR_ALREADY_RUNNING if
 * already started. Returns MOCKINGBIRD_ERR_PERMISSION if the OS denies microphone
 * access (the library does not prompt). */
MOCKINGBIRD_API mockingbird_status_t mockingbird_start(mockingbird_engine_t* engine);

/* Stop capture. Drains in-flight encoded segments before returning. After
 * stop, queued packets remain available via mockingbird_drain until released. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_stop(mockingbird_engine_t* engine);

/* Start, stop and close without blocking the caller. Opening or closing the
 * microphone can take hundreds of milliseconds; submit queues the call on
 * the engine's lifecycle thread and returns at once. That thread runs queued
 * calls one at a time in the order submitted, each exactly as
 * mockingbird_start or mockingbird_stop, and then calls done(user, op,
 * status) with that call's result. MOCKINGBIRD_OK means queued, and done is
 * then called exactly once; any other status means nothing was queued. done
 * may be NULL, runs on the lifecycle thread, and must not destroy the
 * engine. destroy first runs everything still queued, calling done for
 * each. The thread starts on the first submit. */
typedef enum mockingbird_engine_op {
    MOCKINGBIRD_ENGINE_OP_START = 0,
    MOCKINGBIRD_ENGINE_OP_STOP  = 1,
    MOCKINGBIRD_ENGINE_OP_CLOSE = 2   /* stop if running, then release the
                                       * microphone so destroy has nothing
                                       * slow left to do; a later START
                                       * opens it again */
} mockingbird_engine_op_t;

MOCKINGBIRD_API mockingbird_status_t mockingbird_submit(mockingbird_engine_t*   engine,
                                                        mockingbird_engine_op_t op,
                                                        mockingbird_done_cb     done,
                                                        void*                   user);

/* mockingbird_submit reporting through post(port, message) instead of a
 * done callback; see mockingbird_post_cb. post may be NULL. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_submit_port(mockingbird_engine_t*   engine,
                                                             mockingbird_engine_op_t op,
                                                             mockingbird_post_cb     post,
                                                             int64_t                 port);

/* ============================================================================
 * EVENTS  (pick push OR pull; both are wired)
 * ========================================================================== */

/* Push model: register a callback. Pass cb == NULL to unregister.
 * Callback fires on T2; see callback discipline above. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_set_event_callback(mockingbird_engine_t* engine,
                                                  mockingbird_event_cb  cb,
                                                  void*           user);

/* Pull model: copy the next event into *out_evt.
 * Returns MOCKINGBIRD_ERR_QUEUE_EMPTY when nothing is pending (non-blocking). */
MOCKINGBIRD_API mockingbird_status_t mockingbird_poll_event(mockingbird_engine_t*  engine,
                                          mockingbird_event_t*   out_evt);

/* Wake model: lets a host that pulls skip its polling timer. cb fires when
 * an event or packet is queued, then stays quiet until the host calls
 * mockingbird_ack_wake, so a burst of frames costs one call. The host acks
 * first and drains both queues after, which loses no wake: anything queued
 * after the ack fires cb again.
 *
 * cb runs on whichever engine thread queued the entry, under a lock, so it
 * must only signal (post a message, set a flag) and never call into the
 * engine. Once mockingbird_set_wake_callback(engine, NULL, NULL) returns, cb is
 * not running and will not run again, so its resources can be freed.
 * Registering resets the pending state and replaces any wake port; drain
 * once after registering to pick up anything already queued. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_set_wake_callback(mockingbird_engine_t* engine,
                                                 mockingbird_wake_cb   cb,
                                                 void*                 user);

/* The wake as a message: on each wake the engine calls post(port, message)
 * with a null message instead of calling host code, so a host runtime that
 * shuts down without unregistering leaves nothing freed behind; see
 * mockingbird_post_cb. Registering replaces any wake callback or port, and
 * the same rules apply: NULL post unregisters, and once the call returns the
 * previous post is not running and will not run again. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_set_wake_port(mockingbird_engine_t* engine,
                                                               mockingbird_post_cb   post,
                                                               int64_t               port);

/* Re-arms the wake callback. Call it before draining. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_ack_wake(mockingbird_engine_t* engine);

/* ============================================================================
 * SEPARATED SEND PATH
 *
 * The data pointer is borrowed. The host must copy/forward then call
 * mockingbird_release with the same packet struct. Holding more than
 * packet_queue_capacity packets at once will exhaust the pool and force
 * overruns on the producing side.
 * ========================================================================== */

/* Pop the next encoded packet. Returns MOCKINGBIRD_ERR_QUEUE_EMPTY if none.
 * out_pkt.data points into the engine pool. Treat as immutable. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_drain(mockingbird_engine_t*  engine,
                                     mockingbird_packet_t*  out_pkt);

/* Return a previously drained packet to the pool. The same struct (with the
 * same .data pointer) must be passed back. Passing a foreign pointer is
 * undefined: returns MOCKINGBIRD_ERR_INVALID_ARG when detectable. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_release(mockingbird_engine_t*        engine,
                                       const mockingbird_packet_t*  pkt);

/* Drain the continuous PCM tap (requires config.enable_pcm_tap).
 *
 * Copies up to max_samples int16 mono samples into out and writes the count to
 * out_written. Unlike mockingbird_drain, this is NOT gated by segments: it delivers
 * every frame the worker processed, so a host can render a waveform or archive
 * the full stream while still receiving detections and encoded packets.
 *
 * Returns MOCKINGBIRD_OK (out_written may be 0 when nothing is buffered),
 * MOCKINGBIRD_ERR_UNSUPPORTED if the tap is disabled, or MOCKINGBIRD_ERR_INVALID_ARG on a
 * null argument. The host owns `out`; nothing is borrowed, so there is no
 * release call. Drain from ONE thread (same single-consumer contract as
 * mockingbird_drain). */
MOCKINGBIRD_API mockingbird_status_t mockingbird_read_pcm(mockingbird_engine_t* engine,
                                        int16_t*        out,
                                        uint32_t        max_samples,
                                        uint32_t*       out_written);

/* ============================================================================
 * RUNTIME RECONFIGURATION
 * ========================================================================== */

/* Retune a RUNNING (or stopped) engine in place, without destroying it.
 *
 * Pass a full mockingbird_config_t: the STRUCTURAL fields must match the ones the
 * engine was created with, and only the TUNABLE subset is applied:
 *
 *   tunable    enable_vad, enable_anomaly, enable_sound_class,
 *              vad_aggressiveness, vad_neural_threshold, vad_hangover_ms,
 *              anomaly_rms_z, anomaly_flux_z, sound_class_threshold
 *
 *   structural everything else (backend, rate, channels, frame_ms, codec,
 *              vad_tier, model paths, rnnoise, roll/segment/background/interval
 *              durations, queue sizes, wait handle): these size buffers, pick
 *              backends, and load models, so they are fixed for the engine's
 *              lifetime.
 *
 * The easiest correct call is: take the config you passed to mockingbird_create,
 * change a tunable field, and pass it back.
 *
 * Returns MOCKINGBIRD_ERR_INVALID_ARG if the config fails normal validation, if any
 * structural field differs, or if it tries to switch ON a detector that was OFF
 * at create time (that detector was never constructed, so it cannot start).
 * Turning a detector off and back on again is supported.
 *
 * The change is applied by the worker between frames: detector state (VAD
 * hysteresis, the anomaly rolling background, the classifier's EMA) is
 * PRESERVED, so retuning mid-utterance does not restart detection or reload
 * models. Safe to call from any thread; it does not block the worker. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_update_config(mockingbird_engine_t*       engine,
                                             const mockingbird_config_t* cfg);

/* ============================================================================
 * OBSERVABILITY
 * ========================================================================== */

MOCKINGBIRD_API mockingbird_status_t mockingbird_get_stats(mockingbird_engine_t*  engine,
                                         mockingbird_stats_t*   out_stats);

/* ============================================================================
 * OPTIONAL WAIT HANDLE
 *
 * Reserved for a pollable handle that lets the host block instead of
 * polling mockingbird_drain. No platform implements it yet: the call
 * validates its arguments and returns MOCKINGBIRD_ERR_UNSUPPORTED. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_wait_handle(mockingbird_engine_t*  engine,
                                           intptr_t*        out_handle);

/* ============================================================================
 * INPUT DEVICES
 *
 * mockingbird_list_input_devices fills up to `capacity` entries for a capture
 * backend and sets *out_count to the number of devices, which can be larger.
 * Pass capacity 0 to count. Ids are opaque, UTF-8 and stable while the device
 * is connected. MINIAUDIO and COREAUDIO on macOS list devices; iOS lists the
 * session's available inputs. Android returns MOCKINGBIRD_ERR_UNSUPPORTED:
 * there, list devices with AudioManager and pass AudioDeviceInfo.getId() as
 * the id.
 *
 * mockingbird_set_input_device selects the device the next start opens;
 * NULL or "" follows the system default, which is also the default. It
 * fails with MOCKINGBIRD_ERR_INVALID_STATE while the engine runs and with
 * MOCKINGBIRD_ERR_UNSUPPORTED for HOST_PCM. The id is copied.
 * ========================================================================== */
typedef struct mockingbird_device {
    char      id[256];
    char      name[256];
    int       is_default;
    uint32_t  _reserved[3];
} mockingbird_device_t;

MOCKINGBIRD_API mockingbird_status_t mockingbird_list_input_devices(mockingbird_backend_t backend,
                                                  mockingbird_device_t* out,
                                                  uint32_t              capacity,
                                                  uint32_t*             out_count);

MOCKINGBIRD_API mockingbird_status_t mockingbird_set_input_device(mockingbird_engine_t* engine,
                                                const char*           device_id);

/* ============================================================================
 * KEYWORD SPOTTING
 *
 * Wake words and short commands with openWakeWord-compatible models: a
 * shared front end (a mel spectrogram model and Google's speech embedding
 * model) feeds one small classifier per keyword every 80 ms. The first
 * score arrives about 1.3 s after start, once the classifiers have their
 * input history. 16 kHz only; needs a build with ONNX Runtime.
 *
 * mockingbird_set_keyword_frontend names the two front-end models; NULL or
 * "" falls back to the MOCKINGBIRD_KEYWORD_MELSPECTROGRAM_MODEL and
 * MOCKINGBIRD_KEYWORD_EMBEDDING_MODEL env vars, then "melspectrogram.onnx"
 * and "embedding_model.onnx" in the working directory.
 *
 * mockingbird_add_keyword registers one classifier model and returns its id
 * (0, 1, 2 in the order added) for MOCKINGBIRD_EVT_KEYWORD. threshold is the
 * score that fires it; 0 falls back to 0.5. After firing, a keyword stays
 * quiet for one second and until its score falls below the threshold. Up
 * to 16 keywords; mockingbird_clear_keywords removes them all.
 *
 * All three copy their strings and fail with MOCKINGBIRD_ERR_INVALID_STATE
 * while the engine runs; changes apply from the next start. A model that
 * fails to load at start is reported as MOCKINGBIRD_EVT_BACKEND_ERROR and
 * keyword spotting stays off for that run.
 * ========================================================================== */
MOCKINGBIRD_API mockingbird_status_t mockingbird_set_keyword_frontend(mockingbird_engine_t* engine,
                                                    const char* melspectrogram_path,
                                                    const char* embedding_path);

MOCKINGBIRD_API mockingbird_status_t mockingbird_add_keyword(mockingbird_engine_t* engine,
                                           const char*           model_path,
                                           float                 threshold,
                                           uint32_t*             out_id);

MOCKINGBIRD_API mockingbird_status_t mockingbird_clear_keywords(mockingbird_engine_t* engine);

/* ============================================================================
 * SPEAKER VERIFICATION
 *
 * Tells whether each utterance comes from one enrolled person, with a speaker
 * embedding model: by default CAM++ from 3D-Speaker, trained on Chinese and
 * English speakers and used for any language. 16 kHz only; utterances come
 * from voice detection, so enable_vad must be set; needs a build with ONNX
 * Runtime. It recognises a voice, it does not separate overlapping ones.
 *
 * mockingbird_set_speaker_model names the model; NULL or "" falls back to
 * the MOCKINGBIRD_SPEAKER_MODEL env var, then "speaker_campplus.onnx" in the
 * working directory. Only while stopped; the path is copied.
 *
 * mockingbird_speaker_embedding computes the voice print of 16 kHz mono
 * samples on the calling thread: at least 0.5 s, and 3 to 10 s of one person
 * speaking gives the steadiest result. It writes at most capacity values to
 * out and sets *out_dim to the print's length (192 for the default model).
 * The first call loads the model. Keep the print to enroll the speaker again
 * later without recording.
 *
 * mockingbird_set_target_speaker sets the print utterances are compared
 * with, and the cosine similarity that counts as a match; 0 falls back to
 * 0.5. NULL clears the target. Allowed while running; the print is copied.
 *
 * While a target is set, each utterance of at least 0.5 s, from SPEECH_BEGIN
 * to SPEECH_END and at most its first 8 s, produces one
 * MOCKINGBIRD_EVT_SPEAKER, stamped with the end of the utterance. With live
 * capture the comparison runs beside the worker, so the event can follow
 * SPEECH_END and SEGMENT_END; stop waits for it.
 * ========================================================================== */
MOCKINGBIRD_API mockingbird_status_t mockingbird_set_speaker_model(mockingbird_engine_t* engine,
                                                 const char*           model_path);

MOCKINGBIRD_API mockingbird_status_t mockingbird_speaker_embedding(mockingbird_engine_t* engine,
                                                 const int16_t*        samples,
                                                 uint32_t              count,
                                                 float*                out,
                                                 uint32_t              capacity,
                                                 uint32_t*             out_dim);

MOCKINGBIRD_API mockingbird_status_t mockingbird_set_target_speaker(mockingbird_engine_t* engine,
                                                  const float*          embedding,
                                                  uint32_t              dim,
                                                  float                 threshold);

/* ============================================================================
 * OPUS DECODER
 *
 * Turns the packets the engine emits with MOCKINGBIRD_CODEC_OPUS back into
 * int16 PCM through the vendored libopus. Opus carries state from packet to
 * packet, so a stream gets its own decoder, its packets go in in order, and a
 * packet that never arrived goes through mockingbird_decoder_conceal in its
 * place. Packets from any Opus encoder decode, not only the engine's.
 *
 * Counts are frames, one sample per channel: out receives frames * channels
 * interleaved int16 values, and max_frames is how many frames out can hold.
 * Nothing is written past max_frames * channels values.
 *
 * mockingbird_decoder_create takes the output rate, 8000, 12000, 16000, 24000
 * or 48000 Hz, and 1 or 2 channels; any packet decodes at any of them, and a
 * stereo packet is mixed down for a mono decoder. Anything else is
 * MOCKINGBIRD_ERR_INVALID_ARG.
 *
 * mockingbird_decoder_decode decodes one packet of 1..65536 bytes and sets
 * *out_frames to its duration. A packet libopus cannot parse, or one longer
 * than max_frames, returns MOCKINGBIRD_ERR_INVALID_ARG and writes nothing to
 * out; the decoder stays usable. A buffer of 120 ms (5760 frames at 48 kHz)
 * fits every Opus packet.
 *
 * mockingbird_decoder_conceal synthesises `frames` of audio for one missing
 * packet from the decoder's history (packet loss concealment), so the next
 * packet continues smoothly. frames must be a multiple of 2.5 ms and at most
 * 120 ms; 0 means the duration of the last decoded packet, or 20 ms before
 * the first one.
 *
 * mockingbird_decoder_reset forgets the history, for a new stream on the
 * same decoder. mockingbird_decoder_destroy is safe on NULL.
 *
 * A decoder is used by one thread at a time; separate decoders are
 * independent. A build without libopus returns MOCKINGBIRD_ERR_UNSUPPORTED
 * from mockingbird_decoder_create.
 * ========================================================================== */
typedef struct mockingbird_decoder mockingbird_decoder_t;

MOCKINGBIRD_API mockingbird_status_t mockingbird_decoder_create(uint32_t                sample_rate_hz,
                                                                uint16_t                channels,
                                                                mockingbird_decoder_t** out_decoder);

MOCKINGBIRD_API void mockingbird_decoder_destroy(mockingbird_decoder_t* decoder);

MOCKINGBIRD_API mockingbird_status_t mockingbird_decoder_decode(mockingbird_decoder_t* decoder,
                                                                const uint8_t*         data,
                                                                uint32_t               size,
                                                                int16_t*               out,
                                                                uint32_t               max_frames,
                                                                uint32_t*              out_frames);

MOCKINGBIRD_API mockingbird_status_t mockingbird_decoder_conceal(mockingbird_decoder_t* decoder,
                                                                 uint32_t               frames,
                                                                 int16_t*               out,
                                                                 uint32_t               max_frames,
                                                                 uint32_t*              out_frames);

MOCKINGBIRD_API mockingbird_status_t mockingbird_decoder_reset(mockingbird_decoder_t* decoder);

/* ============================================================================
 * PLAYER
 *
 * Plays Opus packets, or int16 PCM, on the device's output through a small
 * jitter buffer ordered by pts_us. The same backends as capture: Core Audio
 * on Apple, Oboe on Android, miniaudio on Linux and Windows. HOST_PCM opens
 * no device: the host pulls the mixed-down output with mockingbird_player_read
 * and plays it itself, which is how the web build plays through Web Audio.
 *
 * Feeding. mockingbird_player_push takes one packet: MOCKINGBIRD_CODEC_OPUS
 * bytes, or MOCKINGBIRD_CODEC_PCM_S16LE samples at the player's rate and
 * channel count, 1..8192 bytes and at most 120 ms. pts_us is the packet's
 * place on one timeline, in microseconds: for the engine's own packets that
 * is mockingbird_packet_t.capture_ts_us, one clock for the whole run, since
 * mockingbird_packet_t.pts_us restarts with every segment. flags are MOCKINGBIRD_PKT_FLAG_*,
 * and LAST ends a talkspurt so the player goes quiet without counting an
 * underrun. A packet is copied before the call returns. When every slot is
 * taken the packet is dropped and counted; push never blocks. Packets may be
 * pushed before start; they play once it starts.
 *
 * Playout. The first packet waits target_delay_ms, or until that much audio
 * is buffered, then packets play back to back in pts order:
 *   - a packet that is missing when its turn comes is concealed, as long as
 *     the hole is at most conceal_max_ms; a longer hole is silence between
 *     talkspurts, and the next packet starts after target_delay_ms again
 *   - a packet that arrives after its turn, or twice, is dropped
 *   - with nothing buffered and no LAST seen the output underruns: one
 *     concealed frame fades it out and the player buffers again
 *   - more than max_delay_ms buffered drops the oldest packets down to the
 *     target, so a stalled link that recovers does not keep its delay
 *   - a pts more than 2 s behind the playout point starts a new timeline
 *     (the sender restarted); so does mockingbird_player_flush
 *
 * Lifecycle. start opens the output and returns MOCKINGBIRD_ERR_ALREADY_RUNNING
 * when it runs. pause keeps what is buffered and stops the output; resume
 * starts it again. stop closes the output and drops everything buffered.
 * When the output device changes (headphones, Bluetooth, a new default) the
 * player follows the new route. On iOS a phone call or another app's audio
 * pauses output until the interruption ends, and the route the player used
 * going away (headphones unplugged) pauses it until resume, as iOS apps are
 * expected to; the state in the stats says which. Android audio focus lives
 * in the Flutter plugin, see the platform notes.
 *
 * Threads. Push and flush come from one host thread at a time, read from one
 * thread, and create, start, pause, resume, stop, submit and destroy are
 * serialised by the host and must not overlap destroy. set_volume, set_muted
 * and get_stats are safe from any thread. On a device backend the output
 * runs on the OS audio thread, which never allocates, locks or blocks. The
 * player starts one thread of its own, its lifecycle thread, the first time
 * mockingbird_player_submit is called.
 * ========================================================================== */
typedef struct mockingbird_player mockingbird_player_t;

typedef enum mockingbird_player_state {
    MOCKINGBIRD_PLAYER_STOPPED     = 0,
    MOCKINGBIRD_PLAYER_IDLE        = 1,   /* started, nothing to play */
    MOCKINGBIRD_PLAYER_BUFFERING   = 2,   /* waiting for target_delay_ms of audio */
    MOCKINGBIRD_PLAYER_PLAYING     = 3,
    MOCKINGBIRD_PLAYER_PAUSED      = 4,   /* by pause, or by the route going away */
    MOCKINGBIRD_PLAYER_INTERRUPTED = 5    /* the OS took the output away */
} mockingbird_player_state_t;

typedef struct mockingbird_player_config {
    mockingbird_backend_t backend;           /* AUTO, a device backend, or HOST_PCM */
    uint32_t              sample_rate_hz;    /* 8000, 12000, 16000, 24000 or 48000 */
    uint16_t              channels;          /* 1 or 2 */
    uint32_t              target_delay_ms;   /* 0..2000, default 60 */
    uint32_t              max_delay_ms;      /* target..10000, default 400 */
    uint32_t              conceal_max_ms;    /* 0..1000, default 100 */
    uint32_t              queue_packets;     /* packet slots, 4..4096, default 128 */
    uint32_t              _reserved[4];      /* zeroed by defaults; must be 0 */
} mockingbird_player_config_t;

typedef struct mockingbird_player_stats {
    uint64_t packets_received;               /* accepted by push */
    uint64_t packets_played;
    uint64_t packets_concealed;              /* missing packets replaced by concealment */
    uint64_t packets_dropped;                /* late, duplicate, over max_delay_ms,
                                              * no free slot, or undecodable */
    uint64_t packets_late;                   /* the late and duplicate share of dropped */
    uint64_t underruns;
    uint64_t frames_rendered;                /* frames given to the output, silence too */
    uint32_t buffered_packets;
    uint32_t buffered_ms;
    uint32_t state;                          /* mockingbird_player_state_t */
    uint32_t output_restarts;                /* route changes the output followed */
    uint32_t _reserved[6];                   /* additive growth; always 0 */
} mockingbird_player_stats_t;

/* Defaults: AUTO backend, 16 kHz mono, the delays above. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_config_defaults(mockingbird_player_config_t* out_cfg);

/* Validates every field; on failure *out_player is NULL. Pair with destroy. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_create(const mockingbird_player_config_t* cfg,
                                                               mockingbird_player_t**             out_player);

/* Stops if needed and frees. Safe on NULL. */
MOCKINGBIRD_API void mockingbird_player_destroy(mockingbird_player_t* player);

MOCKINGBIRD_API mockingbird_status_t mockingbird_player_start(mockingbird_player_t* player);
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_pause(mockingbird_player_t* player);
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_resume(mockingbird_player_t* player);
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_stop(mockingbird_player_t* player);

/* Start, pause, resume, stop and close without blocking the caller. Opening
 * or closing a device output can take hundreds of milliseconds; submit queues
 * the call on the player's lifecycle thread and returns at once. That thread
 * runs queued calls one at a time in the order submitted, each exactly as
 * the blocking call of the same name, and then calls done(user, op, status)
 * with that call's result. MOCKINGBIRD_OK means queued, and done is then
 * called exactly once; any other status means nothing was queued. done may
 * be NULL, runs on the lifecycle thread, and must not destroy the player.
 * Packets pushed while a START is queued wait in the player's queue and play
 * once the output runs. destroy first runs everything still queued, calling
 * done for each, and then frees. The blocking calls stay valid; mixed with
 * submitted ones they are ordered by the lifecycle mutex, not by submission. */
typedef enum mockingbird_player_op {
    MOCKINGBIRD_PLAYER_OP_START  = 0,
    MOCKINGBIRD_PLAYER_OP_PAUSE  = 1,
    MOCKINGBIRD_PLAYER_OP_RESUME = 2,
    MOCKINGBIRD_PLAYER_OP_STOP   = 3,
    MOCKINGBIRD_PLAYER_OP_CLOSE  = 4   /* stop if running, then release the
                                        * output device so destroy has
                                        * nothing slow left to do; a later
                                        * START opens it again */
} mockingbird_player_op_t;

MOCKINGBIRD_API mockingbird_status_t mockingbird_player_submit(mockingbird_player_t*   player,
                                                               mockingbird_player_op_t op,
                                                               mockingbird_done_cb     done,
                                                               void*                   user);

/* mockingbird_player_submit reporting through post(port, message) instead
 * of a done callback; see mockingbird_post_cb. post may be NULL. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_submit_port(mockingbird_player_t*   player,
                                                                    mockingbird_player_op_t op,
                                                                    mockingbird_post_cb     post,
                                                                    int64_t                 port);

MOCKINGBIRD_API mockingbird_status_t mockingbird_player_push(mockingbird_player_t* player,
                                                             mockingbird_codec_t   codec,
                                                             const uint8_t*        data,
                                                             uint32_t              size,
                                                             uint64_t              pts_us,
                                                             uint32_t              flags);

/* Drops everything pushed so far and starts a new timeline. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_flush(mockingbird_player_t* player);

/* HOST_PCM only: renders exactly `frames` frames (frames * channels values)
 * into out, silence where there is nothing to play, and advances playout by
 * that much. MOCKINGBIRD_ERR_INVALID_STATE on a device backend,
 * MOCKINGBIRD_ERR_NOT_RUNNING before start. At most 1 s per call. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_read(mockingbird_player_t* player,
                                                             int16_t*              out,
                                                             uint32_t              frames);

/* Linear gain in [0, 1], applied with a short ramp. Muting keeps the volume. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_set_volume(mockingbird_player_t* player, float volume);
MOCKINGBIRD_API mockingbird_status_t mockingbird_player_set_muted(mockingbird_player_t* player, int muted);

MOCKINGBIRD_API mockingbird_status_t mockingbird_player_get_stats(mockingbird_player_t*       player,
                                                                  mockingbird_player_stats_t* out_stats);

/* ============================================================================
 * HOST PCM PUSH  (only when backend == MOCKINGBIRD_BACKEND_HOST_PCM)
 *
 * Lets a host with its own capture path feed PCM directly. Returns
 * MOCKINGBIRD_ERR_INVALID_STATE if the engine was created with a different backend.
 *
 * The samples buffer is borrowed for the duration of the call. The engine
 * copies into its ring before returning. capture_ts_us is the monotonic
 * timestamp of the FIRST sample in the buffer.
 *
 * When the ring is full the samples that do not fit are dropped, the newest
 * ones, and counted in frames_dropped_capture; the call still returns
 * MOCKINGBIRD_OK. A frame_count above pcm_ring_frames is refused with
 * MOCKINGBIRD_ERR_INVALID_ARG. */
MOCKINGBIRD_API mockingbird_status_t mockingbird_push_pcm(mockingbird_engine_t*  engine,
                                        const int16_t*   samples,
                                        uint32_t         frame_count,
                                        uint64_t         capture_ts_us);

/* ============================================================================
 * UTILITIES  (pure, thread-safe, no allocation)
 * ========================================================================== */

/* Human-readable status string. Owned by the library; do not free.
 * Accepts any int so hostile callers can pass out-of-range values without
 * triggering enum-domain UB; returns "MOCKINGBIRD_UNKNOWN" for unrecognised codes. */
MOCKINGBIRD_API const char* mockingbird_status_str(int s);

/* "X.Y.Z" of the linked library at runtime. Owned by the library. */
MOCKINGBIRD_API const char* mockingbird_version_string(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* MOCKINGBIRD_H */
