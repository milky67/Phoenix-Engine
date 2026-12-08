#include "phoenix/engine/Application.hpp"

#include "phoenix/core/Log.hpp"

#include <algorithm>

namespace phx {

Application::~Application() { shutdown(); }

bool Application::initialize(const ApplicationConfig& config) {
    m_config = config;
    m_clock.reset();

    if (!m_config.headless) {
        WindowConfig windowConfig;
        windowConfig.title = m_config.name;
        windowConfig.width = m_config.width;
        windowConfig.height = m_config.height;
        windowConfig.vsync = m_config.vsync;
        if (!m_window.init(windowConfig)) {
            PHX_ERROR("Application", "window initialization failed");
            return false;
        }
    }

    Renderer::Config rendererConfig;
    rendererConfig.appName = m_config.name;
    rendererConfig.width = m_config.width;
    rendererConfig.height = m_config.height;
    rendererConfig.vsync = m_config.vsync;
    rendererConfig.headless = m_config.headless;
    rendererConfig.validation = m_config.validation;
    if (!m_renderer.init(rendererConfig, m_config.headless ? nullptr : &m_window)) {
        PHX_ERROR("Application", "renderer initialization failed: " << m_renderer.lastError());
        return false;
    }

    m_scheduler.setFixedTimestep(m_config.fixedTimestep);
    m_scheduler.addCallback(FramePhase::Update,
                            [this](f32 dt) { onUpdate(dt); });
    m_scheduler.addCallback(FramePhase::FixedUpdate,
                            [this](f32 dt) { onFixedUpdate(dt); });
    m_scheduler.addCallback(FramePhase::Render, [this](f32) { renderFrame(); });

    onInitialize();
    m_initialized = true;
    PHX_INFO("Application", "'" << m_config.name << "' initialized");
    return true;
}

void Application::renderFrame() {
    if (!m_renderer.available()) return;
    if (!m_renderer.beginFrame(m_config.clearColor)) return;
    onRender();
    m_renderer.endFrame();
}

int Application::run() {
    if (!m_initialized) {
        PHX_ERROR("Application", "run() called before initialize()");
        return 1;
    }
    m_clock.reset();
    while (true) {
        if (!m_window.pollEvents()) break;
        m_input = m_window.input();
        if (m_input.resized && !m_config.headless)
            m_renderer.resize(m_input.width, m_input.height);

        f32 delta = m_input.deltaSeconds;
        if (delta <= 0.0f || delta > 0.25f) delta = m_clock.deltaSeconds();
        m_scheduler.tick(delta);

        ++m_frameCount;
        if (m_config.maxFrames > 0 && m_frameCount >= m_config.maxFrames) break;
        if (m_config.headless && m_config.maxFrames == 0) break; // no event source
    }
    PHX_INFO("Application", "finished after " << m_frameCount << " frame(s)");
    return 0;
}

void Application::shutdown() {
    if (!m_initialized && !m_renderer.available()) {
        m_scheduler.clear();
        return;
    }
    onShutdown();
    m_renderer.shutdown();
    m_window.shutdown();
    m_scheduler.clear();
    m_initialized = false;
}

} // namespace phx
