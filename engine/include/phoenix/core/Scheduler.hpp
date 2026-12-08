#pragma once

#include "phoenix/core/Types.hpp"

#include <array>
#include <functional>
#include <vector>

namespace phx {

// Frame phases, executed in this order every tick.
enum class FramePhase : u8 {
    Input = 0,   // poll OS events, update input state
    FixedUpdate, // physics / gameplay at a fixed timestep
    Update,      // gameplay at the variable frame delta
    LateUpdate,  // camera follow, animation evaluation
    Render,      // build and submit draw data
    Present,     // present the frame / swap buffers
    Count
};

// Deterministic phase dispatcher with fixed-timestep accumulation.
class Scheduler {
public:
    using Callback = std::function<void(f32 deltaSeconds)>;

    void addCallback(FramePhase phase, Callback callback, i32 priority = 0);
    void run(FramePhase phase, f32 deltaSeconds);
    void tick(f32 deltaSeconds);

    void setFixedTimestep(f32 step) { m_fixedStep = step > 0.0f ? step : m_fixedStep; }
    [[nodiscard]] f32 fixedTimestep() const { return m_fixedStep; }
    [[nodiscard]] u64 frameCount() const { return m_frame; }
    [[nodiscard]] f32 alpha() const { return m_accumulator / m_fixedStep; }

    void clear();

private:
    struct Entry {
        i32 priority = 0;
        u64 order = 0;
        Callback callback;
    };
    std::array<std::vector<Entry>, static_cast<usize>(FramePhase::Count)> m_callbacks;
    f32 m_accumulator = 0.0f;
    f32 m_fixedStep = 1.0f / 60.0f;
    u64 m_frame = 0;
    u64 m_nextOrder = 0;
};

} // namespace phx
