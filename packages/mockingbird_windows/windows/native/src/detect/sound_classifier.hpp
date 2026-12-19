// Sound-classifier interface. feed buffers audio and says when an inference
// is due, having put its window aside; classify runs it, on any thread, and
// must return before feed is told the classifier is no longer busy.
#pragma once

#include "mockingbird/mockingbird.h"
#include "detect/classification_result.hpp"
#include "detect/classifier_step.hpp"
#include "detect/feed_hints.hpp"

#include <cstdint>
#include <memory>

namespace mockingbird {
class SoundClassifier {
public:
    virtual ~SoundClassifier() = default;

    virtual mockingbird_status_t init(const mockingbird_config_t& cfg) = 0;

    virtual ClassifierStep feed(const int16_t* frame, uint32_t n, const FeedHints& hints) = 0;

    virtual ClassificationResult classify() = 0;
};

std::unique_ptr<SoundClassifier> make_sound_classifier();

}
