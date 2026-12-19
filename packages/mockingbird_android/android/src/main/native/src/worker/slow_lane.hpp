// Where the worker sends work too slow for its frame loop: YAMNet and speaker
// verification. For live capture the work runs on a second thread and its
// outcome comes back to the worker, so packets never wait behind a model and
// events still leave from one thread. For pushed PCM, and without threads,
// both run at once, so the output never depends on timing.
#pragma once

#include "serial_thread.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <vector>

struct mockingbird_engine;

namespace mockingbird {
class SlowLane {
public:
    using Outcome = std::function<void()>;
    using Work    = std::function<Outcome()>;

    explicit SlowLane(mockingbird_engine* e);

    bool run(Work work);

    void collect();

    void finish();

    uint64_t take_busy_ns() noexcept { return busy_ns_.exchange(0, std::memory_order_relaxed); }

private:
    void work_through(const Work& work) noexcept;

    mockingbird_engine*   e_;
    bool                  background_;
    std::atomic<uint64_t> busy_ns_{0};
    std::atomic<bool>     ready_{false};
    std::mutex            mu_;
    std::vector<Outcome>  outcomes_;
    SerialThread          thread_;
};

}
