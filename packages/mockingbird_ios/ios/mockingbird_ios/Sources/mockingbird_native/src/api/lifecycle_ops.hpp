// The blocking lifecycle calls by operation code, as the lifecycle threads
// run them. An unknown code is refused before it is queued.
#pragma once

#include "mockingbird/mockingbird.h"

#include <cstdint>

namespace mockingbird {
bool is_engine_op(int op) noexcept;
bool is_player_op(int op) noexcept;

mockingbird_status_t run_engine_op(mockingbird_engine_t* e, uint32_t op);
mockingbird_status_t run_player_op(mockingbird_player_t* p, uint32_t op);

}
