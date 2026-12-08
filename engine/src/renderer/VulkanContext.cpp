#include "phoenix/renderer/VulkanContext.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <set>

namespace phx::vk {

const char* resultString(VkResult result) {
    switch (result) {
        case VK_SUCCESS: return "VK_SUCCESS";
        case VK_NOT_READY: return "VK_NOT_READY";
        case VK_TIMEOUT: return "VK_TIMEOUT";
        case VK_EVENT_SET: return "VK_EVENT_SET";
        case VK_EVENT_RESET: return "VK_EVENT_RESET";
        case VK_INCOMPLETE: return "VK_INCOMPLETE";
        case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
        case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
        case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
        case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
        case VK_ERROR_MEMORY_MAP_FAILED: return "VK_ERROR_MEMORY_MAP_FAILED";
        case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
        case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
        case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
        case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
        case VK_ERROR_TOO_MANY_OBJECTS: return "VK_ERROR_TOO_MANY_OBJECTS";
        case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
        case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
        case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
        case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
        default: return "UNKNOWN_VK_RESULT";
    }
}

} // namespace phx::vk

namespace phx {
namespace {

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                            VkDebugUtilsMessageTypeFlagsEXT /*types*/,
                                            const VkDebugUtilsMessengerCallbackDataEXT* data,
                                            void* /*userData*/) {
    if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) {
        PHX_ERROR("Vulkan", data->pMessage);
    } else if (severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        PHX_WARN("Vulkan", data->pMessage);
    } else {
        PHX_DEBUG("Vulkan", data->pMessage);
    }
    return VK_FALSE;
}

VkDebugUtilsMessengerEXT createDebugMessenger(VkInstance instance,
                                             const VkDebugUtilsMessengerCreateInfoEXT& ci) {
    const auto fn = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
        vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
    VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
    if (fn) fn(instance, &ci, nullptr, &messenger);
    return messenger;
}

bool validationLayersAvailable() {
    u32 count = 0;
    if (vkEnumerateInstanceLayerProperties(&count, nullptr) != VK_SUCCESS) return false;
    std::vector<VkLayerProperties> layers(count);
    vkEnumerateInstanceLayerProperties(&count, layers.data());
    for (const auto& layer : layers) {
        if (std::strcmp(layer.layerName, "VK_LAYER_KHRONOS_validation") == 0) return true;
    }
    return false;
}

bool extensionsAvailable(VkPhysicalDevice device, const std::vector<const char*>& required) {
    u32 count = 0;
    if (vkEnumerateDeviceExtensionProperties(device, nullptr, &count, nullptr) != VK_SUCCESS)
        return false;
    std::vector<VkExtensionProperties> available(count);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &count, available.data());
    for (const char* name : required) {
        bool found = false;
        for (const auto& ext : available) {
            if (std::strcmp(ext.extensionName, name) == 0) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}

struct QueueFamilies {
    u32 graphics = ~0u;
    u32 present = ~0u;
    bool complete(bool needsPresent) const {
        return graphics != ~0u && (!needsPresent || present != ~0u);
    }
};

QueueFamilies queryQueueFamilies(VkPhysicalDevice device, VkSurfaceKHR surface) {
    QueueFamilies families;
    u32 count = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, nullptr);
    std::vector<VkQueueFamilyProperties> props(count);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, props.data());
    for (u32 i = 0; i < count; ++i) {
        if ((props[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && families.graphics == ~0u)
            families.graphics = i;
        if (surface != VK_NULL_HANDLE) {
            VkBool32 present = VK_FALSE;
            vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &present);
            if (present && families.present == ~0u) families.present = i;
        }
    }
    if (surface == VK_NULL_HANDLE) families.present = families.graphics;
    return families;
}

} // namespace

VulkanContext::~VulkanContext() { shutdown(); }

bool VulkanContext::init(const VulkanConfig& config, Window* window) {
    m_config = config;

    // Surface-related extensions must be known before instance creation.
    if (window) {
        m_instanceExtensions = window->vulkanExtensions();
        m_deviceExtensions.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }
    m_validationEnabled = m_config.enableValidation && validationLayersAvailable();
    if (m_validationEnabled) m_instanceExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

    if (!createInstance()) return false;
    if (!setupDebugMessenger()) return false;

    if (window) {
        if (!createSurface(window)) {
            PHX_WARN("Vulkan", "could not create presentation surface - continuing headless");
        }
    }

    if (!pickPhysicalDevice()) return false;
    if (!createLogicalDevice()) return false;
    if (!createCommandPool()) return false;

    PHX_INFO("Vulkan", "renderer ready: " << m_properties.deviceName << " (API "
                                          << VK_VERSION_MAJOR(m_properties.apiVersion) << '.'
                                          << VK_VERSION_MINOR(m_properties.apiVersion) << '.'
                                          << VK_VERSION_PATCH(m_properties.apiVersion) << ')'
                                          << (m_surface ? ", windowed" : ", headless"));
    return true;
}

