// The live-tunable copy of the config: mockingbird_update_config writes it
// under the mutex and bumps the generation, which the worker checks each
// frame without a lock.
#pragma once

#include "mockingbird/mockingbird.h"

#include <atomic>
#include <cstdint>
#include <mutex>

namespace mockingbird {
struct LiveTuning {
    std::mutex            mu;
    mockingbird_config_t  cfg{};
    std::atomic<uint64_t> generation{0};
};

}
