// CLOSE stops if needed and releases the device, so the destroy that follows
// has nothing slow left to do.
#include "api/lifecycle_ops.hpp"

#include "capture/capture_backend.hpp"
#include "engine.hpp"
#include "play/player.hpp"

#include <mutex>

namespace mockingbird {
namespace {
mockingbird_status_t stopped(mockingbird_status_t s) {
    return s == MOCKINGBIRD_ERR_NOT_RUNNING ? MOCKINGBIRD_OK : s;
}

mockingbird_status_t close_engine(mockingbird_engine_t* e) {
    const mockingbird_status_t s = stopped(mockingbird_stop(e));
    if (s != MOCKINGBIRD_OK) return s;
    std::lock_guard lk(e->lifecycle_mu);
    if (e->capture_backend && e->capture_backend_used) {
        e->capture_backend      = make_backend(e->cfg.backend);
        e->capture_backend_used = false;
        if (!e->capture_backend) return MOCKINGBIRD_ERR_UNSUPPORTED;
    }
    return MOCKINGBIRD_OK;
}

mockingbird_status_t close_player(mockingbird_player_t* p) {
    const mockingbird_status_t s = stopped(mockingbird_player_stop(p));
    if (s != MOCKINGBIRD_OK) return s;
    std::lock_guard lk(p->lifecycle_mu);
    p->output.reset();
    return MOCKINGBIRD_OK;
}

}

bool is_engine_op(int op) noexcept {
    return op >= MOCKINGBIRD_ENGINE_OP_START && op <= MOCKINGBIRD_ENGINE_OP_CLOSE;
}

bool is_player_op(int op) noexcept {
    return op >= MOCKINGBIRD_PLAYER_OP_START && op <= MOCKINGBIRD_PLAYER_OP_CLOSE;
}

mockingbird_status_t run_engine_op(mockingbird_engine_t* e, uint32_t op) {
    switch (op) {
        case MOCKINGBIRD_ENGINE_OP_START:
            return mockingbird_start(e);
        case MOCKINGBIRD_ENGINE_OP_STOP:
            return mockingbird_stop(e);
        default:
            return close_engine(e);
    }
}

mockingbird_status_t run_player_op(mockingbird_player_t* p, uint32_t op) {
    switch (op) {
        case MOCKINGBIRD_PLAYER_OP_START:
            return mockingbird_player_start(p);
        case MOCKINGBIRD_PLAYER_OP_PAUSE:
            return mockingbird_player_pause(p);
        case MOCKINGBIRD_PLAYER_OP_RESUME:
            return mockingbird_player_resume(p);
        case MOCKINGBIRD_PLAYER_OP_STOP:
            return mockingbird_player_stop(p);
        default:
            return close_player(p);
    }
}

}
