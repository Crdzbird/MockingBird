// The resamplers against the plain convolution they implement, fed in uneven
// blocks: history carries over, and no sample is lost, added or moved.
#include "doctest.h"

#include "preprocess/resampler.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {
std::vector<float> noise(size_t n) {
    std::vector<float> out(n);
    uint32_t state = 1;
    for (float& v : out) {
        state = state * 1664525u + 1013904223u;
        v     = static_cast<float>(static_cast<int32_t>(state >> 16) - 32768);
    }
    return out;
}

double at(const std::vector<float>& v, size_t i, size_t back) {
    return back > i ? 0.0 : static_cast<double>(v[i - back]);
}

template <typename Resampler>
std::vector<float> in_uneven_blocks(Resampler& r, const std::vector<float>& in, size_t unit) {
    constexpr std::array<size_t, 4> kBlocks{1, 7, 160, 33};
    std::vector<float> out;
    size_t pos = 0;
    for (size_t k = 0; pos < in.size(); ++k) {
        const size_t n = std::min(kBlocks[k % kBlocks.size()] * unit, in.size() - pos);
        r.process(in.data() + pos, n, out);
        pos += n;
    }
    return out;
}
}

TEST_CASE("Resampler: both directions match a plain convolution, whatever the block size") {
    for (const size_t factor : {size_t{3}, size_t{6}}) {
        CAPTURE(factor);
        const double rate = static_cast<double>(factor);
        const auto   in   = noise(2400 * factor);

        mockingbird::Decimator down;
        down.configure(static_cast<int>(factor));
        const auto low  = mockingbird::design_lowpass((16 * factor) | 1u, 0.5 / rate, 1.0);
        const auto slow = in_uneven_blocks(down, in, factor);
        REQUIRE(slow.size() == in.size() / factor);
        double worst = 0.0;
        for (size_t i = 0; i < slow.size(); ++i) {
            double want = 0.0;
            for (size_t k = 0; k < low.size(); ++k) {
                want += static_cast<double>(low[k]) * at(in, (i + 1) * factor - 1, k);
            }
            worst = std::max(worst, std::fabs(want - static_cast<double>(slow[i])));
        }
        CHECK(worst < 0.05);

        mockingbird::Interpolator up;
        up.configure(static_cast<int>(factor));
        const auto high = mockingbird::design_lowpass(16 * factor, 0.5 / rate, rate);
        const auto fast = in_uneven_blocks(up, in, 1);
        REQUIRE(fast.size() == in.size() * factor);
        worst = 0.0;
        for (size_t i = 0; i < fast.size(); ++i) {
            double want = 0.0;
            for (size_t k = 0; k < 16; ++k) {
                want += static_cast<double>(high[i % factor + factor * k]) * at(in, i / factor, k);
            }
            worst = std::max(worst, std::fabs(want - static_cast<double>(fast[i])));
        }
        CHECK(worst < 0.05);
    }
}
