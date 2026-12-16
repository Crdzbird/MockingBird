// Queued first, then the wake, then the push callback, so a host that wakes
// always finds the event.
#include "engine_events.hpp"

#include "engine.hpp"

namespace mockingbird {
mockingbird_event_t make_event(mockingbird_event_type_t type, uint64_t segment_id,
                         uint64_t timestamp_us, uint32_t reason_mask,
                         float confidence) {
    mockingbird_event_t evt{};
    evt.type         = type;
    evt.segment_id   = segment_id;
    evt.timestamp_us = timestamp_us;
    evt.reason_mask  = reason_mask;
    evt.confidence   = confidence;
    return evt;
}

void emit_event(mockingbird_engine* e, const mockingbird_event_t& evt) {
    e->events.push(evt);
    e->host_wake.signal();
    e->events.call_back(evt);
}

void emit_backend_error(mockingbird_engine* e, mockingbird_status_t status) {
    emit_event(e, make_event(MOCKINGBIRD_EVT_BACKEND_ERROR, 0,
                             e->capture_clock.last_us.load(std::memory_order_relaxed),
                             static_cast<uint32_t>(status)));
}

}
