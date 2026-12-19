// Sound classification in the detector bank. The worker buffers every frame;
// the inference goes to the slow lane, one at a time, so a device that needs
// longer than the cadence skips inferences instead of queueing them.
#include "worker/detector_bank.hpp"

#include "engine.hpp"
#include "engine_events.hpp"
#include "worker/slow_lane.hpp"
#include "worker/tunables.hpp"

namespace mockingbird {
void DetectorBank::classify(mockingbird_engine* e, SlowLane& lane, const int16_t* frame, uint32_t n,
                            bool quiet, const Tunables& t, uint64_t segment_id, uint64_t now_ts) {
    if (!classifier_ || !t.sound_class_enabled) return;
    FeedHints hints;
    hints.quiet              = quiet;
    hints.cadence_multiplier = t.degrade.cadence_multiplier();
    hints.inhibit            = t.degrade.inhibit();
    hints.busy               = classifying_.load(std::memory_order_acquire);
    const ClassifierStep step = classifier_->feed(frame, n, hints);
    if (step.skipped) e->counters.sound_class_inferences_skipped.fetch_add(1, std::memory_order_relaxed);
    if (!step.due) return;

    classifying_.store(true, std::memory_order_release);
    const float threshold = t.classifier_threshold;
    const bool  queued    = lane.run([this, e, threshold, segment_id, now_ts]() -> SlowLane::Outcome {
        const ClassificationResult r = classifier_->classify();
        classifying_.store(false, std::memory_order_release);
        return [e, r, threshold, segment_id, now_ts] {
            e->counters.sound_class_inferences.fetch_add(1, std::memory_order_relaxed);
            if (!r.ready || r.confidence < threshold || r.class_id < 0) return;
            emit_event(e, make_event(MOCKINGBIRD_EVT_SOUND_CLASS, segment_id, now_ts,
                                     static_cast<uint32_t>(r.class_id), r.confidence));
        };
    });
    if (!queued) classifying_.store(false, std::memory_order_release);
}

}
