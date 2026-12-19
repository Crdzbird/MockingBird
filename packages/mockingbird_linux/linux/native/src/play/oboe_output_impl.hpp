// The Oboe output's stream and callbacks: a low-latency int16 output stream
// with Oboe's resampler, so the player's rate plays on any device rate. Its
// buffer starts at two bursts and Oboe's tuner grows it when one underruns. A
// stream that disconnects (headphones, Bluetooth, USB) is reopened on the new
// route from Oboe's error callback, where Oboe allows it. So is a stream that
// refuses to start: after a quick stop Android can go on reporting it as
// running, and refuses it from then on. Each stream holds
// the callbacks by shared_ptr, so Oboe's error thread, which keeps its stream
// alive, can never reach a freed Impl; `running` is cleared under the mutex
// before teardown, so that thread never calls into a player being destroyed.
#pragma once

#include "play/oboe_output.hpp"

#ifdef MOCKINGBIRD_HAVE_OBOE

#include <oboe/Oboe.h>

#include <memory>
#include <mutex>

namespace mockingbird {
struct OboeOutput::Impl : public oboe::AudioStreamDataCallback,
                          public oboe::AudioStreamErrorCallback,
                          public std::enable_shared_from_this<OboeOutput::Impl> {
    std::shared_ptr<oboe::AudioStream> stream;
    std::unique_ptr<oboe::LatencyTuner> tuner;
    OutputFormat                       fmt{};
    RenderCallback                     cb          = nullptr;
    void*                              user        = nullptr;
    OutputNoticeCallback               notice      = nullptr;
    void*                              notice_user = nullptr;
    bool                               running     = false;
    std::mutex                         mu;

    void tell(OutputNotice n) const {
        if (notice != nullptr) notice(notice_user, n);
    }

    oboe::Result open() {
        oboe::AudioStreamBuilder b;
        b.setDirection(oboe::Direction::Output);
        b.setPerformanceMode(oboe::PerformanceMode::LowLatency);
        b.setSharingMode(oboe::SharingMode::Shared);
        b.setFormat(oboe::AudioFormat::I16);
        b.setChannelCount(static_cast<int>(fmt.channels));
        b.setSampleRate(static_cast<int32_t>(fmt.sample_rate_hz));
        b.setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium);
        b.setUsage(oboe::Usage::Media);
        b.setContentType(oboe::ContentType::Speech);
        const std::shared_ptr<Impl> self = shared_from_this();
        b.setDataCallback(self);
        b.setErrorCallback(self);
        const oboe::Result opened = b.openStream(stream);
        if (opened == oboe::Result::OK) tuner = std::make_unique<oboe::LatencyTuner>(*stream);
        return opened;
    }

    oboe::Result begin() {
        if (stream && stream->getState() != oboe::StreamState::Closed) {
            if (stream->requestStart() == oboe::Result::OK) return oboe::Result::OK;
            stream->close();
        }
        const oboe::Result opened = open();
        return opened == oboe::Result::OK ? stream->requestStart() : opened;
    }

    oboe::DataCallbackResult onAudioReady(oboe::AudioStream*, void* audioData, int32_t numFrames) override {
        if (audioData != nullptr && numFrames > 0) {
            cb(user, static_cast<int16_t*>(audioData), static_cast<uint32_t>(numFrames));
        }
        if (tuner) tuner->tune();
        return oboe::DataCallbackResult::Continue;
    }

    void onErrorAfterClose(oboe::AudioStream*, oboe::Result error) override {
        std::lock_guard lk(mu);
        if (!running) return;
        if (error == oboe::Result::ErrorDisconnected && begin() == oboe::Result::OK) {
            tell(OutputNotice::RouteChanged);
            return;
        }
        running = false;
        tell(OutputNotice::Interrupted);
    }
};

}

#endif
