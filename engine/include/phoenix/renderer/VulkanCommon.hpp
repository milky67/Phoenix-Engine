#pragma once

// Shared Vulkan includes, error helpers and small RAII utilities.

#include "phoenix/core/Log.hpp"
#include "phoenix/core/Types.hpp"

#if defined(__ANDROID__)
#define VK_USE_PLATFORM_ANDROID_KHR
#endif

#include <vulkan/vulkan.h>

#include <string>
#include <vector>

namespace phx::vk {

[[nodiscard]] const char* resultString(VkResult result);

inline constexpr u32 kMaxFramesInFlight = 2;

// Version requested at instance creation: Vulkan 1.3 where available, with
// 1.0 as the hard minimum (Android devices vary widely).
inline constexpr u32 kApiVersion = VK_API_VERSION_1_0;

} // namespace phx::vk

// Logs and returns false from the enclosing bool-returning function.
#define PHX_VK_CHECK(expr)                                                      \
    do {                                                                        \
        const VkResult _phx_vk_result = (expr);                                   \
        if (_phx_vk_result != VK_SUCCESS) {                                       \
            ::phx::Log::write(::phx::LogLevel::Error, "Vulkan",                   \
                              std::string(#expr " failed: ") +                    \
                                  ::phx::vk::resultString(_phx_vk_result));       \
            return false;                                                       \
        }                                                                       \
    } while (0)

// Logs only (for contexts that cannot return false).
#define PHX_VK_LOG(expr)                                                        \
    do {                                                                        \
        const VkResult _phx_vk_result = (expr);                                   \
        if (_phx_vk_result != VK_SUCCESS) {                                       \
            ::phx::Log::write(::phx::LogLevel::Error, "Vulkan",                   \
                              std::string(#expr " failed: ") +                    \
                                  ::phx::vk::resultString(_phx_vk_result));       \
        }                                                                       \
    } while (0)

// Logs and aborts (for invariants that must hold after successful init).
#define PHX_VK_ENSURE(expr)                                                     \
    do {                                                                        \
        const VkResult _phx_vk_result = (expr);                                   \
        if (_phx_vk_result != VK_SUCCESS) {                                       \
            ::phx::Log::write(::phx::LogLevel::Fatal, "Vulkan",                   \
                              std::string(#expr " failed: ") +                    \
                                  ::phx::vk::resultString(_phx_vk_result));       \
            std::abort();                                                       \
        }                                                                       \
    } while (0)
