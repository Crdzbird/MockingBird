// A semaphore an audio thread may post: no lock, no allocation. It is the
// platform's own, because std::atomic::wait and std::counting_semaphore can
// lose a wakeup in libc++ (llvm.org/PR109290).
#pragma once

#if defined(__APPLE__)
#include <mach/semaphore.h>
#elif defined(_WIN32)
#include <semaphore>
#else
#include <semaphore.h>
#endif

namespace mockingbird {
class WakeSemaphore {
public:
    WakeSemaphore();
    ~WakeSemaphore();
    WakeSemaphore(const WakeSemaphore&)            = delete;
    WakeSemaphore& operator=(const WakeSemaphore&) = delete;

    void post() noexcept;

    void wait() noexcept;

private:
#if defined(__APPLE__)
    semaphore_t sem_ = 0;
#elif defined(_WIN32)
    std::binary_semaphore sem_{0};
#else
    sem_t sem_{};
#endif
};

}
