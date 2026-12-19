// The outcome of one sound-classifier inference.
#pragma once

namespace mockingbird {
struct ClassificationResult {
    bool  ready      = false;
    int   class_id   = -1;
    float confidence = 0.0f;
};

}
