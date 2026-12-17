// Events on their way to the host: the bounded pull queue and the optional
// push callback. A push-only host never drains the queue, so it is capped
// and drops the oldest, the same policy as the packet queue.
#pragma once

#include "mockingbird/mockingbird.h"

#include <cstddef>
#include <deque>
#include <mutex>

namespace mockingbird {
class EventOutbox {
public:
    static constexpr size_t kCapacity = 1024;

    void set_callback(mockingbird_event_cb cb, void* user);
    void push(const mockingbird_event_t& evt);
    void call_back(const mockingbird_event_t& evt);
    bool pop(mockingbird_event_t* out);

private:
    std::mutex                      queue_mu_;
    std::deque<mockingbird_event_t> queue_;
    std::mutex                      cb_mu_;
    mockingbird_event_cb            cb_   = nullptr;
    void*                           user_ = nullptr;
};

}
