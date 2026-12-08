#pragma once

#include "phoenix/core/Log.hpp"

#include <cstdlib>

namespace phx {

[[noreturn]] inline void assertFailed(const char* expr, const char* message,
                                     const char* file, int line) {
    PHX_FATAL("Assert", expr << " failed at " << file << ':' << line
                             << (message ? (std::string(" - ") + message) : std::string()));
    std::abort();
}

} // namespace phx

#define PHX_ASSERT(cond)                                                       \
    do {                                                                       \
        if (!(cond)) [[unlikely]]                                              \
            ::phx::assertFailed(#cond, nullptr, __FILE__, __LINE__);           \
    } while (0)

#define PHX_ASSERT_MSG(cond, msg)                                               \
    do {                                                                       \
        if (!(cond)) [[unlikely]]                                              \
            ::phx::assertFailed(#cond, msg, __FILE__, __LINE__);               \
    } while (0)

#define PHX_ENSURE(cond)                                                       \
    do {                                                                       \
        if (!(cond)) [[unlikely]]                                              \
            ::phx::assertFailed(#cond, nullptr, __FILE__, __LINE__);           \
    } while (0)