bool VulkanContext::createInstance() {
    VkApplicationInfo appInfo{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    appInfo.pApplicationName = m_config.appName.c_str();
    appInfo.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.pEngineName = "Phoenix Engine";
    appInfo.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    appInfo.apiVersion = vk::kApiVersion;

    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    ci.pApplicationInfo = &appInfo;
    ci.enabledExtensionCount = static_cast<u32>(m_instanceExtensions.size());
    ci.ppEnabledExtensionNames = m_instanceExtensions.data();
    if (m_validationEnabled) {
        const char* layer = "VK_LAYER_KHRONOS_validation";
        ci.enabledLayerCount = 1;
        ci.ppEnabledLayerNames = &layer;
    }

    const VkResult result = vkCreateInstance(&ci, nullptr, &m_instance);
    if (result != VK_SUCCESS) {
        PHX_ERROR("Vulkan", "vkCreateInstance failed: " << vk::resultString(result));
        m_instance = VK_NULL_HANDLE;
        return false;
    }
    return true;
}

bool VulkanContext::setupDebugMessenger() {
    if (!m_validationEnabled) return true;
    VkDebugUtilsMessengerCreateInfoEXT ci{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
    ci.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                         VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
    ci.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                     VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                     VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
    ci.pfnUserCallback = debugCallback;
    m_debugMessenger = createDebugMessenger(m_instance, ci);
    if (m_debugMessenger == VK_NULL_HANDLE) {
        PHX_WARN("Vulkan", "validation layer enabled but debug messenger could not be created");
    }
    return true;
}

bool VulkanContext::createSurface(Window* window) {
    if (!window) return false;
    // Instance extensions must be known before instance creation; the caller
    // passes them through init(). Window creation happens first in the
    // Application, so we can query them here if needed.
    if (!window->createVulkanSurface(m_instance, &m_surface)) {
        m_surface = VK_NULL_HANDLE;
        return false;
    }
    return true;
}

bool VulkanContext::isDeviceSuitable(VkPhysicalDevice device) const {
    const QueueFamilies families = queryQueueFamilies(device, m_surface);
    if (!families.complete(m_surface != VK_NULL_HANDLE)) return false;
    if (!extensionsAvailable(device, m_deviceExtensions)) return false;

    if (m_surface != VK_NULL_HANDLE) {
        u32 formatCount = 0, presentModeCount = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, m_surface, &formatCount, nullptr);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, m_surface, &presentModeCount, nullptr);
        if (formatCount == 0 || presentModeCount == 0) return false;
    }
    return true;
}

int VulkanContext::scoreDevice(VkPhysicalDevice device) const {
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(device, &props);
    int score = 0;
    switch (props.deviceType) {
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: score += 1000; break;
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: score += 500; break;
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: score += 300; break;
        case VK_PHYSICAL_DEVICE_TYPE_CPU: score += 100; break;
        default: break;
    }
    if (VK_VERSION_MAJOR(props.apiVersion) > 1 ||
        (VK_VERSION_MAJOR(props.apiVersion) == 1 && VK_VERSION_MINOR(props.apiVersion) >= 3))
        score += 100;
    const QueueFamilies families = queryQueueFamilies(device, m_surface);
    if (families.graphics == families.present) score += 50;
    return score;
}

bool VulkanContext::pickPhysicalDevice() {
    u32 count = 0;
    PHX_VK_CHECK(vkEnumeratePhysicalDevices(m_instance, &count, nullptr));
    if (count == 0) {
        PHX_ERROR("Vulkan", "no Vulkan-capable physical devices found");
        return false;
    }
    std::vector<VkPhysicalDevice> devices(count);
    PHX_VK_CHECK(vkEnumeratePhysicalDevices(m_instance, &count, devices.data()));

    int bestScore = -1;
    for (const VkPhysicalDevice device : devices) {
        if (!isDeviceSuitable(device)) continue;
        const int score = scoreDevice(device);
        if (score > bestScore) {
            bestScore = score;
            m_physicalDevice = device;
        }
    }
    if (m_physicalDevice == VK_NULL_HANDLE) {
        PHX_ERROR("Vulkan", "no suitable Vulkan device found");
        return false;
    }

    vkGetPhysicalDeviceProperties(m_physicalDevice, &m_properties);
    vkGetPhysicalDeviceMemoryProperties(m_physicalDevice, &m_memoryProperties);

    const QueueFamilies families = queryQueueFamilies(m_physicalDevice, m_surface);
    m_graphicsFamily = families.graphics;
    m_presentFamily = families.present;
    return true;
}

