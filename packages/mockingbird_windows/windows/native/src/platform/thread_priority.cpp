// Apple: the user-interactive quality of service, which also keeps the thread
// on a performance core. Android and Linux: the nice value Android gives its
// own audio threads. Windows: the highest priority below time critical.
#include "platform/thread_priority.hpp"

#if defined(__APPLE__)
#include <pthread/qos.h>
#elif defined(__linux__)
#include <sys/resource.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace mockingbird {
void raise_audio_thread_priority() noexcept {
#if defined(__APPLE__)
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#elif defined(__linux__)
    constexpr int kAudioNice = -16;
    setpriority(PRIO_PROCESS, 0, kAudioNice);
#elif defined(_WIN32)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
#endif
}

}
