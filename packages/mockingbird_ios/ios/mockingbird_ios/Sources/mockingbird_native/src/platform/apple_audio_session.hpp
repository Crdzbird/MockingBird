// One AVAudioSession per process, shared by capture and playback on iOS. Its
// category follows who holds it: Record for capture, Playback for a player,
// PlayAndRecord when both run or voice processing is on. The hint is what
// the holder would like from the hardware, 0 for no wish; capture decides
// the I/O buffer, which playback then shares. A no-op on macOS.
#pragma once

#include "mockingbird/mockingbird.h"

#include <cstdint>

namespace mockingbird {
enum class SessionUse { Capture, VoiceCapture, Playback };

struct SessionHint {
    uint32_t rate_hz   = 0;
    uint32_t buffer_ms = 0;
};

mockingbird_status_t audio_session_acquire(SessionUse use, SessionHint hint);
void audio_session_release(SessionUse use);

}
