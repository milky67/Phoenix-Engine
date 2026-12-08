#pragma once

#include "phoenix/platform/Window.hpp"
#include "phoenix/renderer/Mesh.hpp"
#include "phoenix/renderer/VulkanContext.hpp"
#include "phoenix/renderer/VulkanSwapchain.hpp"

#include <memory>
#include <string>
#include <vector>

namespace phx {

// Orbit camera used by the 3D viewport.
struct Camera {
    Vec3 target{0, 0, 0};
    f32 distance = 8.0f;
    f32 yaw = radians(45.0f);
    f32 pitch = radians(-30.0f);
    f32 fovY = radians(60.0f);
    f32 nearZ = 0.05f;
    f32 farZ = 500.0f;

    [[nodiscard]] Vec3 position() const;
    [[nodiscard]] Vec3 forward() const;
    [[nodiscard]] Mat4 view() const;
    [[nodiscard]] Mat4 projection(f32 aspect) const;
    [[nodiscard]] Mat4 viewProjection(f32 aspect) const;

    void orbit(Vec2 mouseDelta, f32 speed = 0.25f);
    void zoom(f32 wheelDelta);
    void pan(Vec2 mouseDelta, f32 viewportHeight);
    void focus(const Vec3& center, f32 radius);

    // Ray through a pixel (origin top-left, size in pixels).
    [[nodiscard]] Ray screenRay(Vec2 screenPos, Vec2 viewportSize) const;
};

// Ray in world space -> which part of the viewport was clicked.
struct PickResult {
    bool hit = false;
    f32 distance = 0.0f;
};

struct Light {
    Vec3 direction{-0.5f, -1.0f, -0.3f};
    Vec3 color{1.0f, 0.96f, 0.9f};
    f32 intensity = 3.0f;
    Vec3 ambient{0.12f, 0.13f, 0.16f};
};

enum class Primitive { Cube = 0, Sphere, Plane };
enum class GizmoMode { Translate, Rotate, Scale };

// Id of a GPU mesh. The three procedural primitives always exist at
// MeshId 0..2; createMesh() appends user meshes.
using MeshId = u32;
inline constexpr MeshId kPrimitiveCube = 0;
inline constexpr MeshId kPrimitiveSphere = 1;
inline constexpr MeshId kPrimitivePlane = 2;

struct RenderStats {
    u32 drawCalls = 0;
    u32 triangles = 0;
    u32 lineVertices = 0;
};

// High-level renderer: owns the Vulkan context, frame target and pipelines,
// and renders a 3D editor viewport (meshes, infinite-style grid, axes,
// selection boxes, gizmos) with a PBR directional light.
class Renderer {
public:
    struct Config {
        std::string appName = "Phoenix Engine";
        u32 width = 1280;
        u32 height = 720;
        bool vsync = true;
        bool headless = false;
        bool validation = false;
    };

    Renderer() = default;
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // Returns false when Vulkan is unavailable; the rest of the engine can
    // keep running. Check available() and lastError().
    bool init(const Config& config, Window* window);
    void shutdown();

    bool beginFrame(const Vec4& clearColor = {0.055f, 0.06f, 0.08f, 1.0f});
    void endFrame();

    void setCamera(const Camera& camera) { m_camera = camera; }
    [[nodiscard]] Camera& camera() { return m_camera; }
    [[nodiscard]] const Camera& camera() const { return m_camera; }
    void setLight(const Light& light) { m_light = light; }
    [[nodiscard]] const Light& light() const { return m_light; }

    // Queues a primitive for this frame.
    void drawPrimitive(Primitive primitive, const Mat4& model, const Vec4& color,
                       f32 metallic = 0.0f, f32 roughness = 0.6f);

    // Uploads a mesh to the GPU and returns its id (0 on failure).
    MeshId createMesh(const MeshData& mesh);
    void destroyMesh(MeshId id);
    void drawMesh(MeshId id, const Mat4& model, const Vec4& color, f32 metallic = 0.0f,
                  f32 roughness = 0.6f);
    [[nodiscard]] AABB meshBounds(MeshId id) const;
    void drawLine(const Vec3& a, const Vec3& b, const Vec4& color);
    void drawOverlayLine(const Vec3& a, const Vec3& b, const Vec4& color);

