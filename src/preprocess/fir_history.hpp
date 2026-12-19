// The last samples of a stream as one contiguous run, oldest first: each
// sample is stored twice, one length apart, so no read ever wraps. fir_dot is
// the matching product, summed in four lanes a compiler can keep in one
// vector register.
#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace mockingbird {
class FirHistory {
public:
    void configure(size_t length) {
        length_ = length;
        pos_    = 0;
        data_.assign(2 * length, 0.0f);
    }

    void push(float sample) {
        data_[pos_] = data_[pos_ + length_] = sample;
        pos_ = (pos_ + 1 == length_) ? 0 : pos_ + 1;
    }

    const float* oldest_first() const { return data_.data() + pos_; }
    size_t       length() const { return length_; }

    void reset() {
        std::fill(data_.begin(), data_.end(), 0.0f);
        pos_ = 0;
    }

private:
    size_t             length_ = 0;
    size_t             pos_    = 0;
    std::vector<float> data_;
};

inline float fir_dot(const float* a, const float* b, size_t n) {
    std::array<float, 4> lanes{};
    size_t i = 0;
    for (; i + 4 <= n; i += 4) {
        for (size_t j = 0; j < 4; ++j) lanes[j] += a[i + j] * b[i + j];
    }
    float sum = (lanes[0] + lanes[2]) + (lanes[1] + lanes[3]);
    for (; i < n; ++i) sum += a[i] * b[i];
    return sum;
}

}
