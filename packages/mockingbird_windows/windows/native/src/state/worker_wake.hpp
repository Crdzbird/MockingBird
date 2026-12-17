// How the producer wakes the worker: a counter it bumps once enough samples
// are queued, and the worker parks on.
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace mockingbird {
struct WorkerWake {
    std::atomic<uint64_t> count{0};
    std::atomic<size_t>   batch_samples{0};

    void signal() noexcept {
        count.fetch_add(1, std::memory_order_release);
        count.notify_one();
    }
};

}
