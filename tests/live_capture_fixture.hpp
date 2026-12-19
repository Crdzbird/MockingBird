// A capture backend with no device: while the fixture lives, engines capture
// from deliver().
#pragma once

#include "capture/capture_backend.hpp"
#include "mockingbird/mockingbird.h"

#include <cstdint>
#include <memory>

class LiveCapture {
public:
    LiveCapture() { mockingbird::set_backend_factory_override(&make); }
    ~LiveCapture() { mockingbird::set_backend_factory_override(nullptr); }

    static void deliver(const int16_t* samples, uint32_t n, uint64_t ts_us) { cb_(user_, samples, n, ts_us); }

private:
    class Backend final : public mockingbird::CaptureBackend {
    public:
        mockingbird_status_t init(const mockingbird_config_t&, mockingbird::PcmCallback cb, void* user) override {
            cb_   = cb;
            user_ = user;
            return MOCKINGBIRD_OK;
        }
        mockingbird_status_t start() override { return MOCKINGBIRD_OK; }
        mockingbird_status_t stop() override { return MOCKINGBIRD_OK; }
    };

    static std::unique_ptr<mockingbird::CaptureBackend> make(mockingbird_backend_t) {
        return std::make_unique<Backend>();
    }

    static inline mockingbird::PcmCallback cb_   = nullptr;
    static inline void*                    user_ = nullptr;
};