bool VulkanContext::createLogicalDevice() {
    const std::set<u32> uniqueFamilies{m_graphicsFamily, m_presentFamily};
    std::vector<VkDeviceQueueCreateInfo> queueInfos;
    const float priority = 1.0f;
    queueInfos.reserve(uniqueFamilies.size());
    for (const u32 family : uniqueFamilies) {
        VkDeviceQueueCreateInfo qi{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        qi.queueFamilyIndex = family;
        qi.queueCount = 1;
        qi.pQueuePriorities = &priority;
        queueInfos.push_back(qi);
    }

    VkPhysicalDeviceFeatures supported{};
    vkGetPhysicalDeviceFeatures(m_physicalDevice, &supported);
    VkPhysicalDeviceFeatures features{};
    m_samplerAnisotropy = supported.samplerAnisotropy == VK_TRUE;
    m_fillModeNonSolid = supported.fillModeNonSolid == VK_TRUE;
    features.samplerAnisotropy = supported.samplerAnisotropy;
    features.fillModeNonSolid = supported.fillModeNonSolid;
    features.wideLines = supported.wideLines;
    features.sampleRateShading = supported.sampleRateShading;

    VkDeviceCreateInfo ci{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    ci.queueCreateInfoCount = static_cast<u32>(queueInfos.size());
    ci.pQueueCreateInfos = queueInfos.data();
    ci.pEnabledFeatures = &features;
    ci.enabledExtensionCount = static_cast<u32>(m_deviceExtensions.size());
    ci.ppEnabledExtensionNames = m_deviceExtensions.data();

    PHX_VK_CHECK(vkCreateDevice(m_physicalDevice, &ci, nullptr, &m_device));
    vkGetDeviceQueue(m_device, m_graphicsFamily, 0, &m_graphicsQueue);
    vkGetDeviceQueue(m_device, m_presentFamily, 0, &m_presentQueue);
    return true;
}

bool VulkanContext::createCommandPool() {
    VkCommandPoolCreateInfo ci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    ci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    ci.queueFamilyIndex = m_graphicsFamily;
    PHX_VK_CHECK(vkCreateCommandPool(m_device, &ci, nullptr, &m_commandPool));
    return true;
}

void VulkanContext::shutdown() {
    if (m_device != VK_NULL_HANDLE) {
        vkDeviceWaitIdle(m_device);
        if (m_commandPool != VK_NULL_HANDLE) {
            vkDestroyCommandPool(m_device, m_commandPool, nullptr);
            m_commandPool = VK_NULL_HANDLE;
        }
        vkDestroyDevice(m_device, nullptr);
        m_device = VK_NULL_HANDLE;
    }
    if (m_debugMessenger != VK_NULL_HANDLE && m_instance != VK_NULL_HANDLE) {
        const auto fn = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
            vkGetInstanceProcAddr(m_instance, "vkDestroyDebugUtilsMessengerEXT"));
        if (fn) fn(m_instance, m_debugMessenger, nullptr);
        m_debugMessenger = VK_NULL_HANDLE;
    }
    if (m_surface != VK_NULL_HANDLE && m_instance != VK_NULL_HANDLE) {
        vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
        m_surface = VK_NULL_HANDLE;
    }
    if (m_instance != VK_NULL_HANDLE) {
        vkDestroyInstance(m_instance, nullptr);
        m_instance = VK_NULL_HANDLE;
    }
    m_physicalDevice = VK_NULL_HANDLE;
    m_graphicsQueue = VK_NULL_HANDLE;
    m_presentQueue = VK_NULL_HANDLE;
}

u32 VulkanContext::findMemoryType(u32 typeBits, VkMemoryPropertyFlags properties) const {
    for (u32 i = 0; i < m_memoryProperties.memoryTypeCount; ++i) {
        if ((typeBits & (1u << i)) &&
            (m_memoryProperties.memoryTypes[i].propertyFlags & properties) == properties) {
            return i;
        }
    }
    PHX_ERROR("Vulkan", "no suitable memory type for bits 0x" << std::hex << typeBits);
    return 0;
}

bool VulkanContext::waitIdle() const {
    if (m_device == VK_NULL_HANDLE) return true;
    return vkDeviceWaitIdle(m_device) == VK_SUCCESS;
}

VkCommandBuffer VulkanContext::beginSingleTimeCommands() const {
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = m_commandPool;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = 1;
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(m_device, &ai, &commandBuffer) != VK_SUCCESS)
        return VK_NULL_HANDLE;

    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(commandBuffer, &bi);
    return commandBuffer;
}

void VulkanContext::endSingleTimeCommands(VkCommandBuffer commandBuffer) const {
    if (commandBuffer == VK_NULL_HANDLE) return;
    vkEndCommandBuffer(commandBuffer);
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commandBuffer;
    vkQueueSubmit(m_graphicsQueue, 1, &submit, VK_NULL_HANDLE);
    vkQueueWaitIdle(m_graphicsQueue);
    vkFreeCommandBuffers(m_device, m_commandPool, 1, &commandBuffer);
}

} // namespace phx
