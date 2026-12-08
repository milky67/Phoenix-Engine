#include "phoenix/core/Scheduler.hpp"

#include <algorithm>

namespace phx {

void Scheduler::addCallback(FramePhase phase, Callback callback, i32 priority) {
    auto& list = m_callbacks[static_cast<usize>(phase)];
    list.push_back({priority, m_nextOrder++, std::move(callback)});
    std::stable_sort(list.begin(), list.end(), [](const Entry& a, const Entry& b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        return a.order < b.order;
    });
}

void Scheduler::run(FramePhase phase, f32 deltaSeconds) {
    // Copy: callbacks may register new callbacks.
    const auto list = m_callbacks[static_cast<usize>(phase)];
    for (const auto& entry : list) {
        if (entry.callback) entry.callback(deltaSeconds);
    }
}

void Scheduler::tick(f32 deltaSeconds) {
    // Clamp to avoid the spiral of death after a long stall.
    const f32 dt = std::min(deltaSeconds, 0.25f);
    m_accumulator += dt;

    run(FramePhase::Input, dt);
    run(FramePhase::Update, dt);
    run(FramePhase::LateUpdate, dt);

    int steps = 0;
    while (m_accumulator >= m_fixedStep && steps < 8) {
        run(FramePhase::FixedUpdate, m_fixedStep);
        m_accumulator -= m_fixedStep;
        ++steps;
    }

    run(FramePhase::Render, dt);
    run(FramePhase::Present, dt);
    ++m_frame;
}

void Scheduler::clear() {
    for (auto& list : m_callbacks) list.clear();
    m_accumulator = 0.0f;
    m_frame = 0;
}

} // namespace phx
