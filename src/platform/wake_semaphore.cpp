// Mach on Apple, POSIX on Linux and Android, WaitOnAddress behind the standard
// semaphore on Windows. An interrupted wait is retried.
#include "platform/wake_semaphore.hpp"

#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach/task.h>
#elif !defined(_WIN32)
#include <cerrno>
#endif
#include <system_error>

namespace mockingbird {
#if defined(__APPLE__)

WakeSemaphore::WakeSemaphore() {
    if (semaphore_create(mach_task_self(), &sem_, SYNC_POLICY_FIFO, 0) != KERN_SUCCESS) {
        throw std::system_error(std::make_error_code(std::errc::resource_unavailable_try_again));
    }
}

WakeSemaphore::~WakeSemaphore() { semaphore_destroy(mach_task_self(), sem_); }

void WakeSemaphore::post() noexcept { semaphore_signal(sem_); }

void WakeSemaphore::wait() noexcept {
    while (semaphore_wait(sem_) == KERN_ABORTED) {
    }
}

#elif defined(_WIN32)

WakeSemaphore::WakeSemaphore()  = default;
WakeSemaphore::~WakeSemaphore() = default;

void WakeSemaphore::post() noexcept { sem_.release(); }

void WakeSemaphore::wait() noexcept { sem_.acquire(); }

#else

WakeSemaphore::WakeSemaphore() {
    if (sem_init(&sem_, 0, 0) != 0) {
        throw std::system_error(errno, std::generic_category());
    }
}

WakeSemaphore::~WakeSemaphore() { sem_destroy(&sem_); }

void WakeSemaphore::post() noexcept { sem_post(&sem_); }

void WakeSemaphore::wait() noexcept {
    while (sem_wait(&sem_) != 0 && errno == EINTR) {
    }
}

#endif
}
