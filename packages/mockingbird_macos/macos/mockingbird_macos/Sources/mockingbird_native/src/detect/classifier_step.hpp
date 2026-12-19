// What buffering one frame meant for the classifier: an inference is due, or
// one that was due has been skipped.
#pragma once

namespace mockingbird {
struct ClassifierStep {
    bool due     = false;
    bool skipped = false;
};

}
