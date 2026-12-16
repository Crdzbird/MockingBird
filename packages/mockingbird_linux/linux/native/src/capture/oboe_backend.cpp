// Oboe capture backend lifecycle for Android. Voice processing switches to
// the VOICE_COMMUNICATION input preset, which applies the device's echo
// canceller, gain control and noise suppressor where it has them; a selected
// device is an AudioDeviceInfo id. Each stream holds the callbacks by
// shared_ptr, so Oboe's error thread can never reach a freed Impl, and
// `running` is cleared under the mutex before teardown, so that thread never
// calls into an engine being destroyed.
#include "capture/oboe_backend.hpp"

#ifdef MOCKINGBIRD_HAVE_OBOE

#include "capture/oboe_backend_impl.hpp"

#include <cerrno>
#include <cstdlib>

namespace mockingbird {
OboeBackend::OboeBackend() : impl_(std::make_shared<Impl>()) {}

OboeBackend::~OboeBackend() {
    std::shared_ptr<oboe::AudioStream> s;
    {
        std::lock_guard lk(impl_->mu);
        impl_->running = false;
        s = std::move(impl_->stream);
    }
    if (s) {
        s->stop();
        s->close();
    }
}

void OboeBackend::set_notice_callback(CaptureNoticeCallback cb, void* user) {
    impl_->notice      = cb;
    impl_->notice_user = user;
}

mockingbird_status_t OboeBackend::select_device(const std::string& id) {
    if (impl_->stream != nullptr) return MOCKINGBIRD_ERR_INVALID_STATE;
    if (id.empty()) {
        impl_->device_id = oboe::kUnspecified;
        return MOCKINGBIRD_OK;
    }
    char* end = nullptr;
    errno = 0;
    const long v = std::strtol(id.c_str(), &end, 10);
    if (errno != 0 || end == id.c_str() || *end != '\0' || v <= 0 || v > INT32_MAX) {
        return MOCKINGBIRD_ERR_INVALID_ARG;
    }
    impl_->device_id = static_cast<int32_t>(v);
    return MOCKINGBIRD_OK;
}

uint32_t OboeBackend::voice_processing_active() const {
    return impl_->cfg.voice_processing &
           (MOCKINGBIRD_VOICE_ECHO_CANCEL | MOCKINGBIRD_VOICE_GAIN_CONTROL |
            MOCKINGBIRD_VOICE_NOISE_SUPPRESS);
}

mockingbird_status_t OboeBackend::init(const mockingbird_config_t& cfg, PcmCallback cb, void* user) {
    if (impl_->stream != nullptr) return MOCKINGBIRD_ERR_INVALID_STATE;
    if (cb == nullptr) return MOCKINGBIRD_ERR_INVALID_ARG;
    impl_->cb   = cb;
    impl_->user = user;
    impl_->cfg  = cfg;
    return impl_->open() == oboe::Result::OK ? MOCKINGBIRD_OK : MOCKINGBIRD_ERR_BACKEND;
}

mockingbird_status_t OboeBackend::start() {
    std::lock_guard lk(impl_->mu);
    if (!impl_->stream) return MOCKINGBIRD_ERR_INVALID_STATE;
    if (impl_->running) return MOCKINGBIRD_ERR_ALREADY_RUNNING;
    if (impl_->stream->requestStart() != oboe::Result::OK) return MOCKINGBIRD_ERR_BACKEND;
    impl_->running = true;
    return MOCKINGBIRD_OK;
}

mockingbird_status_t OboeBackend::stop() {
    std::shared_ptr<oboe::AudioStream> s;
    {
        std::lock_guard lk(impl_->mu);
        if (!impl_->running) return MOCKINGBIRD_OK;
        impl_->running = false;
        s = impl_->stream;
    }
    if (s) s->requestStop();
    return MOCKINGBIRD_OK;
}

}

#endif
