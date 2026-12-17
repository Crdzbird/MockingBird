// The miniaudio capture device's state, shared by the backend and the
// callbacks miniaudio runs on its own thread.
#pragma once

#include "capture/miniaudio_backend.hpp"
#include "capture/miniaudio_ids.hpp"

#include <atomic>
#include <cstdint>
#include <string>

namespace mockingbird {
struct MiniaudioBackend::Impl {
    ma_context            context{};
    ma_device             device{};
    bool                  context_initialized = false;
    bool                  device_initialized  = false;
    bool                  running             = false;
    std::atomic<bool>     stopping{false};
    PcmCallback           cb          = nullptr;
    void*                 user        = nullptr;
    CaptureNoticeCallback notice      = nullptr;
    void*                 notice_user = nullptr;
    uint32_t              sample_rate = 0;
    std::string           device_id;

    void tell(mockingbird_event_type_t type) {
        if (notice != nullptr) notice(notice_user, type, 0);
    }
};

void miniaudio_capture_data(ma_device* device, void*, const void* input, ma_uint32 frame_count);
void miniaudio_capture_notification(const ma_device_notification* n);

}
