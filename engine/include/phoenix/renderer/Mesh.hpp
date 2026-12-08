#pragma once

#include "phoenix/core/Types.hpp"
#include "phoenix/math/Math.hpp"

#include <vector>

namespace phx {

// Interleaved vertex format used by the mesh pipeline.
struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec2 uv;
    Vec4 tangent;
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<u32> indices;
    AABB bounds;

    [[nodiscard]] usize vertexCount() const { return vertices.size(); }
    [[nodiscard]] usize indexCount() const { return indices.size(); }
    [[nodiscard]] usize triangleCount() const { return indices.size() / 3; }
};

// Procedural primitives (unit-sized, centered at the origin).
MeshData makeCubeMesh(f32 size = 1.0f);
MeshData makeSphereMesh(f32 radius = 0.5f, u32 segments = 32, u32 rings = 16);
MeshData makePlaneMesh(f32 size = 1.0f, u32 subdivisions = 1);
MeshData makeQuadMesh(f32 size = 1.0f);
MeshData makeCylinderMesh(f32 radius = 0.5f, f32 height = 1.0f, u32 segments = 32);
MeshData makeCapsuleMesh(f32 radius = 0.4f, f32 height = 1.6f, u32 segments = 24,
                         u32 rings = 12);
MeshData makeTorusMesh(f32 majorRadius = 0.5f, f32 minorRadius = 0.2f,
                       u32 majorSegments = 32, u32 minorSegments = 16);

} // namespace phx
