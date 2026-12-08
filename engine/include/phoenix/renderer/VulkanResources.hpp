#pragma once

#include "phoenix/renderer/VulkanContext.hpp"

namespace phx {

// Vulkan buffer with its device memory. Host-visible buffers expose a
// persistently mapped pointer.
struct GpuBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    void* mapped = nullptr;
    u64 size = 0;
    VkBufferUsageFlags usage = 0;
};

struct GpuImage {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
    u32 width = 0;
    u32 height = 0;
};

bool createBuffer(const VulkanContext& context, u64 size, VkBufferUsageFlags usage,
                  VkMemoryPropertyFlags properties, GpuBuffer& out);
void destroyBuffer(const VulkanContext& context, GpuBuffer& buffer);

// Uploads through a temporary staging buffer.
bool uploadBuffer(const VulkanContext& context, GpuBuffer& destination, const void* data,
                  u64 size);

bool createImage(const VulkanContext& context, u32 width, u32 height, VkFormat format,
                 VkImageUsageFlags usage, VkImageAspectFlags aspect, GpuImage& out);
void destroyImage(const VulkanContext& context, GpuImage& image);

bool transitionImageLayout(const VulkanContext& context, VkImage image, VkFormat format,
                           VkImageLayout oldLayout, VkImageLayout newLayout);
bool copyBufferToImage(const VulkanContext& context, VkBuffer buffer, VkImage image,
                       u32 width, u32 height);

[[nodiscard]] VkFormat findSupportedFormat(const VulkanContext& context,
                                          const std::vector<VkFormat>& candidates,
                                          VkImageTiling tiling, VkFormatFeatureFlags features);
[[nodiscard]] VkFormat findDepthFormat(const VulkanContext& context);

} // namespace phx
