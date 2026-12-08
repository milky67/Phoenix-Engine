#pragma once

#include "phoenix/core/Scheduler.hpp"
#include "phoenix/core/Time.hpp"
#include "phoenix/platform/Window.hpp"
#include "phoenix/renderer/Renderer.hpp"
#include "phoenix/scene/Scene.hpp"

#include <string>

namespace phx {

struct ApplicationConfig {
    std::string name = "Phoenix Application";
    u32 width = 1280;
    u32 height = 720;
    bool vsync = true;
    bool headless = false;
    bool validation = false;
    f32 fixedTimestep = 1.0f / 60.0f;
    u32 maxFrames = 0; // 0 = run until the window closes
    Vec4 clearColor{0.055f, 0.06f, 0.08f, 1.0f};
};

// Engine application facade: owns the window, renderer, scene, scheduler and
// clock, and drives the frame phases. Subclass and override the hooks.
class Application {
public:
    Application() = default;
    virtual ~Application();

    bool initialize(const ApplicationConfig& config);
    int run();
    void shutdown();

    [[nodiscard]] const ApplicationConfig& config() const { return m_config; }
    [[nodiscard]] Scene& scene() { return m_scene; }
    [[nodiscard]] Window& window() { return m_window; }
    [[nodiscard]] Renderer& renderer() { return m_renderer; }
    [[nodiscard]] Scheduler& scheduler() { return m_scheduler; }
    [[nodiscard]] const InputState& input() const { return m_input; }
    [[nodiscard]] u32 frameCount() const { return m_frameCount; }
    [[nodiscard]] f32 elapsedSeconds() const { return m_clock.elapsedSeconds(); }

protected:
    virtual void onInitialize() {}
    virtual void onUpdate(f32 deltaSeconds) { (void)deltaSeconds; }
    virtual void onFixedUpdate(f32 fixedDeltaSeconds) { (void)fixedDeltaSeconds; }
    virtual void onRender() {}
    virtual void onShutdown() {}

private:
    void renderFrame();

    ApplicationConfig m_config;
    Window m_window;
    Renderer m_renderer;
    Scene m_scene;
    Scheduler m_scheduler;
    Clock m_clock;
    InputState m_input;
    u32 m_frameCount = 0;
    bool m_initialized = false;
};

} // namespace phx
