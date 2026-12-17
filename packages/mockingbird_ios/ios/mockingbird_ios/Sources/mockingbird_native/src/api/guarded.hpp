// The exception boundary of the C ABI: runs a call's body and turns anything
// it throws into a status code, so no C++ exception reaches the host.
#pragma once

#include "mockingbird/mockingbird.h"

#include <new>

namespace mockingbird {
template <typename Body>
mockingbird_status_t guarded(Body&& body) noexcept {
    try {
        return body();
    } catch (const std::bad_alloc&) {
        return MOCKINGBIRD_ERR_NO_MEMORY;
    } catch (...) {
        return MOCKINGBIRD_ERR_INTERNAL;
    }
}

}
