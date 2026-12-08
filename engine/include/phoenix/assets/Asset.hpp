#pragma once

#include "phoenix/math/Math.hpp"
#include "phoenix/renderer/Mesh.hpp"

#include <string>
#include <vector>

namespace phx {

// PBR material imported from glTF/OBJ. Texture fields are source paths; GPU
// textures are created by the renderer when the material is first used.
struct Material {
    std::string name = "Material";
    Vec4 baseColor{1.0f, 1.0f, 1.0f, 1.0f};
    f32 metallic = 0.0f;
    f32 roughness = 0.6f;
    Vec3 emissive{};
    f32 opacity = 1.0f;
    std::string baseColorTexture;
    std::string normalTexture;
    std::string metallicRoughnessTexture;
    std::string emissiveTexture;
};

struct MeshAsset {
    std::string name;
    std::vector<Vertex> vertices;
    std::vector<u32> indices;
    AABB bounds;
    i32 materialIndex = -1;

    [[nodiscard]] usize triangleCount() const { return indices.size() / 3; }
};

struct ModelAsset {
    std::string name;
    std::string sourcePath;
    std::vector<MeshAsset> meshes;
    std::vector<Material> materials;

    [[nodiscard]] usize totalVertices() const {
        usize n = 0;
        for (const auto& mesh : meshes) n += mesh.vertices.size();
        return n;
    }
    [[nodiscard]] usize totalTriangles() const {
        usize n = 0;
        for (const auto& mesh : meshes) n += mesh.triangleCount();
        return n;
    }
};

struct TextureAsset {
    std::string name;
    std::string sourcePath;
    u32 width = 0;
    u32 height = 0;
    u32 channels = 4;
    std::vector<u8> pixels; // RGBA8, row-major, top row first

    [[nodiscard]] bool valid() const { return width > 0 && height > 0 && !pixels.empty(); }
};

} // namespace phx
