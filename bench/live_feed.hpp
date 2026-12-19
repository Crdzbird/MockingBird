// A capture backend with no device: the benchmark delivers each chunk
// through it, so the engine runs as it does on a live microphone.
#pragma once

#include "capture/capture_backend.hpp"

#include <cstdint>
#include <memory>

namespace bench {
class LiveFeed final : public mockingbird::CaptureBackend {
public:
    static void install() { mockingbird::set_backend_factory_override(&make); }

    static void deliver(const int16_t* samples, uint32_t n, uint64_t ts_us) {
        if (callback_ != nullptr) callback_(user_, samples, n, ts_us);
    }

    mockingbird_status_t init(const mockingbird_config_t&, mockingbird::PcmCallback cb, void* user) override {
        callback_ = cb;
        user_     = user;
        return MOCKINGBIRD_OK;
    }

    mockingbird_status_t start() override { return MOCKINGBIRD_OK; }

    mockingbird_status_t stop() override {
        callback_ = nullptr;
        return MOCKINGBIRD_OK;
    }

private:
    static std::unique_ptr<mockingbird::CaptureBackend> make(mockingbird_backend_t) {
        return std::make_unique<LiveFeed>();
    }

    static inline mockingbird::PcmCallback callback_ = nullptr;
    static inline void*                    user_     = nullptr;
};

}
