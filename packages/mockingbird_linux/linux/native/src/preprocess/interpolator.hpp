// Polyphase upsampler by an integer factor. Emits L outputs per input and
// keeps FIR history across calls so block processing is continuous.
#pragma once

#include "preprocess/fir_history.hpp"
#include "preprocess/lowpass_design.hpp"

#include <cstddef>
#include <vector>

namespace mockingbird {
class Interpolator {
public:
    void configure(int factor, size_t taps_per_phase = 16) {
        l_ = factor < 1 ? 1 : static_cast<size_t>(factor);
        if (l_ == 1) return;
        const double rate = static_cast<double>(l_);
        const auto proto = design_lowpass(taps_per_phase * l_, 0.5 / rate, rate);
        phases_.resize(proto.size());
        for (size_t p = 0; p < l_; ++p) {
            for (size_t k = 0; k < taps_per_phase; ++k) {
                phases_[(p + 1) * taps_per_phase - 1 - k] = proto[p + l_ * k];
            }
        }
        history_.configure(taps_per_phase);
    }

    void process(const float* in, size_t n, std::vector<float>& out) {
        if (l_ == 1) {
            out.insert(out.end(), in, in + n);
            return;
        }
        const size_t taps = history_.length();
        for (size_t i = 0; i < n; ++i) {
            history_.push(in[i]);
            for (size_t p = 0; p < l_; ++p) {
                out.push_back(fir_dot(phases_.data() + p * taps, history_.oldest_first(), taps));
            }
        }
    }

    void reset() { history_.reset(); }

private:
    size_t             l_ = 1;
    std::vector<float> phases_;
    FirHistory         history_;
};

}
