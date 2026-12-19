// Asks the system to run the calling thread ahead of ordinary work, for the
// worker of a live capture. A system that refuses (Linux without the right to
// lower a nice value) leaves the thread as it was.
#pragma once

namespace mockingbird {
void raise_audio_thread_priority() noexcept;

}
