// The worker's park: a wake sent at any moment around it is never lost and
// never counted twice.

#include "doctest.h"
#include "state/worker_wake.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <random>
#include <thread>

using mockingbird::WorkerWake;

TEST_CASE("worker wake: a signal before the park returns at once, and leaves nothing behind") {
    WorkerWake wake;
    wake.signal();
    wake.park(0);
    CHECK(wake.count() == 1);

    std::atomic<bool> returned{false};
    std::thread       waiter([&] {
        wake.park(1);
        returned = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    CHECK_FALSE(returned.load());
    wake.signal();
    waiter.join();
    CHECK(returned.load());
}

TEST_CASE("worker wake: every signal is answered, whenever it lands around the park") {
    constexpr uint64_t    kRounds = 20'000;
    WorkerWake            wake;
    std::atomic<uint64_t> answered{0};
    std::thread           waiter([&] {
        for (uint64_t seen = 0; seen < kRounds; seen = wake.count()) {
            answered = seen;
            wake.park(seen);
        }
        answered = kRounds;
    });

    std::minstd_rand rng(7);
    bool             lost = false;
    for (uint64_t i = 1; i <= kRounds && !lost; ++i) {
        const auto idle_until =
            std::chrono::steady_clock::now() + std::chrono::nanoseconds(rng() % 12'000);
        while (std::chrono::steady_clock::now() < idle_until) {
        }
        wake.signal();
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (answered.load() < i && !lost) lost = std::chrono::steady_clock::now() > deadline;
    }
    CHECK_FALSE(lost);
    while (wake.count() < kRounds) wake.signal();
    waiter.join();
}
