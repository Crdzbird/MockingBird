// FIR downsampler by an integer factor. Consumes M inputs per output; the
// input block length must be a multiple of M.
#pragma once

#include "preprocess/fir_history.hpp"
#include "preprocess/lowpass_design.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace mockingbird {
class Decimator {
public:
    void configure(int factor, size_t taps_per_phase = 16) {
        m_     = factor < 1 ? 1 : factor;
        phase_ = 0;
        if (m_ == 1) return;
        const size_t taps = (taps_per_phase * static_cast<size_t>(m_)) | 1u;
        proto_ = design_lowpass(taps, 0.5 / static_cast<double>(m_), 1.0);
        std::reverse(proto_.begin(), proto_.end());
        history_.configure(taps);
    }

    void process(const float* in, size_t n, std::vector<float>& out) {
        if (m_ == 1) {
            out.insert(out.end(), in, in + n);
            return;
        }
        for (size_t i = 0; i < n; ++i) {
            history_.push(in[i]);
            if (++phase_ != m_) continue;
            phase_ = 0;
            out.push_back(fir_dot(proto_.data(), history_.oldest_first(), proto_.size()));
        }
    }

    void reset() {
        history_.reset();
        phase_ = 0;
    }

private:
    int                m_     = 1;
    int                phase_ = 0;
    std::vector<float> proto_;
    FirHistory         history_;
};

}
