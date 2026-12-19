// How often the hardware delivers audio, by capture mode: 5 ms for low
// latency, 60 ms to save power. Otherwise iOS is asked for one engine frame,
// through its audio session, and macOS keeps the device's own 10 ms or so.
// These are wishes: a device that cannot meet one uses the closest it can.
#include "capture/coreaudio_backend.hpp"

#if defined(__APPLE__)

#include "capture/coreaudio_impl.hpp"

#include <algorithm>

#if !TARGET_OS_IPHONE
#include <CoreAudio/AudioHardware.h>
#endif

namespace mockingbird {
namespace {
constexpr uint32_t kLowLatencyMs  = 5;
constexpr uint32_t kPowerSavingMs = 60;

uint32_t wanted_ms(const mockingbird_config_t& cfg, uint32_t normal_ms) {
    switch (cfg.capture_performance) {
        case MOCKINGBIRD_CAPTURE_PERFORMANCE_LOW_LATENCY:
            return kLowLatencyMs;
        case MOCKINGBIRD_CAPTURE_PERFORMANCE_POWER_SAVING:
            return kPowerSavingMs;
        default:
            return normal_ms;
    }
}

}

SessionHint coreaudio_session_hint(const mockingbird_config_t& cfg) {
    return SessionHint{cfg.sample_rate_hz, wanted_ms(cfg, cfg.frame_ms)};
}

#if TARGET_OS_IPHONE
void coreaudio_size_buffer(AudioComponentInstance, const mockingbird_config_t&) {}
#else
void coreaudio_size_buffer(AudioComponentInstance unit, const mockingbird_config_t& cfg) {
    constexpr UInt32 kMaxFrames = 4096;
    const uint32_t   ms         = wanted_ms(cfg, 0);
    AudioDeviceID    device     = kAudioObjectUnknown;
    UInt32           size       = sizeof(device);
    if (ms == 0 || AudioUnitGetProperty(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global,
                                        kCoreAudioOutputBus, &device, &size) != noErr) {
        return;
    }
    const AudioObjectPropertyAddress rate_of = {kAudioDevicePropertyNominalSampleRate,
                                                kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    Float64 rate = 0;
    size         = sizeof(rate);
    if (AudioObjectGetPropertyData(device, &rate_of, 0, nullptr, &size, &rate) != noErr) return;
    const UInt32 frames = std::min(static_cast<UInt32>(rate * ms / 1000.0), kMaxFrames);
    AudioUnitSetProperty(unit, kAudioDevicePropertyBufferFrameSize, kAudioUnitScope_Global, kCoreAudioOutputBus,
                         &frames, sizeof(frames));
}
#endif

}

#endif
