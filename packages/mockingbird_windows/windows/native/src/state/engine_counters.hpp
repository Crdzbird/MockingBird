// The counters and gauges behind mockingbird_get_stats. Each is written by one
// thread with relaxed order and read by any.
#pragma once

#include <atomic>
#include <cstdint>

namespace mockingbird {
struct EngineCounters {
    std::atomic<uint64_t> frames_captured{0};
    std::atomic<uint64_t> frames_dropped_capture{0};
    std::atomic<uint32_t> capture_restarts{0};
    std::atomic<uint32_t> capture_gaps{0};
    std::atomic<uint32_t> capture_gap_ms{0};
    std::atomic<uint32_t> voice_processing_active{0};

    std::atomic<uint64_t> packets_emitted{0};
    std::atomic<uint64_t> packets_dropped{0};
    std::atomic<uint64_t> segments_opened{0};
    std::atomic<uint64_t> segments_closed{0};
    std::atomic<uint64_t> tap_samples_dropped{0};

    std::atomic<float>    input_rms_dbfs{0.0f};
    std::atomic<float>    input_peak_dbfs{0.0f};

    std::atomic<uint32_t> worker_busy_ppm{0};
    std::atomic<uint32_t> worker_max_frame_us{0};
    std::atomic<uint64_t> worker_wakeups{0};
    std::atomic<uint64_t> sound_class_inferences{0};
    std::atomic<uint64_t> sound_class_inferences_skipped{0};
    std::atomic<uint64_t> preproc_frames_skipped{0};
    std::atomic<uint32_t> degradation_level{0};
};

}
