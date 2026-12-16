// The Oboe input stream and its callbacks. The performance mode follows
// capture_performance: by default PerformanceMode::None, because LowLatency
// input shares the MMAP path with the camera pipeline on phones like the
// Pixel 7 Pro, where the audio DSP then stalls ("VERY LATE! Force window
// jump") and most of the audio never arrives. A disconnected stream (a
// headset plugged or unplugged, a USB microphone removed) is reopened on the
// new route from Oboe's error callback, which is where Oboe allows it.
#pragma once

#include "capture/oboe_backend.hpp"

#ifdef MOCKINGBIRD_HAVE_OBOE

#include "capture/chunk_timestamp.hpp"

#include <oboe/Oboe.h>

#include <cstdint>
#include <memory>
#include <mutex>

namespace mockingbird {
inline oboe::PerformanceMode performance_mode(mockingbird_capture_performance_t p) {
    switch (p) {
        case MOCKINGBIRD_CAPTURE_PERFORMANCE_LOW_LATENCY:
            return oboe::PerformanceMode::LowLatency;
        case MOCKINGBIRD_CAPTURE_PERFORMANCE_POWER_SAVING:
            return oboe::PerformanceMode::PowerSaving;
        default:
            return oboe::PerformanceMode::None;
    }
}

struct OboeBackend::Impl : public oboe::AudioStreamDataCallback,
                           public oboe::AudioStreamErrorCallback,
                           public std::enable_shared_from_this<OboeBackend::Impl> {
    std::shared_ptr<oboe::AudioStream> stream;
    PcmCallback                        cb          = nullptr;
    void*                              user        = nullptr;
    CaptureNoticeCallback              notice      = nullptr;
    void*                              notice_user = nullptr;
    mockingbird_config_t               cfg{};
    int32_t                            device_id   = oboe::kUnspecified;
    bool                               running     = false;
    std::mutex                         mu;

    void tell(mockingbird_event_type_t type) {
        if (notice != nullptr) notice(notice_user, type, 0);
    }

    oboe::Result open() {
        oboe::AudioStreamBuilder b;
        b.setDirection(oboe::Direction::Input);
        b.setPerformanceMode(performance_mode(cfg.capture_performance));
        b.setSharingMode(oboe::SharingMode::Shared);
        b.setFormat(oboe::AudioFormat::I16);
        b.setChannelCount(static_cast<int>(cfg.channels));
        b.setSampleRate(static_cast<int32_t>(cfg.sample_rate_hz));
        b.setFramesPerDataCallback(static_cast<int32_t>((cfg.sample_rate_hz / 1000u) * cfg.frame_ms));
        const std::shared_ptr<Impl> self = shared_from_this();
        b.setDataCallback(self);
        b.setErrorCallback(self);
        b.setDeviceId(device_id);
        b.setInputPreset(cfg.voice_processing != 0 ? oboe::InputPreset::VoiceCommunication
                                                   : oboe::InputPreset::VoiceRecognition);
        return b.openStream(stream);
    }

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream*, void* audioData,
                                          int32_t numFrames) override {
        if (cb != nullptr && audioData != nullptr && numFrames > 0) {
            const auto frames = static_cast<uint32_t>(numFrames);
            cb(user, static_cast<const int16_t*>(audioData), frames,
               chunk_start_ts_us(cfg.sample_rate_hz, frames));
        }
        return oboe::DataCallbackResult::Continue;
    }

    void onErrorAfterClose(oboe::AudioStream*, oboe::Result error) override {
        std::lock_guard lk(mu);
        if (!running) return;
        if (error == oboe::Result::ErrorDisconnected && open() == oboe::Result::OK &&
            stream->requestStart() == oboe::Result::OK) {
            tell(MOCKINGBIRD_EVT_ROUTE_CHANGED);
            return;
        }
        running = false;
        tell(MOCKINGBIRD_EVT_CAPTURE_INTERRUPTED);
    }
};

}

#endif
