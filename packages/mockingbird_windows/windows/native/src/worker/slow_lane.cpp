// An outcome is queued before the worker is woken, and finish closes the
// thread, which runs what is still queued, before the last collect, so
// stopping loses no result. Work that throws has no outcome.
#include "worker/slow_lane.hpp"

#include "engine.hpp"

#include <chrono>
#include <utility>

namespace mockingbird {
namespace {
bool runs_in_background([[maybe_unused]] const mockingbird_engine* e) {
#ifdef __EMSCRIPTEN__
    return false;
#else
    return e->capture_backend != nullptr;
#endif
}

}

SlowLane::SlowLane(mockingbird_engine* e) : e_(e), background_(runs_in_background(e)) {}

bool SlowLane::run(Work work) {
    if (!background_) {
        if (const Outcome outcome = work()) outcome();
        return true;
    }
    return thread_.post([this, work = std::move(work)] { work_through(work); }) == MOCKINGBIRD_OK;
}

void SlowLane::work_through(const Work& work) noexcept {
    const auto start = std::chrono::steady_clock::now();
    try {
        Outcome         outcome = work();
        std::lock_guard lk(mu_);
        if (outcome) outcomes_.push_back(std::move(outcome));
        ready_.store(true, std::memory_order_release);
    } catch (...) {
    }
    const auto spent = std::chrono::steady_clock::now() - start;
    busy_ns_.fetch_add(
        static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(spent).count()),
        std::memory_order_relaxed);
    e_->worker_wake.signal();
}

void SlowLane::collect() {
    if (!ready_.exchange(false, std::memory_order_acquire)) return;
    std::vector<Outcome> done;
    {
        std::lock_guard lk(mu_);
        done.swap(outcomes_);
    }
    for (const Outcome& outcome : done) outcome();
}

void SlowLane::finish() {
    thread_.close();
    collect();
}

}
