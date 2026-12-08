#pragma once

#include "phoenix/renderer/VulkanContext.hpp"
#include "phoenix/renderer/VulkanResources.hpp"

#include <vector>

namespace phx {

// Frame target: either a real swapchain (windowed) or a single offscreen
// color image (headless). Owns the render pass, depth buffer, framebuffers,
// per-frame command buffers and synchronization.
class VulkanSwapchain {
public:
    VulkanSwapchain() = default;
    ~VulkanSwapchain();
    VulkanSwapchain(const VulkanSwapchain&) = delete;
    VulkanSwapchain& operator=(const VulkanSwapchain&) = delete;

    bool init(VulkanContext& context, u32 width, u32 height, bool vsync);
    void shutdown();
    bool recreate(u32 width, u32 height);

    // Waits for the in-flight fence, acquires the next image, begins the
    // command buffer and the render pass (with `clearColor`).
    bool beginFrame(const Vec4& clearColor, VkCommandBuffer& commandBuffer, u32& imageIndex);
    void endFrame(VkCommandBuffer commandBuffer, u32 imageIndex);

    // Headless only: waits for rendering to finish and copies the image back
    // as tightly packed RGBA8 pixels.
    bool readPixels(std::vector<u8>& rgba, u32& width, u32& height);

    [[nodiscard]] VkRenderPass renderPass() const { return m_renderPass; }
    [[nodiscard]] VkExtent2D extent() const { return m_extent; }
    [[nodiscard]] VkFormat colorFormat() const { return m_colorFormat; }
    [[nodiscard]] VkFormat depthFormat() const { return m_depth.format; }
    [[nodiscard]] u32 imageCount() const { return static_cast<u32>(m_framebuffers.size()); }
    [[nodiscard]] bool headless() const { return m_headless; }
    [[nodiscard]] bool needsRecreate() const { return m_needsRecreate; }
    [[nodiscard]] u32 currentFrame() const { return m_currentFrame; }
    [[nodiscard]] VkCommandBuffer currentCommandBuffer() const {
        return m_commandBuffers.empty() ? VK_NULL_HANDLE : m_commandBuffers[m_currentFrame];
    }

private:
    bool createSwapchain();
    bool createOffscreen();
    bool createRenderPass();
    bool createDepthResources();
    bool createFramebuffers();
    bool createSyncObjects();
    bool createCommandBuffers();
    void destroyFrameResources();

    [[nodiscard]] VkSurfaceFormatKHR chooseSurfaceFormat() const;
    [[nodiscard]] VkPresentModeKHR choosePresentMode() const;
    [[nodiscard]] VkExtent2D chooseExtent(u32 width, u32 height) const;

    VulkanContext* m_context = nullptr;
    bool m_headless = true;
    bool m_vsync = true;
    u32 m_width = 0;
    u32 m_height = 0;
    bool m_needsRecreate = false;

    VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
    std::vector<VkImage> m_images;
    std::vector<VkImageView> m_imageViews;
    GpuImage m_offscreenColor;

    VkFormat m_colorFormat = VK_FORMAT_UNDEFINED;
    VkExtent2D m_extent{};
    GpuImage m_depth;
    VkRenderPass m_renderPass = VK_NULL_HANDLE;
    std::vector<VkFramebuffer> m_framebuffers;

    std::vector<VkCommandBuffer> m_commandBuffers;
    std::vector<VkSemaphore> m_imageAvailable;
    std::vector<VkSemaphore> m_renderFinished; // per swapchain image
    std::vector<VkFence> m_inFlight;

    u32 m_currentFrame = 0;
};

} // namespace phx
