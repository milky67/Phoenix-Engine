#include "phoenix/renderer/VulkanResources.hpp"

#include <cstring>

namespace phx {

bool createBuffer(const VulkanContext& context, u64 size, VkBufferUsageFlags usage,
                  VkMemoryPropertyFlags properties, GpuBuffer& out) {
    VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    ci.size = size;
    ci.usage = usage;
    ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    PHX_VK_CHECK(vkCreateBuffer(context.device(), &ci, nullptr, &out.buffer));

    VkMemoryRequirements requirements{};
    vkGetBufferMemoryRequirements(context.device(), out.buffer, &requirements);

    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = requirements.size;
    ai.memoryTypeIndex = context.findMemoryType(requirements.memoryTypeBits, properties);
    PHX_VK_CHECK(vkAllocateMemory(context.device(), &ai, nullptr, &out.memory));
    PHX_VK_CHECK(vkBindBufferMemory(context.device(), out.buffer, out.memory, 0));

    out.size = size;
    out.usage = usage;
    if (properties & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) {
        PHX_VK_CHECK(vkMapMemory(context.device(), out.memory, 0, size, 0, &out.mapped));
    }
    return true;
}

void destroyBuffer(const VulkanContext& context, GpuBuffer& buffer) {
    if (buffer.mapped) {
        vkUnmapMemory(context.device(), buffer.memory);
        buffer.mapped = nullptr;
    }
    if (buffer.buffer != VK_NULL_HANDLE) vkDestroyBuffer(context.device(), buffer.buffer, nullptr);
    if (buffer.memory != VK_NULL_HANDLE) vkFreeMemory(context.device(), buffer.memory, nullptr);
    buffer = {};
}

bool uploadBuffer(const VulkanContext& context, GpuBuffer& destination, const void* data,
                  u64 size) {
    if (size == 0 || size > destination.size) return false;
    GpuBuffer staging;
    if (!createBuffer(context, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      staging)) {
        return false;
    }
    std::memcpy(staging.mapped, data, static_cast<usize>(size));

    const VkCommandBuffer cmd = context.beginSingleTimeCommands();
    if (cmd == VK_NULL_HANDLE) {
        destroyBuffer(context, staging);
        return false;
    }
    VkBufferCopy region{};
    region.size = size;
    vkCmdCopyBuffer(cmd, staging.buffer, destination.buffer, 1, &region);
    context.endSingleTimeCommands(cmd);
    destroyBuffer(context, staging);
    return true;
}

bool createImage(const VulkanContext& context, u32 width, u32 height, VkFormat format,
                 VkImageUsageFlags usage, VkImageAspectFlags aspect, GpuImage& out) {
    out.format = format;
    out.width = width;
    out.height = height;

    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.extent = {width, height, 1};
    ci.mipLevels = 1;
    ci.arrayLayers = 1;
    ci.format = format;
    ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    ci.usage = usage;
    ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    PHX_VK_CHECK(vkCreateImage(context.device(), &ci, nullptr, &out.image));

    VkMemoryRequirements requirements{};
    vkGetImageMemoryRequirements(context.device(), out.image, &requirements);
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize = requirements.size;
    ai.memoryTypeIndex =
        context.findMemoryType(requirements.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    PHX_VK_CHECK(vkAllocateMemory(context.device(), &ai, nullptr, &out.memory));
    PHX_VK_CHECK(vkBindImageMemory(context.device(), out.image, out.memory, 0));

    VkImageViewCreateInfo viewCi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    viewCi.image = out.image;
    viewCi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    viewCi.format = format;
    viewCi.subresourceRange = {aspect, 0, 1, 0, 1};
    PHX_VK_CHECK(vkCreateImageView(context.device(), &viewCi, nullptr, &out.view));
    return true;
}

void destroyImage(const VulkanContext& context, GpuImage& image) {
    if (image.view != VK_NULL_HANDLE) vkDestroyImageView(context.device(), image.view, nullptr);
    if (image.image != VK_NULL_HANDLE) vkDestroyImage(context.device(), image.image, nullptr);
    if (image.memory != VK_NULL_HANDLE) vkFreeMemory(context.device(), image.memory, nullptr);
    image = {};
}

bool transitionImageLayout(const VulkanContext& context, VkImage image, VkFormat format,
                           VkImageLayout oldLayout, VkImageLayout newLayout) {
    (void)format;
    const VkCommandBuffer cmd = context.beginSingleTimeCommands();
    if (cmd == VK_NULL_HANDLE) return false;

    VkImageMemoryBarrier barrier{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    barrier.oldLayout = oldLayout;
    barrier.newLayout = newLayout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

    VkPipelineStageFlags srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    VkPipelineStageFlags dstStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
        newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
               newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
        srcStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        dstStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
               newLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL &&
               newLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
        barrier.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        srcStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dstStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
               newLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
        dstStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL &&
               newLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
        barrier.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        barrier.dstAccessMask = 0;
        srcStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
        dstStage = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
    } else {
        // Generic fallback: allow anything.
        barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
        barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
        srcStage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
        dstStage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    }

    vkCmdPipelineBarrier(cmd, srcStage, dstStage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    context.endSingleTimeCommands(cmd);
    return true;
}

bool copyBufferToImage(const VulkanContext& context, VkBuffer buffer, VkImage image,
                       u32 width, u32 height) {
    const VkCommandBuffer cmd = context.beginSingleTimeCommands();
    if (cmd == VK_NULL_HANDLE) return false;
    VkBufferImageCopy region{};
    region.bufferOffset = 0;
    region.bufferRowLength = 0;
    region.bufferImageHeight = 0;
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageOffset = {0, 0, 0};
    region.imageExtent = {width, height, 1};
    vkCmdCopyBufferToImage(cmd, buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    context.endSingleTimeCommands(cmd);
    return true;
}

VkFormat findSupportedFormat(const VulkanContext& context, const std::vector<VkFormat>& candidates,
                             VkImageTiling tiling, VkFormatFeatureFlags features) {
    for (const VkFormat format : candidates) {
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(context.physicalDevice(), format, &props);
        const VkFormatFeatureFlags supported =
            tiling == VK_IMAGE_TILING_LINEAR ? props.linearTilingFeatures
                                            : props.optimalTilingFeatures;
        if ((supported & features) == features) return format;
    }
    return VK_FORMAT_UNDEFINED;
}

VkFormat findDepthFormat(const VulkanContext& context) {
    return findSupportedFormat(
        context, {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_D24_UNORM_S8_UINT},
        VK_IMAGE_TILING_OPTIMAL, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
}

} // namespace phx
