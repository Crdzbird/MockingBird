// The callback runs outside the lock, so a host may re-register from it.
#include "state/event_outbox.hpp"

namespace mockingbird {
void EventOutbox::set_callback(mockingbird_event_cb cb, void* user) {
    std::lock_guard lk(cb_mu_);
    cb_   = cb;
    user_ = user;
}

void EventOutbox::push(const mockingbird_event_t& evt) {
    std::lock_guard lk(queue_mu_);
    while (queue_.size() >= kCapacity) queue_.pop_front();
    queue_.push_back(evt);
}

bool EventOutbox::pop(mockingbird_event_t* out) {
    std::lock_guard lk(queue_mu_);
    if (queue_.empty()) return false;
    *out = queue_.front();
    queue_.pop_front();
    return true;
}

void EventOutbox::call_back(const mockingbird_event_t& evt) {
    mockingbird_event_cb cb;
    void*                user;
    {
        std::lock_guard lk(cb_mu_);
        cb   = cb_;
        user = user_;
    }
    if (cb == nullptr) return;
    try {
        cb(&evt, user);
    } catch (...) {
    }
}

}