    // Viewport helpers.
    void drawGrid(const Camera& camera);
    void drawAxes(const Vec3& origin, f32 size);
    void drawAABB(const AABB& box, const Vec4& color, bool overlay = false);
    void drawGizmo(const Mat4& transform, GizmoMode mode, f32 scale);

    bool resize(u32 width, u32 height);
    bool readPixels(std::vector<u8>& rgba, u32& width, u32& height);

    [[nodiscard]] bool available() const { return m_available; }
    [[nodiscard]] bool headless() const { return m_frameTarget && m_frameTarget->headless(); }
    [[nodiscard]] VkExtent2D extent() const {
        return m_frameTarget ? m_frameTarget->extent() : VkExtent2D{};
    }
    [[nodiscard]] f32 aspect() const;
    [[nodiscard]] const RenderStats& stats() const { return m_stats; }
    [[nodiscard]] const std::string& lastError() const { return m_lastError; }
    [[nodiscard]] VulkanContext& context() { return m_context; }
    [[nodiscard]] VulkanSwapchain* frameTarget() { return m_frameTarget.get(); }
    [[nodiscard]] bool needsRecreate() const;
    bool recreateFrameTarget();

private:
    struct LineVertex {
        Vec3 position;
        Vec4 color;
    };
    struct MeshDraw {
        MeshId meshId;
        Mat4 model;
        Vec4 color;
        f32 metallic;
        f32 roughness;
    };
    struct GpuMesh {
        GpuBuffer vertexBuffer;
        GpuBuffer indexBuffer;
        u32 indexCount = 0;
        u32 vertexCount = 0;
        AABB bounds;
    };
    struct CameraUbo {
        Mat4 viewProj;
        Vec4 cameraPosition;
        Vec4 lightDirection;
        Vec4 lightColor;
        Vec4 ambient;
    };
    struct MeshPushConstants {
        Mat4 model;
        Vec4 color;
        Vec4 material; // x metallic, y roughness
    };

    bool createDescriptorResources();
    bool createPrimitiveMeshes();
    bool createPipelines();
    bool createLineBuffers();
    bool growLineBuffer(GpuBuffer& buffer, u64 requiredSize);
    void uploadLines();
    void recordMeshDraws(VkCommandBuffer commandBuffer);
    void recordLineDraws(VkCommandBuffer commandBuffer);
    void writeCameraUbo(u32 frameIndex);
    [[nodiscard]] u32 frameIndex() const { return m_frameIndex; }
    GpuMesh* meshFor(MeshId id);
    bool uploadMesh(const MeshData& mesh, GpuMesh& gpu);
    void destroyPipelines();
    void destroyMeshResources();

    Config m_config;
    Window* m_window = nullptr;
    VulkanContext m_context;
    std::unique_ptr<VulkanSwapchain> m_frameTarget;
    bool m_available = false;
    std::string m_lastError;

    Camera m_camera;
    Light m_light;

    VkDescriptorSetLayout m_descriptorSetLayout = VK_NULL_HANDLE;
    VkDescriptorPool m_descriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> m_descriptorSets;
    std::vector<GpuBuffer> m_uniformBuffers;
    CameraUbo m_cameraUbo{};

    VkPipelineLayout m_meshPipelineLayout = VK_NULL_HANDLE;
    VkPipeline m_meshPipeline = VK_NULL_HANDLE;
    VkPipelineLayout m_linePipelineLayout = VK_NULL_HANDLE;
    VkPipeline m_linePipeline = VK_NULL_HANDLE;
    VkPipeline m_overlayLinePipeline = VK_NULL_HANDLE;

    GpuMesh m_meshes[3];
    std::vector<GpuMesh> m_meshesDynamic; // ids >= 3

    std::vector<GpuBuffer> m_lineBuffers;
    std::vector<GpuBuffer> m_overlayLineBuffers;
    std::vector<LineVertex> m_lineVertices;
    std::vector<LineVertex> m_overlayLineVertices;

    std::vector<MeshDraw> m_meshDraws;
    RenderStats m_stats;

    VkCommandBuffer m_currentCommandBuffer = VK_NULL_HANDLE;
    u32 m_currentImageIndex = 0;
    u32 m_frameIndex = 0;
    bool m_frameActive = false;
};

} // namespace phx
