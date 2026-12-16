// miniaudio's capture callbacks: chunks go to the engine, and notifications
// become its interruption and route events.
#include "capture/chunk_timestamp.hpp"
#include "capture/miniaudio_backend_impl.hpp"

namespace mockingbird {
void miniaudio_capture_data(ma_device* device, void*, const void* input, ma_uint32 frame_count) {
    auto* impl = static_cast<MiniaudioBackend::Impl*>(device->pUserData);
    if (impl == nullptr || impl->cb == nullptr || input == nullptr || frame_count == 0) return;
    impl->cb(impl->user, static_cast<const int16_t*>(input), frame_count,
             chunk_start_ts_us(impl->sample_rate, frame_count));
}

void miniaudio_capture_notification(const ma_device_notification* n) {
    auto* impl = static_cast<MiniaudioBackend::Impl*>(n->pDevice->pUserData);
    if (impl == nullptr) return;
    switch (n->type) {
        case ma_device_notification_type_rerouted:
            impl->tell(MOCKINGBIRD_EVT_ROUTE_CHANGED);
            break;
        case ma_device_notification_type_interruption_began:
            impl->tell(MOCKINGBIRD_EVT_CAPTURE_INTERRUPTED);
            break;
        case ma_device_notification_type_interruption_ended:
            impl->tell(MOCKINGBIRD_EVT_CAPTURE_RESUMED);
            break;
        case ma_device_notification_type_stopped:
            if (!impl->stopping.load(std::memory_order_acquire)) {
                impl->tell(MOCKINGBIRD_EVT_CAPTURE_INTERRUPTED);
            }
            break;
        default:
            break;
    }
}

}
