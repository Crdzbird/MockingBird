// How the producer wakes the worker: a counter it bumps once enough samples
// are queued, and a semaphore it posts only while the worker is parked.
// Whoever clears parked_ decides: a producer that does posts exactly once, so
// no wake is lost and none is left over.
#pragma once

#include "platform/wake_semaphore.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace mockingbird {
class WorkerWake {
public:
    std::atomic<size_t> batch_samples{0};

    uint64_t count() const noexcept { return count_.load(std::memory_order_acquire); }

    void signal() noexcept {
        count_.fetch_add(1, std::memory_order_seq_cst);
        if (parked_.exchange(false, std::memory_order_seq_cst)) semaphore_.post();
    }

    void park(uint64_t seen) noexcept {
        parked_.store(true, std::memory_order_seq_cst);
        const bool missed = count_.load(std::memory_order_seq_cst) != seen;
        if (missed && parked_.exchange(false, std::memory_order_seq_cst)) return;
        semaphore_.wait();
    }

private:
    std::atomic<uint64_t> count_{0};
    std::atomic<bool>     parked_{false};
    WakeSemaphore         semaphore_;
};

}
