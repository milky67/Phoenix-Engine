#include "phoenix/platform/Window.hpp"

#include "phoenix/core/Log.hpp"

#include <algorithm>

#if PHX_HAS_SDL2
#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
#endif

namespace phx {

Window::~Window() { shutdown(); }

bool Window::init(const WindowConfig& config) {
#if PHX_HAS_SDL2
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        PHX_ERROR("Window", "SDL_Init failed: " << SDL_GetError());
        return false;
    }
    Uint32 flags = SDL_WINDOW_VULKAN;
    if (config.resizable) flags |= SDL_WINDOW_RESIZABLE;
    if (!config.title.empty()) flags |= SDL_WINDOW_ALLOW_HIGHDPI;

    m_window = SDL_CreateWindow(config.title.c_str(),
                               SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               static_cast<int>(config.width), static_cast<int>(config.height),
                               flags);
    if (!m_window) {
        PHX_ERROR("Window", "SDL_CreateWindow failed: " << SDL_GetError());
        return false;
    }
    m_input.width = config.width;
    m_input.height = config.height;
    m_lastTick = SDL_GetPerformanceCounter();
    PHX_INFO("Window", "created " << config.width << 'x' << config.height << " '" << config.title
                                  << "'");
    return true;
#else
    (void)config;
    PHX_WARN("Window", "SDL2 not available - running headless");
    m_input.width = 1280;
    m_input.height = 720;
    return true;
#endif
}

void Window::shutdown() {
#if PHX_HAS_SDL2
    if (m_window) {
        SDL_DestroyWindow(static_cast<SDL_Window*>(m_window));
        m_window = nullptr;
    }
#endif
    m_window = nullptr;
}

bool Window::pollEvents() {
#if PHX_HAS_SDL2
    m_input.newFrame();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT: m_input.quitRequested = true; break;
            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_RESIZED ||
                    event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    m_input.width = static_cast<u32>(event.window.data1);
                    m_input.height = static_cast<u32>(event.window.data2);
                    m_input.resized = true;
                }
                if (event.window.event == SDL_WINDOWEVENT_CLOSE) m_input.quitRequested = true;
                break;
            case SDL_KEYDOWN:
                if (!event.key.repeat) {
                    const auto sc = static_cast<usize>(event.key.keysym.scancode);
                    if (sc < InputState::kKeyCount) {
                        m_input.keys[sc] = true;
                        m_input.keysPressed[sc] = true;
                    }
                }
                break;
            case SDL_KEYUP: {
                const auto sc = static_cast<usize>(event.key.keysym.scancode);
                if (sc < InputState::kKeyCount) {
                    m_input.keys[sc] = false;
                    m_input.keysReleased[sc] = true;
                }
                break;
            }
            case SDL_MOUSEMOTION: {
                const Vec2 previous = m_input.mousePosition;
                m_input.mousePosition = {static_cast<f32>(event.motion.x),
                                         static_cast<f32>(event.motion.y)};
                m_input.mouseDelta += m_input.mousePosition - previous;
                break;
            }
            case SDL_MOUSEBUTTONDOWN:
                if (event.button.button < 6) {
                    m_input.mouseButtons[event.button.button - 1] = true;
                    m_input.mousePressed[event.button.button - 1] = true;
                }
                break;
            case SDL_MOUSEBUTTONUP:
                if (event.button.button < 6) {
                    m_input.mouseButtons[event.button.button - 1] = false;
                    m_input.mouseReleased[event.button.button - 1] = true;
                }
                break;
            case SDL_MOUSEWHEEL: m_input.scrollDelta += static_cast<f32>(event.wheel.y); break;
            default: break;
        }
    }
    const u64 now = SDL_GetPerformanceCounter();
    const u64 freq = SDL_GetPerformanceFrequency();
    if (freq > 0 && now > m_lastTick) {
        m_input.deltaSeconds = static_cast<f32>(now - m_lastTick) / static_cast<f32>(freq);
        m_lastTick = now;
    }
    return !m_input.quitRequested;
#else
    m_input.newFrame();
    m_input.deltaSeconds = 1.0f / 60.0f;
    return !m_input.quitRequested;
#endif
}

std::vector<const char*> Window::vulkanExtensions() const {
    std::vector<const char*> extensions;
#if PHX_HAS_SDL2 && defined(SDL_WINDOW_VULKAN)
    if (m_window) {
        unsigned count = 0;
        if (SDL_Vulkan_GetInstanceExtensions(static_cast<SDL_Window*>(m_window), &count, nullptr)) {
            extensions.resize(count);
            SDL_Vulkan_GetInstanceExtensions(static_cast<SDL_Window*>(m_window), &count,
                                             extensions.data());
        }
    }
#endif
    return extensions;
}

bool Window::createVulkanSurface(void* vkInstance, void* outSurface) const {
#if PHX_HAS_SDL2 && defined(SDL_WINDOW_VULKAN)
    if (!m_window || !vkInstance || !outSurface) return false;
    return SDL_Vulkan_CreateSurface(static_cast<SDL_Window*>(m_window),
                                   static_cast<VkInstance>(vkInstance), nullptr,
                                   static_cast<VkSurfaceKHR*>(outSurface)) == SDL_TRUE;
#else
    (void)vkInstance;
    (void)outSurface;
    return false;
#endif
}

const char* keyName(Key key) {
    switch (key) {
        case Key::A: return "A";
        case Key::W: return "W";
        case Key::S: return "S";
        case Key::D: return "D";
        case Key::Q: return "Q";
        case Key::E: return "E";
        case Key::Escape: return "Escape";
        case Key::Space: return "Space";
        case Key::LeftShift: return "Shift";
        case Key::F: return "F";
        case Key::G: return "G";
        case Key::R: return "R";
        case Key::Delete: return "Delete";
        case Key::Tab: return "Tab";
        default: return "Key";
    }
}

} // namespace phx
