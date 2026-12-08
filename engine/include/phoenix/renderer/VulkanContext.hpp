#pragma once

#include "phoenix/platform/Window.hpp"
#include "phoenix/renderer/VulkanCommon.hpp"

#include <string>
#include <vector>

namespace phx {

struct VulkanConfig {
    std::string appName = "Phoenix Engine";
    bool enableValidation = true;
    u32 width = 1280;
    u32 height = 720;
};

// Owns the Vulkan instance, the selected physical device, the logical device,
// queue handles and the command pool. Works with or without a presentation
// surface: headless operation renders into offscreen images instead.
class VulkanContext {
public:
    VulkanContext() = default;
    ~VulkanContext();
    VulkanContext(const VulkanContext&) = delete;
    VulkanContext& operator=(const VulkanContext&) = delete;

    // `window` may be null for headless operation.
    bool init(const VulkanConfig& config, Window* window);
    void shutdown();

    [[nodiscard]] bool initialized() const { return m_device != VK_NULL_HANDLE; }
    [[nodiscard]] bool hasSurface() const { return m_surface != VK_NULL_HANDLE; }

    [[nodiscard]] VkInstance instance() const { return m_instance; }
    [[nodiscard]] VkPhysicalDevice physicalDevice() const { return m_physicalDevice; }
    [[nodiscard]] VkDevice device() const { return m_device; }
    [[nodiscard]] VkSurfaceKHR surface() const { return m_surface; }
    [[nodiscard]] VkQueue graphicsQueue() const { return m_graphicsQueue; }
    [[nodiscard]] VkQueue presentQueue() const { return m_presentQueue; }
    [[nodiscard]] u32 graphicsFamily() const { return m_graphicsFamily; }
    [[nodiscard]] u32 presentFamily() const { return m_presentFamily; }
    [[nodiscard]] VkCommandPool commandPool() const { return m_commandPool; }

    [[nodiscard]] const VkPhysicalDeviceProperties& properties() const { return m_properties; }
    [[nodiscard]] const VkPhysicalDeviceMemoryProperties& memoryProperties() const {
        return m_memoryProperties;
    }
    [[nodiscard]] bool samplerAnisotropyEnabled() const { return m_samplerAnisotropy; }
    [[nodiscard]] bool fillModeNonSolidEnabled() const { return m_fillModeNonSolid; }

    // Finds a memory type index matching the requirements and properties.
    [[nodiscard]] u32 findMemoryType(u32 typeBits, VkMemoryPropertyFlags properties) const;

    bool waitIdle() const;

    // One-shot command buffer for uploads / layout transitions.
    [[nodiscard]] VkCommandBuffer beginSingleTimeCommands() const;
    void endSingleTimeCommands(VkCommandBuffer commandBuffer) const;

private:
    bool createInstance();
    bool setupDebugMessenger();
    bool createSurface(Window* window);
    bool pickPhysicalDevice();
    bool createLogicalDevice();
    bool createCommandPool();

    [[nodiscard]] bool isDeviceSuitable(VkPhysicalDevice device) const;
    [[nodiscard]] int scoreDevice(VkPhysicalDevice device) const;

    VulkanConfig m_config;
    VkInstance m_instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT m_debugMessenger = VK_NULL_HANDLE;
    VkSurfaceKHR m_surface = VK_NULL_HANDLE;
    VkPhysicalDevice m_physicalDevice = VK_NULL_HANDLE;
    VkDevice m_device = VK_NULL_HANDLE;
    VkQueue m_graphicsQueue = VK_NULL_HANDLE;
    VkQueue m_presentQueue = VK_NULL_HANDLE;
    VkCommandPool m_commandPool = VK_NULL_HANDLE;

    u32 m_graphicsFamily = ~0u;
    u32 m_presentFamily = ~0u;

    VkPhysicalDeviceProperties m_properties{};
    VkPhysicalDeviceMemoryProperties m_memoryProperties{};
    bool m_samplerAnisotropy = false;
    bool m_fillModeNonSolid = false;
    bool m_validationEnabled = false;

    std::vector<const char*> m_instanceExtensions;
    std::vector<const char*> m_deviceExtensions;
};

} // namespace phx
