// Android implementation of the Window abstraction using NativeActivity +
// android_native_app_glue. The Vulkan surface is created with
// VK_KHR_android_surface from the ANativeWindow owned by the Activity.
//
// Touch input is mapped onto the engine's mouse-like InputState:
//   one finger drag -> mouse move (orbit in the editor)
//   tap             -> left click (select)
//   two finger pinch-> scroll (zoom)
//   back key        -> quit

#include "phoenix/platform/Window.hpp"

#include "phoenix/core/Log.hpp"

#include <android/input.h>
#include <android/native_window.h>
#include <android_native_app_glue.h>

#define VK_USE_PLATFORM_ANDROID_KHR
#include <vulkan/vulkan.h>

#include <chrono>
#include <cmath>
#include <vector>

namespace phx {
namespace {

struct TouchState {
    bool active = false;
    Vec2 position{};
    f32 pinchDistance = 0.0f;
};

struct AndroidState {
    android_app* app = nullptr;
    ANativeWindow* window = nullptr;
    u32 width = 1280;
    u32 height = 720;
    bool resized = false;
    bool pendingQuit = false;

    TouchState touch;
    Vec2 pendingDelta{};
    f32 pendingScroll = 0.0f;
    bool mousePressed = false;
    bool mouseReleased = false;

    bool keys[InputState::kKeyCount]{};
    std::vector<usize> pressedKeys;
    std::vector<usize> releasedKeys;

