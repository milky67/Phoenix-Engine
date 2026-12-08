#include "phoenix/renderer/VulkanSwapchain.hpp"

#include <algorithm>
#include <cstring>
#include <limits>

namespace phx {

VulkanSwapchain::~VulkanSwapchain() { shutdown(); }

bool VulkanSwapchain::init(VulkanContext& context, u32 width, u32 height, bool vsync) {
    m_context = &context;
    m_headless = context.surface() == VK_NULL_HANDLE;
    m_vsync = vsync;
    m_width = std::max(width, 1u);
    m_height = std::max(height, 1u);

    if (m_headless) {
        if (!createOffscreen()) return false;
    } else {
        if (!createSwapchain()) return false;
    }
    if (!createRenderPass()) return false;
    if (!createDepthResources()) return false;
    if (!createFramebuffers()) return false;
    if (!createSyncObjects()) return false;
    if (!createCommandBuffers()) return false;

    PHX_INFO("Renderer", "frame target " << m_extent.width << 'x' << m_extent.height << 'x'
                                        << imageCount()
                                        << (m_headless ? " (offscreen)" : " (swapchain)"));
    return true;
}

void VulkanSwapchain::shutdown() {
    if (!m_context) return;
    VkDevice device = m_context->device();
    if (device == VK_NULL_HANDLE) return;
    vkDeviceWaitIdle(device);

    for (const VkSemaphore semaphore : m_imageAvailable)
        vkDestroySemaphore(device, semaphore, nullptr);
    for (const VkSemaphore semaphore : m_renderFinished)
        vkDestroySemaphore(device, semaphore, nullptr);
    for (const VkFence fence : m_inFlight) vkDestroyFence(device, fence, nullptr);
    m_imageAvailable.clear();
    m_renderFinished.clear();
    m_inFlight.clear();

    destroyFrameResources();
    if (m_renderPass != VK_NULL_HANDLE) {
        vkDestroyRenderPass(device, m_renderPass, nullptr);
        m_renderPass = VK_NULL_HANDLE;
    }
    m_commandBuffers.clear();
    m_context = nullptr;
}

void VulkanSwapchain::destroyFrameResources() {
    VkDevice device = m_context->device();
    for (const VkFramebuffer framebuffer : m_framebuffers)
        vkDestroyFramebuffer(device, framebuffer, nullptr);
    m_framebuffers.clear();
    destroyImage(*m_context, m_depth);
    for (const VkImageView view : m_imageViews) vkDestroyImageView(device, view, nullptr);
    m_imageViews.clear();
    m_images.clear();
    destroyImage(*m_context, m_offscreenColor);
    if (m_swapchain != VK_NULL_HANDLE) {
        vkDestroySwapchainKHR(device, m_swapchain, nullptr);
        m_swapchain = VK_NULL_HANDLE;
    }
}

VkSurfaceFormatKHR VulkanSwapchain::chooseSurfaceFormat() const {
    u32 count = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(m_context->physicalDevice(), m_context->surface(), &count,
                                        nullptr);
    std::vector<VkSurfaceFormatKHR> formats(count);
    vkGetPhysicalDeviceSurfaceFormatsKHR(m_context->physicalDevice(), m_context->surface(), &count,
                                        formats.data());
    if (formats.empty())
        return {VK_FORMAT_B8G8R8A8_SRGB, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
    for (const auto& format : formats) {
        if (format.format == VK_FORMAT_B8G8R8A8_SRGB &&
            format.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
            return format;
    }
    return formats.front();
}

VkPresentModeKHR VulkanSwapchain::choosePresentMode() const {
    u32 count = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(m_context->physicalDevice(), m_context->surface(),
                                             &count, nullptr);
    std::vector<VkPresentModeKHR> modes(count);
    vkGetPhysicalDeviceSurfacePresentModesKHR(m_context->physicalDevice(), m_context->surface(),
                                             &count, modes.data());
    if (!m_vsync) {
        for (const auto mode : modes)
            if (mode == VK_PRESENT_MODE_MAILBOX_KHR) return mode;
        for (const auto mode : modes)
            if (mode == VK_PRESENT_MODE_IMMEDIATE_KHR) return mode;
    }
    return VK_PRESENT_MODE_FIFO_KHR; // always supported
}

VkExtent2D VulkanSwapchain::chooseExtent(u32 width, u32 height) const {
    VkSurfaceCapabilitiesKHR caps{};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_context->physicalDevice(), m_context->surface(),
                                              &caps);
    if (caps.currentExtent.width != std::numeric_limits<u32>::max()) return caps.currentExtent;
    VkExtent2D extent{std::max(width, caps.minImageExtent.width),
                      std::max(height, caps.minImageExtent.height)};
    extent.width = std::min(extent.width, caps.maxImageExtent.width);
    extent.height = std::min(extent.height, caps.maxImageExtent.height);
    return extent;
}

bool VulkanSwapchain::createSwapchain() {
    const VkSurfaceFormatKHR surfaceFormat = chooseSurfaceFormat();
    const VkPresentModeKHR presentMode = choosePresentMode();
    m_extent = chooseExtent(m_width, m_height);
    m_colorFormat = surfaceFormat.format;

    VkSurfaceCapabilitiesKHR caps{};
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_context->physicalDevice(), m_context->surface(),
                                              &caps);
    u32 imageCount = caps.minImageCount + 1;
    if (caps.maxImageCount > 0 && imageCount > caps.maxImageCount) imageCount = caps.maxImageCount;

    VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
    ci.surface = m_context->surface();
    ci.minImageCount = imageCount;
    ci.imageFormat = surfaceFormat.format;
    ci.imageColorSpace = surfaceFormat.colorSpace;
    ci.imageExtent = m_extent;
    ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    const u32 families[] = {m_context->graphicsFamily(), m_context->presentFamily()};
    if (families[0] != families[1]) {
        ci.imageSharingMode = VK_SHARING_MODE_CONCURRENT;
        ci.queueFamilyIndexCount = 2;
        ci.pQueueFamilyIndices = families;
    } else {
        ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    }
    ci.preTransform = caps.currentTransform;
    ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    ci.presentMode = presentMode;
    ci.clipped = VK_TRUE;
    PHX_VK_CHECK(vkCreateSwapchainKHR(m_context->device(), &ci, nullptr, &m_swapchain));

    u32 count = 0;
    PHX_VK_CHECK(vkGetSwapchainImagesKHR(m_context->device(), m_swapchain, &count, nullptr));
    m_images.resize(count);
    PHX_VK_CHECK(vkGetSwapchainImagesKHR(m_context->device(), m_swapchain, &count, m_images.data()));

    m_imageViews.resize(count);
    for (u32 i = 0; i < count; ++i) {
        VkImageViewCreateInfo viewCi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        viewCi.image = m_images[i];
        viewCi.viewType = VK_IMAGE_VIEW_TYPE_2D;
        viewCi.format = m_colorFormat;
        viewCi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
        PHX_VK_CHECK(vkCreateImageView(m_context->device(), &viewCi, nullptr, &m_imageViews[i]));
    }
    return true;
}

bool VulkanSwapchain::createOffscreen() {
    m_extent = {std::max(m_width, 1u), std::max(m_height, 1u)};
    m_colorFormat = VK_FORMAT_R8G8B8A8_SRGB;
    // m_images / m_imageViews stay empty in headless mode: the offscreen
    // target owns its image and view exclusively.
    return createImage(*m_context, m_extent.width, m_extent.height, m_colorFormat,
                       VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                       VK_IMAGE_ASPECT_COLOR_BIT, m_offscreenColor);
}

bool VulkanSwapchain::createRenderPass() {
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = m_colorFormat;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout =
        m_headless ? VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL : VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = findDepthFormat(*m_context);
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depthRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;
    subpass.pDepthStencilAttachment = &depthRef;

    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.dstSubpass = 0;
    dependency.srcStageMask =
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.dstStageMask =
        VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.srcAccessMask = 0;
    dependency.dstAccessMask =
        VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    const VkAttachmentDescription attachments[] = {colorAttachment, depthAttachment};
    VkRenderPassCreateInfo ci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    ci.attachmentCount = 2;
    ci.pAttachments = attachments;
    ci.subpassCount = 1;
    ci.pSubpasses = &subpass;
    ci.dependencyCount = 1;
    ci.pDependencies = &dependency;
    PHX_VK_CHECK(vkCreateRenderPass(m_context->device(), &ci, nullptr, &m_renderPass));
    return true;
}

bool VulkanSwapchain::createDepthResources() {
    const VkFormat depthFormat = findDepthFormat(*m_context);
    if (depthFormat == VK_FORMAT_UNDEFINED) {
        PHX_ERROR("Renderer", "no supported depth format found");
        return false;
    }
    return createImage(*m_context, m_extent.width, m_extent.height, depthFormat,
                       VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT,
                       m_depth);
}

bool VulkanSwapchain::createFramebuffers() {
    std::vector<VkImageView> views = m_imageViews;
    if (m_headless) views = {m_offscreenColor.view};
    m_framebuffers.resize(views.size());
    for (usize i = 0; i < views.size(); ++i) {
        const VkImageView attachments[] = {views[i], m_depth.view};
        VkFramebufferCreateInfo ci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        ci.renderPass = m_renderPass;
        ci.attachmentCount = 2;
        ci.pAttachments = attachments;
        ci.width = m_extent.width;
        ci.height = m_extent.height;
        ci.layers = 1;
        PHX_VK_CHECK(vkCreateFramebuffer(m_context->device(), &ci, nullptr, &m_framebuffers[i]));
    }
    return true;
}

bool VulkanSwapchain::createSyncObjects() {
    VkSemaphoreCreateInfo semaphoreCi{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkFenceCreateInfo fenceCi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fenceCi.flags = VK_FENCE_CREATE_SIGNALED_BIT;

    m_imageAvailable.resize(vk::kMaxFramesInFlight);
    m_inFlight.resize(vk::kMaxFramesInFlight);
    m_renderFinished.resize(m_images.size());

    for (usize i = 0; i < vk::kMaxFramesInFlight; ++i) {
        PHX_VK_CHECK(vkCreateSemaphore(m_context->device(), &semaphoreCi, nullptr,
                                      &m_imageAvailable[i]));
        PHX_VK_CHECK(
            vkCreateFence(m_context->device(), &fenceCi, nullptr, &m_inFlight[i]));
    }
    for (auto& semaphore : m_renderFinished) {
        PHX_VK_CHECK(vkCreateSemaphore(m_context->device(), &semaphoreCi, nullptr, &semaphore));
    }
    return true;
}

bool VulkanSwapchain::createCommandBuffers() {
    m_commandBuffers.resize(vk::kMaxFramesInFlight);
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = m_context->commandPool();
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = static_cast<u32>(m_commandBuffers.size());
    PHX_VK_CHECK(
        vkAllocateCommandBuffers(m_context->device(), &ai, m_commandBuffers.data()));
    return true;
}

bool VulkanSwapchain::recreate(u32 width, u32 height) {
    if (!m_context) return false;
    m_width = std::max(width, 1u);
    m_height = std::max(height, 1u);
    PHX_VK_CHECK(vkDeviceWaitIdle(m_context->device()));

    if (!m_headless) {
        // Command buffers survive swapchain recreation.
        std::vector<VkCommandBuffer> commands = m_commandBuffers;
        destroyFrameResources();
        m_commandBuffers = std::move(commands);
        if (!createSwapchain()) return false;
    } else {
        destroyFrameResources();
        m_commandBuffers.clear();
        if (!createOffscreen()) return false;
        if (!createCommandBuffers()) return false;
    }
    if (!createDepthResources()) return false;
    if (!createFramebuffers()) return false;

    // Recreate per-image render-finished semaphores.
    VkDevice device = m_context->device();
    for (const VkSemaphore semaphore : m_renderFinished)
        vkDestroySemaphore(device, semaphore, nullptr);
    m_renderFinished.assign(m_images.size(), VK_NULL_HANDLE);
    VkSemaphoreCreateInfo semaphoreCi{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    for (auto& semaphore : m_renderFinished)
        PHX_VK_CHECK(vkCreateSemaphore(device, &semaphoreCi, nullptr, &semaphore));

    m_needsRecreate = false;
    PHX_INFO("Renderer", "frame target recreated: " << m_extent.width << 'x' << m_extent.height);
    return true;
}

bool VulkanSwapchain::beginFrame(const Vec4& clearColor, VkCommandBuffer& commandBuffer,
                                 u32& imageIndex) {
    VkDevice device = m_context->device();
    PHX_VK_CHECK(vkWaitForFences(device, 1, &m_inFlight[m_currentFrame], VK_TRUE, UINT64_MAX));

    if (m_headless) {
        imageIndex = 0;
    } else {
        const VkResult acquire = vkAcquireNextImageKHR(
            device, m_swapchain, UINT64_MAX, m_imageAvailable[m_currentFrame], VK_NULL_HANDLE,
            &imageIndex);
        if (acquire == VK_ERROR_OUT_OF_DATE_KHR) {
            m_needsRecreate = true;
            return false;
        }
        if (acquire != VK_SUCCESS && acquire != VK_SUBOPTIMAL_KHR) {
            PHX_ERROR("Renderer", "vkAcquireNextImageKHR failed: " << vk::resultString(acquire));
            return false;
        }
        if (acquire == VK_SUBOPTIMAL_KHR) m_needsRecreate = true;
    }

    PHX_VK_CHECK(vkResetFences(device, 1, &m_inFlight[m_currentFrame]));
    commandBuffer = m_commandBuffers[m_currentFrame];
    PHX_VK_CHECK(vkResetCommandBuffer(commandBuffer, 0));

    VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    PHX_VK_CHECK(vkBeginCommandBuffer(commandBuffer, &begin));

    const VkClearValue clears[2] = {
        {{{clearColor.x, clearColor.y, clearColor.z, clearColor.w}}},
        {{{1.0f, 0.0f}}},
    };
    VkRenderPassBeginInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rp.renderPass = m_renderPass;
    rp.framebuffer = m_framebuffers[imageIndex];
    rp.renderArea = {{0, 0}, m_extent};
    rp.clearValueCount = 2;
    rp.pClearValues = clears;
    vkCmdBeginRenderPass(commandBuffer, &rp, VK_SUBPASS_CONTENTS_INLINE);
    return true;
}

void VulkanSwapchain::endFrame(VkCommandBuffer commandBuffer, u32 imageIndex) {
    vkCmdEndRenderPass(commandBuffer);
    PHX_VK_LOG(vkEndCommandBuffer(commandBuffer));

    const VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    if (!m_headless) {
        // Headless frames acquire no image, so there is no semaphore to wait
        // on (and waiting would deadlock). Completion is tracked by the fence.
        submit.waitSemaphoreCount = 1;
        submit.pWaitSemaphores = &m_imageAvailable[m_currentFrame];
        submit.pWaitDstStageMask = &waitStage;
    }
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &commandBuffer;
    if (!m_headless) {
        submit.signalSemaphoreCount = 1;
        submit.pSignalSemaphores = &m_renderFinished[imageIndex];
    }
    PHX_VK_LOG(vkQueueSubmit(m_context->graphicsQueue(), 1, &submit, m_inFlight[m_currentFrame]));

    if (!m_headless) {
        VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &m_renderFinished[imageIndex];
        present.swapchainCount = 1;
        present.pSwapchains = &m_swapchain;
        present.pImageIndices = &imageIndex;
        const VkResult result = vkQueuePresentKHR(m_context->presentQueue(), &present);
        if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
            m_needsRecreate = true;
        } else if (result != VK_SUCCESS) {
            PHX_ERROR("Renderer", "present failed: " << vk::resultString(result));
        }
    }
    m_currentFrame = (m_currentFrame + 1) % vk::kMaxFramesInFlight;
}

bool VulkanSwapchain::readPixels(std::vector<u8>& rgba, u32& width, u32& height) {
    if (!m_headless) return false;
    PHX_VK_CHECK(vkDeviceWaitIdle(m_context->device()));

    const u64 size = static_cast<u64>(m_extent.width) * m_extent.height * 4;
    GpuBuffer readback;
    if (!createBuffer(*m_context, size, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                      readback)) {
        return false;
    }

    const VkCommandBuffer cmd = m_context->beginSingleTimeCommands();
    VkBufferImageCopy region{};
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageExtent = {m_extent.width, m_extent.height, 1};
    vkCmdCopyImageToBuffer(cmd, m_offscreenColor.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          readback.buffer, 1, &region);
    m_context->endSingleTimeCommands(cmd);

    rgba.resize(static_cast<usize>(size));
    std::memcpy(rgba.data(), readback.mapped, static_cast<usize>(size));
    width = m_extent.width;
    height = m_extent.height;
    destroyBuffer(*m_context, readback);
    return true;
}

} // namespace phx
