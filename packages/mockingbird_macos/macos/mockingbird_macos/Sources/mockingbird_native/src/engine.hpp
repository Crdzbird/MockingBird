// The engine behind the opaque mockingbird_engine_t handle: its queues, its
// threads, and the state they share, one struct per concern under state/.
#pragma once

#include "mockingbird/mockingbird.h"
#include "capture/capture_backend.hpp"
#include "detect/keyword_set.hpp"
#include "detect/speaker_state.hpp"
#include "encode/encoder.hpp"
#include "lifecycle_thread.hpp"
#include "packet_pool.hpp"
#include "spsc_ring.hpp"
#include "state/capture_clock.hpp"
#include "state/engine_counters.hpp"
#include "state/event_outbox.hpp"
#include "state/host_wake.hpp"
#include "state/live_tuning.hpp"
#include "state/worker_wake.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace mockingbird {
class Worker;
}

struct mockingbird_engine {
    mockingbird_config_t cfg;
    std::string    neural_vad_model_path_storage;
    std::string    sound_class_model_path_storage;

    mockingbird::SpscRing<int16_t> pcm_ring;
    mockingbird::PacketPool        packets;

    std::unique_ptr<mockingbird::CaptureBackend> capture_backend;
    bool capture_backend_used = false;
    std::string input_device_id;
    mockingbird::KeywordSet keywords;
    mockingbird::SpeakerState speaker;
    std::unique_ptr<mockingbird::Encoder>        encoder;

    std::thread                    worker_thread;
    std::unique_ptr<mockingbird::Worker> inline_worker;
    std::atomic<bool> running{false};
    std::atomic<bool> stop_requested{false};
    std::atomic<bool> worker_fatal{false};
    std::mutex        lifecycle_mu;
    mockingbird::LifecycleThread lifecycle;

    mockingbird::LiveTuning     tuning;
    mockingbird::WorkerWake     worker_wake;
    mockingbird::CaptureClock   capture_clock;
    mockingbird::EngineCounters counters;
    mockingbird::EventOutbox    events;
    mockingbird::HostWake       host_wake;

    uint64_t next_segment_id = 1;

    std::unique_ptr<mockingbird::SpscRing<int16_t>> pcm_tap;

    mockingbird_engine(const mockingbird_config_t& c,
                 size_t                ring_frames,
                 size_t                pool_capacity,
                 size_t                max_payload_bytes);
    ~mockingbird_engine();
};
