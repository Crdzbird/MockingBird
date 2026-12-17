// mockingbird_get_stats: relaxed loads of the worker's counters.
#include "mockingbird/mockingbird.h"
#include "api/guarded.hpp"
#include "engine.hpp"

#include <cstring>

extern "C" {
MOCKINGBIRD_API mockingbird_status_t mockingbird_get_stats(mockingbird_engine_t* e, mockingbird_stats_t* out) {
    if (e == nullptr || out == nullptr) return MOCKINGBIRD_ERR_INVALID_ARG;
    return mockingbird::guarded([&]() -> mockingbird_status_t {
        constexpr auto relaxed = std::memory_order_relaxed;
        out->frames_captured                = e->counters.frames_captured.load(relaxed);
        out->frames_dropped_capture         = e->counters.frames_dropped_capture.load(relaxed);
        out->packets_emitted                = e->counters.packets_emitted.load(relaxed);
        out->packets_dropped                = e->counters.packets_dropped.load(relaxed);
        out->segments_opened                = e->counters.segments_opened.load(relaxed);
        out->segments_closed                = e->counters.segments_closed.load(relaxed);
        out->pcm_ring_fill_frames           = static_cast<uint32_t>(e->pcm_ring.size_relaxed());
        out->packet_queue_fill              = static_cast<uint32_t>(e->packets.ready_size());
        out->input_rms_dbfs                 = e->counters.input_rms_dbfs.load(relaxed);
        out->input_peak_dbfs                = e->counters.input_peak_dbfs.load(relaxed);
        out->tap_samples_dropped            = e->counters.tap_samples_dropped.load(relaxed);
        out->worker_busy_ppm                = e->counters.worker_busy_ppm.load(relaxed);
        out->worker_max_frame_us            = e->counters.worker_max_frame_us.load(relaxed);
        out->worker_wakeups                 = e->counters.worker_wakeups.load(relaxed);
        out->sound_class_inferences         = e->counters.sound_class_inferences.load(relaxed);
        out->sound_class_inferences_skipped = e->counters.sound_class_inferences_skipped.load(relaxed);
        out->preproc_frames_skipped         = e->counters.preproc_frames_skipped.load(relaxed);
        out->degradation_level              = e->counters.degradation_level.load(relaxed);
        out->voice_processing_active        = e->counters.voice_processing_active.load(relaxed);
        out->capture_restarts               = e->counters.capture_restarts.load(relaxed);
        out->capture_gaps                   = e->counters.capture_gaps.load(relaxed);
        out->capture_gap_ms                 = e->counters.capture_gap_ms.load(relaxed);
        std::memset(out->_reserved, 0, sizeof(out->_reserved));
        return MOCKINGBIRD_OK;
    });
}

}
