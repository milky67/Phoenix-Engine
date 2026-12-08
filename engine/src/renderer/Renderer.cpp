#include "phoenix/renderer/Renderer.hpp"

#include "phoenix/core/Log.hpp"
#include "phoenix/renderer/VulkanResources.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <span>

#ifdef PHX_HAS_EMBEDDED_SHADERS
#include "line_frag.spv.h"
#include "line_vert.spv.h"
#include "mesh_frag.spv.h"
#include "mesh_vert.spv.h"
#endif

namespace phx {
namespace {

#ifdef PHX_HAS_EMBEDDED_SHADERS
VkShaderModule createShaderModule(VkDevice device, std::span<const u32> code) {
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize = code.size() * sizeof(u32);
    ci.pCode = code.data();
    VkShaderModule module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(device, &ci, nullptr, &module) != VK_SUCCESS)
        return VK_NULL_HANDLE;
    return module;
}

VkPipelineShaderStageCreateInfo makeStage(VkShaderStageFlagBits stage,
                                         VkShaderModule module) {
    VkPipelineShaderStageCreateInfo ci{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
    ci.stage = stage;
    ci.module = module;
    ci.pName = "main";
    return ci;
}
#endif

} // namespace

Renderer::~Renderer() { shutdown(); }

bool Renderer::init(const Config& config, Window* window) {
    m_config = config;
    m_window = window;
    m_available = false;
    m_lastError.clear();

    VulkanConfig vkConfig;
    vkConfig.appName = config.appName;
    vkConfig.enableValidation = config.validation;
    vkConfig.width = config.width;
    vkConfig.height = config.height;

    if (!m_context.init(vkConfig, config.headless ? nullptr : window)) {
        m_lastError = "Vulkan initialization failed - see log for details";
        return false;
    }

    m_frameTarget = std::make_unique<VulkanSwapchain>();
    if (!m_frameTarget->init(m_context, config.width, config.height, config.vsync)) {
        m_lastError = "frame target creation failed";
        m_frameTarget.reset();
        return false;
    }

    if (!createDescriptorResources()) {
        m_lastError = "descriptor resources failed";
        return false;
    }
    if (!createPrimitiveMeshes()) {
        m_lastError = "primitive mesh creation failed";
        return false;
    }
    if (!createPipelines()) {
        m_lastError = "pipeline creation failed";
        return false;
    }
    if (!createLineBuffers()) {
        m_lastError = "line buffer creation failed";
        return false;
    }

    m_available = true;
    PHX_INFO("Renderer", "viewport renderer initialized");
    return true;
}

void Renderer::shutdown() {
    if (m_context.device() != VK_NULL_HANDLE) vkDeviceWaitIdle(m_context.device());

    destroyPipelines();
    destroyMeshResources();

    for (auto& buffer : m_lineBuffers) destroyBuffer(m_context, buffer);
    for (auto& buffer : m_overlayLineBuffers) destroyBuffer(m_context, buffer);
    m_lineBuffers.clear();
    m_overlayLineBuffers.clear();

    for (auto& buffer : m_uniformBuffers) destroyBuffer(m_context, buffer);
    m_uniformBuffers.clear();

    if (m_descriptorPool != VK_NULL_HANDLE) {
        vkDestroyDescriptorPool(m_context.device(), m_descriptorPool, nullptr);
        m_descriptorPool = VK_NULL_HANDLE;
    }
    if (m_descriptorSetLayout != VK_NULL_HANDLE) {
        vkDestroyDescriptorSetLayout(m_context.device(), m_descriptorSetLayout, nullptr);
        m_descriptorSetLayout = VK_NULL_HANDLE;
    }

    if (m_frameTarget) {
        m_frameTarget->shutdown();
        m_frameTarget.reset();
    }
    m_context.shutdown();
    m_available = false;
}

void Renderer::destroyPipelines() {
    VkDevice device = m_context.device();
    if (device == VK_NULL_HANDLE) return;
    if (m_meshPipeline != VK_NULL_HANDLE) vkDestroyPipeline(device, m_meshPipeline, nullptr);
    if (m_linePipeline != VK_NULL_HANDLE) vkDestroyPipeline(device, m_linePipeline, nullptr);
    if (m_overlayLinePipeline != VK_NULL_HANDLE)
        vkDestroyPipeline(device, m_overlayLinePipeline, nullptr);
    if (m_meshPipelineLayout != VK_NULL_HANDLE)
        vkDestroyPipelineLayout(device, m_meshPipelineLayout, nullptr);
    if (m_linePipelineLayout != VK_NULL_HANDLE)
        vkDestroyPipelineLayout(device, m_linePipelineLayout, nullptr);
    m_meshPipeline = VK_NULL_HANDLE;
    m_linePipeline = VK_NULL_HANDLE;
    m_overlayLinePipeline = VK_NULL_HANDLE;
    m_meshPipelineLayout = VK_NULL_HANDLE;
    m_linePipelineLayout = VK_NULL_HANDLE;
}

void Renderer::destroyMeshResources() {
    for (auto& mesh : m_meshes) {
        destroyBuffer(m_context, mesh.vertexBuffer);
        destroyBuffer(m_context, mesh.indexBuffer);
        mesh = {};
    }
    for (auto& mesh : m_meshesDynamic) {
        destroyBuffer(m_context, mesh.vertexBuffer);
        destroyBuffer(m_context, mesh.indexBuffer);
    }
    m_meshesDynamic.clear();
}

bool Renderer::createDescriptorResources() {
    VkDescriptorSetLayoutBinding binding{};
    binding.binding = 0;
    binding.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    binding.descriptorCount = 1;
    binding.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo layoutCi{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    layoutCi.bindingCount = 1;
    layoutCi.pBindings = &binding;
    PHX_VK_CHECK(vkCreateDescriptorSetLayout(m_context.device(), &layoutCi, nullptr,
                                            &m_descriptorSetLayout));

    VkDescriptorPoolSize poolSize{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, vk::kMaxFramesInFlight};
    VkDescriptorPoolCreateInfo poolCi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    poolCi.maxSets = vk::kMaxFramesInFlight;
    poolCi.poolSizeCount = 1;
    poolCi.pPoolSizes = &poolSize;
    PHX_VK_CHECK(
        vkCreateDescriptorPool(m_context.device(), &poolCi, nullptr, &m_descriptorPool));

    std::array<VkDescriptorSetLayout, vk::kMaxFramesInFlight> layouts{};
    layouts.fill(m_descriptorSetLayout);
    VkDescriptorSetAllocateInfo allocCi{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    allocCi.descriptorPool = m_descriptorPool;
    allocCi.descriptorSetCount = vk::kMaxFramesInFlight;
    allocCi.pSetLayouts = layouts.data();
    m_descriptorSets.resize(vk::kMaxFramesInFlight);
    PHX_VK_CHECK(vkAllocateDescriptorSets(m_context.device(), &allocCi, m_descriptorSets.data()));

    m_uniformBuffers.resize(vk::kMaxFramesInFlight);
    for (u32 i = 0; i < vk::kMaxFramesInFlight; ++i) {
        if (!createBuffer(m_context, sizeof(CameraUbo), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                              VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          m_uniformBuffers[i])) {
            return false;
        }
        VkDescriptorBufferInfo bufferInfo{m_uniformBuffers[i].buffer, 0, sizeof(CameraUbo)};
        VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        write.dstSet = m_descriptorSets[i];
        write.dstBinding = 0;
        write.descriptorCount = 1;
        write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        write.pBufferInfo = &bufferInfo;
        vkUpdateDescriptorSets(m_context.device(), 1, &write, 0, nullptr);
    }
    return true;
}

bool Renderer::uploadMesh(const MeshData& meshData, GpuMesh& gpu) {
    const u64 vertexSize = meshData.vertices.size() * sizeof(Vertex);
    if (!createBuffer(m_context, vertexSize,
                      VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, gpu.vertexBuffer))
        return false;
    if (!uploadBuffer(m_context, gpu.vertexBuffer, meshData.vertices.data(), vertexSize))
        return false;

    const u64 indexSize = meshData.indices.size() * sizeof(u32);
    if (!createBuffer(m_context, indexSize,
                      VK_BUFFER_USAGE_TRANSFER_DST_BIT | VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                      VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, gpu.indexBuffer))
        return false;
    if (!uploadBuffer(m_context, gpu.indexBuffer, meshData.indices.data(), indexSize))
        return false;

    gpu.indexCount = static_cast<u32>(meshData.indices.size());
    gpu.vertexCount = static_cast<u32>(meshData.vertices.size());
    gpu.bounds = meshData.bounds;
    return true;
}

bool Renderer::createPrimitiveMeshes() {
    const std::array<MeshData, 3> data = {makeCubeMesh(1.0f), makeSphereMesh(0.5f, 48, 24),
                                         makePlaneMesh(1.0f, 4)};
    for (usize i = 0; i < data.size(); ++i) {
        if (!uploadMesh(data[i], m_meshes[i])) return false;
    }
    return true;
}

MeshId Renderer::createMesh(const MeshData& mesh) {
    if (mesh.vertices.empty() || mesh.indices.empty()) return 0;
    GpuMesh gpu;
    if (!uploadMesh(mesh, gpu)) {
        destroyBuffer(m_context, gpu.vertexBuffer);
        destroyBuffer(m_context, gpu.indexBuffer);
        return 0;
    }
    m_meshesDynamic.push_back(gpu);
    return static_cast<MeshId>(3 + (m_meshesDynamic.size() - 1));
}

void Renderer::destroyMesh(MeshId id) {
    GpuMesh* mesh = meshFor(id);
    if (!mesh || id < 3) return;
    destroyBuffer(m_context, mesh->vertexBuffer);
    destroyBuffer(m_context, mesh->indexBuffer);
    mesh->indexCount = 0;
    mesh->vertexCount = 0;
}

AABB Renderer::meshBounds(MeshId id) const {
    if (id < 3) return m_meshes[id].bounds;
    const usize index = id - 3;
    if (index >= m_meshesDynamic.size()) return {};
    return m_meshesDynamic[index].bounds;
}

Renderer::GpuMesh* Renderer::meshFor(MeshId id) {
    if (id < 3) return &m_meshes[id];
    const usize index = id - 3;
    if (index >= m_meshesDynamic.size()) return nullptr;
    return &m_meshesDynamic[index];
}

bool Renderer::createPipelines() {
#ifdef PHX_HAS_EMBEDDED_SHADERS
    VkDevice device = m_context.device();
    const VkShaderModule meshVert = createShaderModule(device, shaders::mesh_vert());
    const VkShaderModule meshFrag = createShaderModule(device, shaders::mesh_frag());
    const VkShaderModule lineVert = createShaderModule(device, shaders::line_vert());
    const VkShaderModule lineFrag = createShaderModule(device, shaders::line_frag());
    if (meshVert == VK_NULL_HANDLE || meshFrag == VK_NULL_HANDLE || lineVert == VK_NULL_HANDLE ||
        lineFrag == VK_NULL_HANDLE) {
        PHX_ERROR("Renderer", "failed to create shader modules");
        return false;
    }

    // Mesh pipeline layout with per-object push constants.
    VkPushConstantRange pushRange{};
    pushRange.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
    pushRange.size = sizeof(MeshPushConstants);

    VkPipelineLayoutCreateInfo layoutCi{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    layoutCi.setLayoutCount = 1;
    layoutCi.pSetLayouts = &m_descriptorSetLayout;
    layoutCi.pushConstantRangeCount = 1;
    layoutCi.pPushConstantRanges = &pushRange;
    if (vkCreatePipelineLayout(device, &layoutCi, nullptr, &m_meshPipelineLayout) != VK_SUCCESS) {
        PHX_ERROR("Renderer", "mesh pipeline layout creation failed");
        return false;
    }

    layoutCi.pushConstantRangeCount = 0;
    layoutCi.pPushConstantRanges = nullptr;
    if (vkCreatePipelineLayout(device, &layoutCi, nullptr, &m_linePipelineLayout) !=
        VK_SUCCESS) {
        PHX_ERROR("Renderer", "line pipeline layout creation failed");
        return false;
    }

    const VkRenderPass renderPass = m_frameTarget->renderPass();

    auto buildPipeline = [&](VkPipelineLayout layout, VkShaderModule vertexShader,
                             VkShaderModule fragmentShader, bool meshInput,
                             VkPrimitiveTopology topology, VkCullModeFlags cullMode,
                             bool depthTest, bool depthWrite, bool blending,
                             VkPipeline& pipeline) -> bool {
        VkPipelineShaderStageCreateInfo stages[2] = {
            makeStage(VK_SHADER_STAGE_VERTEX_BIT, vertexShader),
            makeStage(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader)};

        VkVertexInputBindingDescription binding{};
        std::vector<VkVertexInputAttributeDescription> attributes;
        if (meshInput) {
            binding = {0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
            attributes = {
                {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, position)},
                {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)},
                {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(Vertex, uv)},
                {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex, tangent)},
            };
        } else {
            binding = {0, sizeof(LineVertex), VK_VERTEX_INPUT_RATE_VERTEX};
            attributes = {
                {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(LineVertex, position)},
                {1, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(LineVertex, color)},
            };
        }

        VkPipelineVertexInputStateCreateInfo vertexInput{
            VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        vertexInput.vertexBindingDescriptionCount = 1;
        vertexInput.pVertexBindingDescriptions = &binding;
        vertexInput.vertexAttributeDescriptionCount = static_cast<u32>(attributes.size());
        vertexInput.pVertexAttributeDescriptions = attributes.data();

        VkPipelineInputAssemblyStateCreateInfo inputAssembly{
            VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        inputAssembly.topology = topology;

        // Viewport and scissor are dynamic: resizing needs no pipeline rebuild.
        VkPipelineViewportStateCreateInfo viewportState{
            VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewportState.viewportCount = 1;
        viewportState.scissorCount = 1;

        VkPipelineRasterizationStateCreateInfo rasterizer{
            VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
        rasterizer.cullMode = cullMode;
        rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        rasterizer.lineWidth = 1.0f;

        VkPipelineMultisampleStateCreateInfo multisampling{
            VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

        VkPipelineDepthStencilStateCreateInfo depthStencil{
            VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depthStencil.depthTestEnable = depthTest ? VK_TRUE : VK_FALSE;
        depthStencil.depthWriteEnable = depthWrite ? VK_TRUE : VK_FALSE;
        depthStencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;

        VkPipelineColorBlendAttachmentState blendAttachment{};
        blendAttachment.colorWriteMask = 0xF;
        blendAttachment.blendEnable = blending ? VK_TRUE : VK_FALSE;
        blendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        blendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.colorBlendOp = VK_BLEND_OP_ADD;
        blendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        blendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        blendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

        VkPipelineColorBlendStateCreateInfo colorBlending{
            VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        colorBlending.attachmentCount = 1;
        colorBlending.pAttachments = &blendAttachment;

        const VkDynamicState dynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT,
                                                VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dynamicState{
            VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamicState.dynamicStateCount = 2;
        dynamicState.pDynamicStates = dynamicStates;

        VkGraphicsPipelineCreateInfo ci{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        ci.stageCount = 2;
        ci.pStages = stages;
        ci.pVertexInputState = &vertexInput;
        ci.pInputAssemblyState = &inputAssembly;
        ci.pViewportState = &viewportState;
        ci.pRasterizationState = &rasterizer;
        ci.pMultisampleState = &multisampling;
        ci.pDepthStencilState = &depthStencil;
        ci.pColorBlendState = &colorBlending;
        ci.pDynamicState = &dynamicState;
        ci.layout = layout;
        ci.renderPass = renderPass;
        ci.subpass = 0;

        const VkResult result =
            vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &ci, nullptr, &pipeline);
        if (result != VK_SUCCESS) {
            PHX_ERROR("Renderer", "pipeline creation failed: " << vk::resultString(result));
            return false;
        }
        return true;
    };

    bool ok = true;
    ok = ok && buildPipeline(m_meshPipelineLayout, meshVert, meshFrag, true,
                             VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_CULL_MODE_BACK_BIT, true,
                             true, false, m_meshPipeline);
    ok = ok && buildPipeline(m_linePipelineLayout, lineVert, lineFrag, false,
                             VK_PRIMITIVE_TOPOLOGY_LINE_LIST, VK_CULL_MODE_NONE, true, true, true,
                             m_linePipeline);
    ok = ok && buildPipeline(m_linePipelineLayout, lineVert, lineFrag, false,
                             VK_PRIMITIVE_TOPOLOGY_LINE_LIST, VK_CULL_MODE_NONE, false, false,
                             true, m_overlayLinePipeline);

    vkDestroyShaderModule(device, meshVert, nullptr);
    vkDestroyShaderModule(device, meshFrag, nullptr);
    vkDestroyShaderModule(device, lineVert, nullptr);
    vkDestroyShaderModule(device, lineFrag, nullptr);
    return ok;
#else
    m_lastError = "shaders were not compiled (glslangValidator missing at build time)";
    PHX_ERROR("Renderer", m_lastError);
    return false;
#endif
}

bool Renderer::createLineBuffers() {
    constexpr u64 kInitialLineBytes = 64 * 1024 * sizeof(LineVertex);
    m_lineBuffers.resize(vk::kMaxFramesInFlight);
    m_overlayLineBuffers.resize(vk::kMaxFramesInFlight);
    for (u32 i = 0; i < vk::kMaxFramesInFlight; ++i) {
        if (!createBuffer(m_context, kInitialLineBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                              VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          m_lineBuffers[i]))
            return false;
        if (!createBuffer(m_context, kInitialLineBytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                              VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                          m_overlayLineBuffers[i]))
            return false;
    }
    return true;
}

bool Renderer::growLineBuffer(GpuBuffer& buffer, u64 requiredSize) {
    if (buffer.size >= requiredSize) return true;
    u64 newSize = buffer.size == 0 ? requiredSize : buffer.size;
    while (newSize < requiredSize) newSize *= 2;
    destroyBuffer(m_context, buffer);
    return createBuffer(m_context, newSize, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                            VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                        buffer);
}

bool Renderer::beginFrame(const Vec4& clearColor) {
    if (!m_available || !m_frameTarget) return false;
    if (m_frameTarget->needsRecreate() && !recreateFrameTarget()) return false;

    m_meshDraws.clear();
    m_lineVertices.clear();
    m_overlayLineVertices.clear();
    m_stats = {};

    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    u32 imageIndex = 0;
    if (!m_frameTarget->beginFrame(clearColor, commandBuffer, imageIndex)) return false;

    m_currentCommandBuffer = commandBuffer;
    m_currentImageIndex = imageIndex;
    m_frameIndex = m_frameTarget->currentFrame();
    writeCameraUbo(m_frameIndex);

    VkViewport viewport{0.0f, 0.0f, static_cast<f32>(m_frameTarget->extent().width),
                        static_cast<f32>(m_frameTarget->extent().height), 0.0f, 1.0f};
    VkRect2D scissor{{0, 0}, m_frameTarget->extent()};
    vkCmdSetViewport(m_currentCommandBuffer, 0, 1, &viewport);
    vkCmdSetScissor(m_currentCommandBuffer, 0, 1, &scissor);
    m_frameActive = true;
    return true;
}

void Renderer::endFrame() {
    if (!m_frameActive || m_currentCommandBuffer == VK_NULL_HANDLE) return;

    uploadLines();
    recordMeshDraws(m_currentCommandBuffer);
    recordLineDraws(m_currentCommandBuffer);

    m_frameTarget->endFrame(m_currentCommandBuffer, m_currentImageIndex);
    m_currentCommandBuffer = VK_NULL_HANDLE;
    m_frameActive = false;
}

void Renderer::writeCameraUbo(u32 frame) {
    m_cameraUbo.viewProj = m_camera.viewProjection(aspect());
    m_cameraUbo.cameraPosition = Vec4{m_camera.position(), 1.0f};
    m_cameraUbo.lightDirection = Vec4{m_light.direction.normalized(), m_light.intensity};
    m_cameraUbo.lightColor = Vec4{m_light.color, 1.0f};
    m_cameraUbo.ambient = Vec4{m_light.ambient, 1.0f};
    std::memcpy(m_uniformBuffers[frame].mapped, &m_cameraUbo, sizeof(CameraUbo));
}

void Renderer::uploadLines() {
    auto upload = [this](std::vector<GpuBuffer>& buffers, const std::vector<LineVertex>& vertices) {
        const u64 bytes = vertices.size() * sizeof(LineVertex);
        if (bytes == 0) return;
        GpuBuffer& buffer = buffers[m_frameIndex];
        if (!growLineBuffer(buffer, bytes)) {
            PHX_ERROR("Renderer", "line buffer grow failed");
            return;
        }
        std::memcpy(buffer.mapped, vertices.data(), static_cast<usize>(bytes));
    };
    upload(m_lineBuffers, m_lineVertices);
    upload(m_overlayLineBuffers, m_overlayLineVertices);
}

void Renderer::recordMeshDraws(VkCommandBuffer commandBuffer) {
    if (m_meshDraws.empty()) return;
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_meshPipeline);
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, m_meshPipelineLayout,
                           0, 1, &m_descriptorSets[m_frameIndex], 0, nullptr);

    for (const MeshDraw& draw : m_meshDraws) {
        GpuMesh* mesh = meshFor(draw.meshId);
        if (!mesh || mesh->indexCount == 0) continue;
        const VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, &mesh->vertexBuffer.buffer, &offset);
        vkCmdBindIndexBuffer(commandBuffer, mesh->indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);

        MeshPushConstants push{draw.model, draw.color,
                               Vec4{draw.metallic, draw.roughness, 0.0f, 0.0f}};
        vkCmdPushConstants(commandBuffer, m_meshPipelineLayout,
                           VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0,
                           sizeof(push), &push);
        vkCmdDrawIndexed(commandBuffer, mesh->indexCount, 1, 0, 0, 0);
        ++m_stats.drawCalls;
        m_stats.triangles += mesh->indexCount / 3;
    }
}

void Renderer::recordLineDraws(VkCommandBuffer commandBuffer) {
    auto drawLines = [&](VkPipeline pipeline, const GpuBuffer& buffer, usize vertexCount) {
        if (vertexCount == 0) return;
        vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                               m_linePipelineLayout, 0, 1, &m_descriptorSets[m_frameIndex], 0,
                               nullptr);
        const VkDeviceSize offset = 0;
        vkCmdBindVertexBuffers(commandBuffer, 0, 1, &buffer.buffer, &offset);
        vkCmdDraw(commandBuffer, static_cast<u32>(vertexCount), 1, 0, 0);
        ++m_stats.drawCalls;
    };
    drawLines(m_linePipeline, m_lineBuffers[m_frameIndex], m_lineVertices.size());
    drawLines(m_overlayLinePipeline, m_overlayLineBuffers[m_frameIndex],
              m_overlayLineVertices.size());
    m_stats.lineVertices = static_cast<u32>(m_lineVertices.size() + m_overlayLineVertices.size());
}

void Renderer::drawPrimitive(Primitive primitive, const Mat4& model, const Vec4& color,
                             f32 metallic, f32 roughness) {
    drawMesh(static_cast<MeshId>(primitive), model, color, metallic, roughness);
}

void Renderer::drawMesh(MeshId id, const Mat4& model, const Vec4& color, f32 metallic,
                        f32 roughness) {
    if (!meshFor(id)) return;
    m_meshDraws.push_back({id, model, color, metallic, roughness});
}

void Renderer::drawLine(const Vec3& a, const Vec3& b, const Vec4& color) {
    m_lineVertices.push_back({a, color});
    m_lineVertices.push_back({b, color});
}

void Renderer::drawOverlayLine(const Vec3& a, const Vec3& b, const Vec4& color) {
    m_overlayLineVertices.push_back({a, color});
    m_overlayLineVertices.push_back({b, color});
}

void Renderer::drawGrid(const Camera& camera) {
    constexpr int kExtent = 40;
    const Vec3 focus = camera.target;
    const f32 centerX = std::round(focus.x);
    const f32 centerZ = std::round(focus.z);

    for (int i = -kExtent; i <= kExtent; ++i) {
        const f32 t = 1.0f - static_cast<f32>(std::abs(i)) / static_cast<f32>(kExtent);
        const f32 alpha = clamp(t, 0.0f, 1.0f);
        const f32 offset = static_cast<f32>(i);
        const bool major = i % 10 == 0;
        const bool xAxis = i == 0;

        // Along X (z = centerZ + i): red when it is the X axis.
        Vec4 color = xAxis ? Vec4{0.85f, 0.25f, 0.25f, 0.95f}
                           : (major ? Vec4{0.55f, 0.56f, 0.6f, alpha * 0.9f}
                                    : Vec4{0.38f, 0.39f, 0.43f, alpha * 0.55f});
        drawLine({centerX - static_cast<f32>(kExtent), 0.0f, centerZ + offset},
                 {centerX + static_cast<f32>(kExtent), 0.0f, centerZ + offset}, color);

        // Along Z (x = centerX + i): blue when it is the Z axis.
        color = xAxis ? Vec4{0.25f, 0.4f, 0.9f, 0.95f}
                      : (major ? Vec4{0.55f, 0.56f, 0.6f, alpha * 0.9f}
                               : Vec4{0.38f, 0.39f, 0.43f, alpha * 0.55f});
        drawLine({centerX + offset, 0.0f, centerZ - static_cast<f32>(kExtent)},
                 {centerX + offset, 0.0f, centerZ + static_cast<f32>(kExtent)}, color);
    }
}

void Renderer::drawAxes(const Vec3& origin, f32 size) {
    drawLine(origin, origin + kAxisX * size, {0.95f, 0.25f, 0.25f, 1.0f});
    drawLine(origin, origin + kAxisY * size, {0.3f, 0.9f, 0.3f, 1.0f});
    drawLine(origin, origin + kAxisZ * size, {0.3f, 0.45f, 0.95f, 1.0f});
}

void Renderer::drawAABB(const AABB& box, const Vec4& color, bool overlay) {
    if (!box.valid()) return;
    const auto line = [&](const Vec3& a, const Vec3& b) {
        if (overlay)
            drawOverlayLine(a, b, color);
        else
            drawLine(a, b, color);
    };
    const Vec3 corners[8] = {
        {box.min.x, box.min.y, box.min.z}, {box.max.x, box.min.y, box.min.z},
        {box.max.x, box.max.y, box.min.z}, {box.min.x, box.max.y, box.min.z},
        {box.min.x, box.min.y, box.max.z}, {box.max.x, box.min.y, box.max.z},
        {box.max.x, box.max.y, box.max.z}, {box.min.x, box.max.y, box.max.z},
    };
    constexpr int edges[12][2] = {{0, 1}, {1, 2}, {2, 3}, {3, 0}, {4, 5}, {5, 6},
                                 {6, 7}, {7, 4}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (const auto& edge : edges) line(corners[edge[0]], corners[edge[1]]);
}

void Renderer::drawGizmo(const Mat4& transform, GizmoMode mode, f32 scale) {
    const Vec3 origin = transform.translation();
    const Vec3 axes[3] = {
        Vec3{transform.at(0, 0), transform.at(1, 0), transform.at(2, 0)}.normalized(),
        Vec3{transform.at(0, 1), transform.at(1, 1), transform.at(2, 1)}.normalized(),
        Vec3{transform.at(0, 2), transform.at(1, 2), transform.at(2, 2)}.normalized(),
    };
    const Vec4 colors[3] = {{0.95f, 0.25f, 0.25f, 1.0f},
                           {0.3f, 0.9f, 0.3f, 1.0f},
                           {0.3f, 0.45f, 0.95f, 1.0f}};

    for (int axis = 0; axis < 3; ++axis) {
        const Vec3& dir = axes[axis];
        const Vec3 tip = origin + dir * scale;
        const Vec4& color = colors[axis];

        if (mode == GizmoMode::Translate) {
            drawOverlayLine(origin, tip, color);
            // Arrowhead as a small wire box at the tip.
            const Vec3 side = dir.cross(std::abs(dir.y) > 0.9f ? kAxisX : kAxisY).normalized();
            const Vec3 up = dir.cross(side).normalized();
            const f32 head = scale * 0.08f;
            drawOverlayLine(tip, tip - dir * head * 2.0f + side * head, color);
            drawOverlayLine(tip, tip - dir * head * 2.0f - side * head, color);
            drawOverlayLine(tip, tip - dir * head * 2.0f + up * head, color);
            drawOverlayLine(tip, tip - dir * head * 2.0f - up * head, color);
        } else if (mode == GizmoMode::Rotate) {
            const Vec3 u = axes[(axis + 1) % 3];
            const Vec3 v = axes[(axis + 2) % 3];
            constexpr int kSegments = 48;
            Vec3 previous = origin + u * scale;
            for (int s = 1; s <= kSegments; ++s) {
                const f32 angle = kTwoPi * static_cast<f32>(s) / static_cast<f32>(kSegments);
                const Vec3 point = origin + (u * std::cos(angle) + v * std::sin(angle)) * scale;
                drawOverlayLine(previous, point, color);
                previous = point;
            }
        } else { // Scale
            drawOverlayLine(origin, tip, color);
            const f32 handle = scale * 0.05f;
            AABB cube;
            cube.expand(tip - Vec3{handle});
            cube.expand(tip + Vec3{handle});
            drawAABB(cube, color, true);
        }
    }
}

bool Renderer::resize(u32 width, u32 height) {
    m_config.width = std::max(width, 1u);
    m_config.height = std::max(height, 1u);
    if (!m_frameTarget) return false;
    return m_frameTarget->recreate(m_config.width, m_config.height);
}

bool Renderer::readPixels(std::vector<u8>& rgba, u32& width, u32& height) {
    if (!m_frameTarget) return false;
    return m_frameTarget->readPixels(rgba, width, height);
}

f32 Renderer::aspect() const {
    if (m_frameTarget && m_frameTarget->extent().height > 0) {
        return static_cast<f32>(m_frameTarget->extent().width) /
               static_cast<f32>(m_frameTarget->extent().height);
    }
    return m_config.height > 0 ? static_cast<f32>(m_config.width) /
                                    static_cast<f32>(m_config.height)
                              : 1.0f;
}

bool Renderer::needsRecreate() const { return m_frameTarget && m_frameTarget->needsRecreate(); }

bool Renderer::recreateFrameTarget() {
    if (!m_frameTarget) return false;
    return m_frameTarget->recreate(m_config.width, m_config.height);
}

} // namespace phx
