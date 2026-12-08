#pragma once

#include "phoenix/core/Types.hpp"
#include "phoenix/math/Math.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

namespace phx {

// Platform-independent key codes (values intentionally mirror SDL scancodes
// for the subset we expose).
enum class Key : u16 {
    Unknown = 0,
    A = 4, B = 5, C = 6, D = 7, E = 8, F = 9, G = 10, H = 11, I = 12, J = 13,
    K = 14, L = 15, M = 16, N = 17, O = 18, P = 19, Q = 20, R = 21, S = 22,
    T = 23, U = 24, V = 25, W = 26, X = 27, Y = 28, Z = 29,
    Num1 = 30, Num2 = 31, Num3 = 32, Num4 = 33, Num5 = 34,
    Num6 = 35, Num7 = 36, Num8 = 37, Num9 = 38, Num0 = 39,
    Return = 40, Escape = 41, Backspace = 42, Tab = 43, Space = 44,
    Left = 80, Right = 79, Up = 82, Down = 81,
    Delete = 76, Home = 74, End = 77,
    LeftShift = 224, RightShift = 229, LeftCtrl = 224 + 0, RightCtrl = 228,
    F1 = 58, F2 = 59, F3 = 60, F4 = 61, F5 = 62
};

enum class MouseButton : u8 { Left = 0, Middle = 1, Right = 2 };

struct InputState {
    static constexpr usize kKeyCount = 512;
    bool keys[kKeyCount]{};
    bool keysPressed[kKeyCount]{};  // edge: down this frame
    bool keysReleased[kKeyCount]{}; // edge: up this frame

    Vec2 mousePosition{};
    Vec2 mouseDelta{};
    f32 scrollDelta = 0.0f;
    bool mouseButtons[5]{};
    bool mousePressed[5]{};
    bool mouseReleased[5]{};

    bool quitRequested = false;
    bool resized = false;
    u32 width = 0;
    u32 height = 0;
    f32 deltaSeconds = 0.0f;

    [[nodiscard]] bool keyDown(Key key) const {
        const auto i = static_cast<usize>(key);
        return i < kKeyCount && keys[i];
    }
    [[nodiscard]] bool keyPressed(Key key) const {
        const auto i = static_cast<usize>(key);
        return i < kKeyCount && keysPressed[i];
    }
    [[nodiscard]] bool keyReleased(Key key) const {
        const auto i = static_cast<usize>(key);
        return i < kKeyCount && keysReleased[i];
    }
    [[nodiscard]] bool mouseDown(MouseButton b) const {
        return mouseButtons[static_cast<usize>(b)];
    }
    void newFrame() {
        std::fill(std::begin(keysPressed), std::end(keysPressed), false);
        std::fill(std::begin(keysReleased), std::end(keysReleased), false);
        std::fill(std::begin(mousePressed), std::end(mousePressed), false);
        std::fill(std::begin(mouseReleased), std::end(mouseReleased), false);
        mouseDelta = {};
        scrollDelta = 0.0f;
        resized = false;
    }
};

struct WindowConfig {
    std::string title = "Phoenix Engine";
    u32 width = 1280;
    u32 height = 720;
    bool resizable = true;
    bool vsync = true;
};

// SDL2-backed window. When SDL2 is unavailable this compiles to a no-op
// headless implementation so the engine still builds and runs.
class Window {
public:
    Window() = default;
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool init(const WindowConfig& config);
    void shutdown();

    // Pumps OS events. Returns false once the window should close.
    bool pollEvents();

    [[nodiscard]] const InputState& input() const { return m_input; }
    [[nodiscard]] bool shouldClose() const { return m_input.quitRequested; }
    [[nodiscard]] u32 width() const { return m_input.width; }
    [[nodiscard]] u32 height() const { return m_input.height; }

    // Raw SDL_Window* (or ANativeWindow* on Android), nullptr when unavailable.
    [[nodiscard]] void* nativeHandle() const { return m_window; }

#if defined(__ANDROID__)
    // On Android the native window is owned by the Activity and arrives
    // asynchronously. Call this with the android_app* before init(); the
    // window becomes available after pollEvents() processes APP_CMD_INIT_WINDOW.
    void attachAndroidApp(void* androidApp);
#endif

    // Required instance extensions for a Vulkan surface (SDL_Vulkan_*).
    [[nodiscard]] std::vector<const char*> vulkanExtensions() const;
    bool createVulkanSurface(void* vkInstance, void* outSurface) const;

private:
    void* m_window = nullptr; // SDL_Window*
    InputState m_input;
    u64 m_lastTick = 0;
};

// Maps a platform-independent key to the SDL scancode used internally.
[[nodiscard]] const char* keyName(Key key);

} // namespace phx
