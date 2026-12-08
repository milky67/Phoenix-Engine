#pragma once

#include "phoenix/core/Types.hpp"

#include <chrono>

namespace phx {

// Monotonic frame clock. deltaSeconds() returns the time since the previous
// call and is meant to be called exactly once per frame.
class Clock {
public:
    Clock() : m_start(now()), m_last(m_start) {}

    [[nodiscard]] f32 elapsedSeconds() const {
        return std::chrono::duration<f32>(now() - m_start).count();
    }

    [[nodiscard]] u64 elapsedMilliseconds() const {
        return static_cast<u64>(std::chrono::duration_cast<std::chrono::milliseconds>(now() -
                                                                                    m_start)
                                    .count());
    }

    f32 deltaSeconds() {
        const auto current = now();
        const f32 delta = std::chrono::duration<f32>(current - m_last).count();
        m_last = current;
        return delta;
    }

    void reset() {
        m_start = now();
        m_last = m_start;
    }

private:
    static std::chrono::steady_clock::time_point now() {
        return std::chrono::steady_clock::now();
    }
    std::chrono::steady_clock::time_point m_start;
    std::chrono::steady_clock::time_point m_last;
};

} // namespace phx
