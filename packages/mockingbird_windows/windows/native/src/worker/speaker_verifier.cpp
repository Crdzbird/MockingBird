// The model loads on the first verdict if the host has not loaded it
// already through mockingbird_speaker_embedding; a model that fails to load
// is reported once and verification stays off for the rest of the run.
#include "worker/speaker_verifier.hpp"

#include "engine.hpp"
#include "engine_events.hpp"
#include "worker/slow_lane.hpp"

#include <algorithm>
#include <utility>

namespace mockingbird {
namespace {
struct Verdict {
    mockingbird_status_t status     = MOCKINGBIRD_OK;
    bool                 is_target  = false;
    float                similarity = 0.0f;
};

Verdict compare(mockingbird_engine* e, const std::vector<int16_t>& audio) {
    Verdict v;
    const std::shared_ptr<SpeakerModel> model = e->speaker.loaded(v.status);
    if (!model) return v;
    std::vector<float> target;
    float              threshold = 0.5f;
    {
        std::lock_guard lk(e->speaker.mu);
        target    = e->speaker.target;
        threshold = e->speaker.threshold;
    }
    try {
        const float sim = cosine(model->embed(audio.data(), audio.size()), target);
        v.is_target  = sim >= threshold;
        v.similarity = std::clamp(sim, 0.0f, 1.0f);
    } catch (...) {
        v.status = MOCKINGBIRD_ERR_INTERNAL;
    }
    return v;
}

}

void SpeakerVerifier::on_frame(mockingbird_engine* e, SlowLane& lane, const int16_t* frame, uint32_t n,
                               bool speech_open, uint64_t segment_id, uint64_t now_ts) {
    if (failed_ || !e->speaker.active.load(std::memory_order_acquire)) {
        collecting_ = false;
        return;
    }
    if (speech_open && !collecting_) {
        collecting_ = true;
        decided_    = false;
        segment_id_ = segment_id;
        audio_.clear();
    }
    if (speech_open && !decided_) {
        const size_t take = std::min<size_t>(n, kMaxSamples - audio_.size());
        audio_.insert(audio_.end(), frame, frame + take);
        if (audio_.size() >= kMaxSamples) verdict(e, lane, now_ts);
        return;
    }
    if (speech_open || !collecting_) return;
    collecting_ = false;
    if (!decided_) verdict(e, lane, now_ts);
}

void SpeakerVerifier::verdict(mockingbird_engine* e, SlowLane& lane, uint64_t now_ts) {
    decided_ = true;
    if (audio_.size() < SpeakerModel::kMinSamples) return;
    lane.run([this, e, audio = std::exchange(audio_, {}), id = segment_id_, now_ts]() -> SlowLane::Outcome {
        const Verdict v = compare(e, audio);
        return [this, e, v, id, now_ts] {
            if (failed_) return;
            failed_ = v.status != MOCKINGBIRD_OK;
            if (failed_) {
                emit_backend_error(e, v.status);
                return;
            }
            emit_event(e, make_event(MOCKINGBIRD_EVT_SPEAKER, id, now_ts, v.is_target ? 1u : 0u, v.similarity));
        };
    });
}

}
