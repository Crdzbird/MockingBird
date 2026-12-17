// The coalesced wake that tells a pulling host to drain: a callback, or a
// message to a port. It runs under the mutex, so unregistering waits for a
// wake in flight and none follows.
#pragma once

#include "mockingbird/mockingbird.h"

#include <atomic>
#include <cstdint>
#include <mutex>

namespace mockingbird {
class HostWake {
public:
    void set_callback(mockingbird_wake_cb cb, void* user);
    void set_port(mockingbird_post_cb post, int64_t port);
    void acknowledge() noexcept { pending_.store(false, std::memory_order_release); }
    void signal();

private:
    std::mutex          mu_;
    mockingbird_wake_cb cb_   = nullptr;
    void*               user_ = nullptr;
    mockingbird_post_cb post_ = nullptr;
    int64_t             port_ = 0;
    std::atomic<bool>   pending_{false};
};

}
