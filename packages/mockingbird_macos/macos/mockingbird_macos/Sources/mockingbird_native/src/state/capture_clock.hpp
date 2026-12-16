// When audio arrived: the first and newest capture timestamps, and the anchor
// the gap estimate measures from. The capture thread writes, the worker reads.
#pragma once

#include <atomic>
#include <cstdint>

namespace mockingbird {
struct CaptureClock {
    static constexpr uint64_t kUnset = ~uint64_t{0};

    std::atomic<uint64_t> last_us{0};
    std::atomic<uint64_t> first_us{kUnset};
    std::atomic<uint64_t> anchor_us{kUnset};
    std::atomic<uint64_t> anchor_frames{0};

    void restart(uint64_t now_us) noexcept {
        last_us.store(now_us, std::memory_order_release);
        first_us.store(kUnset, std::memory_order_release);
        anchor_us.store(kUnset, std::memory_order_relaxed);
    }
};

}
