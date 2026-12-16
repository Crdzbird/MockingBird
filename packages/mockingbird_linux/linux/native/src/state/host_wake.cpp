// Registering replaces whichever kind was set before and re-arms the wake.
#include "state/host_wake.hpp"

#include "host_post.hpp"

namespace mockingbird {
void HostWake::set_callback(mockingbird_wake_cb cb, void* user) {
    std::lock_guard lk(mu_);
    cb_   = cb;
    user_ = user;
    post_ = nullptr;
    port_ = 0;
    acknowledge();
}

void HostWake::set_port(mockingbird_post_cb post, int64_t port) {
    std::lock_guard lk(mu_);
    cb_   = nullptr;
    user_ = nullptr;
    post_ = post;
    port_ = post != nullptr ? port : 0;
    acknowledge();
}

void HostWake::signal() {
    if (pending_.exchange(true, std::memory_order_acq_rel)) return;
    std::lock_guard lk(mu_);
    if (post_ != nullptr) {
        post_null(post_, port_);
        return;
    }
    if (cb_ == nullptr) return;
    try {
        cb_(user_);
    } catch (...) {
    }
}

}