    std::chrono::steady_clock::time_point lastTick = std::chrono::steady_clock::now();
};

AndroidState& androidState() {
    static AndroidState state;
    return state;
}

u16 mapAndroidKey(i32 keycode) {
    // Android key codes -> engine Key (which mirrors SDL scancodes).
    switch (keycode) {
        case AKEYCODE_A: return static_cast<u16>(Key::A);
        case AKEYCODE_B: return static_cast<u16>(Key::B);
        case AKEYCODE_C: return static_cast<u16>(Key::C);
        case AKEYCODE_D: return static_cast<u16>(Key::D);
        case AKEYCODE_E: return static_cast<u16>(Key::E);
        case AKEYCODE_F: return static_cast<u16>(Key::F);
        case AKEYCODE_G: return static_cast<u16>(Key::G);
        case AKEYCODE_H: return static_cast<u16>(Key::H);
        case AKEYCODE_I: return static_cast<u16>(Key::I);
        case AKEYCODE_J: return static_cast<u16>(Key::J);
        case AKEYCODE_K: return static_cast<u16>(Key::K);
        case AKEYCODE_L: return static_cast<u16>(Key::L);
        case AKEYCODE_M: return static_cast<u16>(Key::M);
        case AKEYCODE_N: return static_cast<u16>(Key::N);
        case AKEYCODE_O: return static_cast<u16>(Key::O);
        case AKEYCODE_P: return static_cast<u16>(Key::P);
        case AKEYCODE_Q: return static_cast<u16>(Key::Q);
        case AKEYCODE_R: return static_cast<u16>(Key::R);
        case AKEYCODE_S: return static_cast<u16>(Key::S);
        case AKEYCODE_T: return static_cast<u16>(Key::T);
        case AKEYCODE_U: return static_cast<u16>(Key::U);
        case AKEYCODE_V: return static_cast<u16>(Key::V);
        case AKEYCODE_W: return static_cast<u16>(Key::W);
        case AKEYCODE_X: return static_cast<u16>(Key::X);
        case AKEYCODE_Y: return static_cast<u16>(Key::Y);
        case AKEYCODE_Z: return static_cast<u16>(Key::Z);
        case AKEYCODE_ESCAPE: return static_cast<u16>(Key::Escape);
        case AKEYCODE_DEL: return static_cast<u16>(Key::Delete);
        case AKEYCODE_SPACE: return static_cast<u16>(Key::Space);
        case AKEYCODE_SHIFT_LEFT: return static_cast<u16>(Key::LeftShift);
        case AKEYCODE_DPAD_UP: return static_cast<u16>(Key::Up);
        case AKEYCODE_DPAD_DOWN: return static_cast<u16>(Key::Down);
        case AKEYCODE_DPAD_LEFT: return static_cast<u16>(Key::Left);
        case AKEYCODE_DPAD_RIGHT: return static_cast<u16>(Key::Right);
        default: return 0;
    }
}

void handleCommand(android_app* app, i32 command) {
    AndroidState& state = androidState();
    switch (command) {
        case APP_CMD_INIT_WINDOW:
            state.window = app->window;
            if (state.window) {
                state.width = static_cast<u32>(ANativeWindow_getWidth(state.window));
                state.height = static_cast<u32>(ANativeWindow_getHeight(state.window));
                state.resized = true;
                PHX_INFO("Window", "Android window ready: " << state.width << 'x'
                                                            << state.height);
            }
            break;
        case APP_CMD_TERM_WINDOW:
            state.window = nullptr;
            break;
        case APP_CMD_WINDOW_RESIZED:
        case APP_CMD_CONFIG_CHANGED:
            if (state.window) {
                state.width = static_cast<u32>(ANativeWindow_getWidth(state.window));
                state.height = static_cast<u32>(ANativeWindow_getHeight(state.window));
                state.resized = true;
            }
            break;
        case APP_CMD_DESTROY:
            state.pendingQuit = true;
            break;
        default: break;
    }
}

i32 handleInput(android_app* /*app*/, AInputEvent* event) {
    AndroidState& state = androidState();
    switch (AInputEvent_getType(event)) {
        case AINPUT_EVENT_TYPE_KEY: {
            const i32 action = AKeyEvent_getAction(event);
            const i32 keycode = AKeyEvent_getKeyCode(event);
            if (keycode == AKEYCODE_BACK) {
                if (action == AKEY_EVENT_ACTION_DOWN) state.pendingQuit = true;
                return 1;
            }
            const u16 key = mapAndroidKey(keycode);
            if (key == 0) return 0;
            const usize index = static_cast<usize>(key);
            if (index >= InputState::kKeyCount) return 0;
            if (action == AKEY_EVENT_ACTION_DOWN) {
                if (!state.keys[index]) {
                    state.keys[index] = true;
                    state.pressedKeys.push_back(index);
                }
            } else if (action == AKEY_EVENT_ACTION_UP) {
                if (state.keys[index]) {
                    state.keys[index] = false;
                    state.releasedKeys.push_back(index);
                }
            }
            return 1;
        }
        case AINPUT_EVENT_TYPE_MOTION: {
            const i32 action = AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK;
            const usize pointerCount = AMotionEvent_getPointerCount(event);

            if (pointerCount >= 2) {
                const f32 dx = AMotionEvent_getX(event, 0) - AMotionEvent_getX(event, 1);
                const f32 dy = AMotionEvent_getY(event, 0) - AMotionEvent_getY(event, 1);
                const f32 distance = std::sqrt(dx * dx + dy * dy);
                if (state.touch.pinchDistance > 0.0f) {
                    // Stretch to zoom in, pinch to zoom out.
                    state.pendingScroll +=
                        (distance - state.touch.pinchDistance) * 0.01f;
                }
                state.touch.pinchDistance = distance;
                return 1;
            }

            const Vec2 position{AMotionEvent_getX(event, 0), AMotionEvent_getY(event, 0)};
            switch (action) {
                case AMOTION_EVENT_ACTION_DOWN:
                    state.touch.active = true;
                    state.touch.position = position;
                    state.mousePressed = true;
                    state.touch.pinchDistance = 0.0f;
                    break;
                case AMOTION_EVENT_ACTION_MOVE:
                    if (state.touch.active) {
                        state.pendingDelta += position - state.touch.position;
                        state.touch.position = position;
                    }
                    break;
                case AMOTION_EVENT_ACTION_UP:
                case AMOTION_EVENT_ACTION_CANCEL:
                    state.touch.active = false;
                    state.mouseReleased = true;
                    state.touch.pinchDistance = 0.0f;
                    break;
                default: break;
            }
            return 1;
        }
        default: return 0;
    }
}

} // namespace

void Window::attachAndroidApp(void* androidApp) {
    AndroidState& state = androidState();
    state.app = static_cast<android_app*>(androidApp);
    if (state.app) {
        state.app->onAppCmd = handleCommand;
        state.app->onInputEvent = handleInput;
    }
}

Window::~Window() { shutdown(); }

bool Window::init(const WindowConfig& config) {
    AndroidState& state = androidState();
    if (!state.app) {
        PHX_ERROR("Window", "attachAndroidApp() must be called before init() on Android");
        return false;
    }
    m_input.width = config.width;
    m_input.height = config.height;
    m_lastTick = 0;
    PHX_INFO("Window", "Android window initialized (waiting for native window)");
    return true;
}

void Window::shutdown() { m_window = nullptr; }

bool Window::pollEvents() {
    AndroidState& state = androidState();
    m_input.newFrame();
    if (!state.app) return false;

    int events = 0;
    android_poll_source* source = nullptr;
    while (ALooper_pollOnce(0, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
        if (source) source->process(state.app, source);
    }

    const auto now = std::chrono::steady_clock::now();
    m_input.deltaSeconds = std::chrono::duration<f32>(now - state.lastTick).count();
    state.lastTick = now;

    m_window = state.window;
    if (state.resized) {
        m_input.width = state.width;
        m_input.height = state.height;
        m_input.resized = true;
        state.resized = false;
    }
    m_input.mousePosition = state.touch.position;
    m_input.mouseDelta = state.pendingDelta;
    m_input.scrollDelta = state.pendingScroll;
    m_input.mouseButtons[0] = state.touch.active;
    m_input.mousePressed[0] = state.mousePressed;
    m_input.mouseReleased[0] = state.mouseReleased;
    state.pendingDelta = {};
    state.pendingScroll = 0.0f;
    state.mousePressed = false;
    state.mouseReleased = false;

    for (const usize key : state.pressedKeys) {
        m_input.keys[key] = true;
        m_input.keysPressed[key] = true;
    }
    for (const usize key : state.releasedKeys) {
        m_input.keys[key] = false;
        m_input.keysReleased[key] = true;
    }
    state.pressedKeys.clear();
    state.releasedKeys.clear();

    if (state.pendingQuit || state.app->destroyRequested) {
        m_input.quitRequested = true;
        state.pendingQuit = false;
    }
    return !m_input.quitRequested;
}

std::vector<const char*> Window::vulkanExtensions() const {
    return {"VK_KHR_surface", "VK_KHR_android_surface"};
}

bool Window::createVulkanSurface(void* vkInstance, void* outSurface) const {
    if (!m_window || !vkInstance || !outSurface) return false;
    VkAndroidSurfaceCreateInfoKHR ci{VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR};
    ci.window = static_cast<ANativeWindow*>(m_window);
    return vkCreateAndroidSurfaceKHR(static_cast<VkInstance>(vkInstance), &ci, nullptr,
                                     static_cast<VkSurfaceKHR*>(outSurface)) == VK_SUCCESS;
}

const char* keyName(Key key) {
    switch (key) {
        case Key::W: return "W";
        case Key::E: return "E";
        case Key::R: return "R";
        case Key::F: return "F";
        case Key::Escape: return "Escape";
        case Key::Space: return "Space";
        case Key::Delete: return "Delete";
        default: return "Key";
    }
}

} // namespace phx
