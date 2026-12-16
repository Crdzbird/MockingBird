// mockingbird_submit and mockingbird_player_submit: the blocking lifecycle
// calls run on the engine's or the player's own lifecycle thread, in order,
// with the result reported through the caller's done callback, or posted
// to the caller's port.
#include "mockingbird/mockingbird.h"
#include "api/guarded.hpp"
#include "api/lifecycle_ops.hpp"
#include "config_validation.hpp"
#include "engine.hpp"
#include "host_post.hpp"
#include "play/player.hpp"

namespace {
template <typename Target, typename Run, typename Report>
mockingbird_status_t queue(Target* target, uint32_t op, Run run, Report report) {
    return target->lifecycle.post([target, op, run, report] {
        report(op, static_cast<int32_t>(mockingbird::guarded([&] { return run(target, op); })));
    });
}

auto call(mockingbird_done_cb done, void* user) {
    return [done, user](uint32_t op, int32_t status) {
        if (done != nullptr) done(user, op, status);
    };
}

auto post_to(mockingbird_post_cb post, int64_t port) {
    return [post, port](uint32_t op, int32_t status) { mockingbird::post_done(post, port, op, status); };
}

template <typename Report>
mockingbird_status_t queue_engine(mockingbird_engine_t* e, mockingbird_engine_op_t op, Report report) {
    const int kind = mockingbird::enum_as_int(op);
    if (e == nullptr || !mockingbird::is_engine_op(kind)) return MOCKINGBIRD_ERR_INVALID_ARG;
    return queue(e, static_cast<uint32_t>(kind), &mockingbird::run_engine_op, report);
}

template <typename Report>
mockingbird_status_t queue_player(mockingbird_player_t* p, mockingbird_player_op_t op, Report report) {
    const int kind = mockingbird::enum_as_int(op);
    if (p == nullptr || !mockingbird::is_player_op(kind)) return MOCKINGBIRD_ERR_INVALID_ARG;
    return queue(p, static_cast<uint32_t>(kind), &mockingbird::run_player_op, report);
}

}

extern "C" {
MOCKINGBIRD_API mockingbird_status_t mockingbird_submit(mockingbird_engine_t* e, mockingbird_engine_op_t op,
                                                        mockingbird_done_cb done, void* user) {
    return queue_engine(e, op, call(done, user));
}

MOCKINGBIRD_API mockingbird_status_t mockingbird_submit_port(mockingbird_engine_t* e, mockingbird_engine_op_t op,
                                                             mockingbird_post_cb post, int64_t port) {
    return queue_engine(e, op, post_to(post, port));
}

MOCKINGBIRD_API mockingbird_status_t mockingbird_player_submit(mockingbird_player_t* p, mockingbird_player_op_t op,
                                                               mockingbird_done_cb done, void* user) {
    return queue_player(p, op, call(done, user));
}

MOCKINGBIRD_API mockingbird_status_t mockingbird_player_submit_port(mockingbird_player_t* p,
                                                                    mockingbird_player_op_t op,
                                                                    mockingbird_post_cb post, int64_t port) {
    return queue_player(p, op, post_to(post, port));
}

}
