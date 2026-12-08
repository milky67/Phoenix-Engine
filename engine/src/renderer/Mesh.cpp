#include "phoenix/renderer/Mesh.hpp"

#include <cmath>

namespace phx {
namespace {

void computeBounds(MeshData& mesh) {
    mesh.bounds = AABB{};
    for (const auto& vertex : mesh.vertices) mesh.bounds.expand(vertex.position);
}

} // namespace

MeshData makeCubeMesh(f32 size) {
    MeshData mesh;
    const f32 h = size * 0.5f;
    struct Face {
        Vec3 normal;
        Vec3 u;
        Vec3 v;
    };
    const Face faces[6] = {
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},   // +Z
        {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}, // -Z
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},  // +X
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},  // -X
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},  // +Y
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},  // -Y
    };
    for (const auto& face : faces) {
        const u32 base = static_cast<u32>(mesh.vertices.size());
        const Vec3 center = face.normal * h;
        const Vec2 uvs[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        const Vec3 corners[4] = {face.u * -h + face.v * -h, face.u * h + face.v * -h,
                                face.u * h + face.v * h, face.u * -h + face.v * h};
        for (int i = 0; i < 4; ++i) {
            Vertex vertex;
            vertex.position = center + corners[i];
            vertex.normal = face.normal;
            vertex.uv = uvs[i];
            vertex.tangent = {face.u.x, face.u.y, face.u.z, 1.0f};
            mesh.vertices.push_back(vertex);
        }
        // Counter-clockwise when viewed from outside.
        mesh.indices.insert(mesh.indices.end(),
                            {base + 0, base + 1, base + 2, base + 2, base + 3, base + 0});
    }
    computeBounds(mesh);
    return mesh;
}

MeshData makeSphereMesh(f32 radius, u32 segments, u32 rings) {
    MeshData mesh;
    segments = segments < 3 ? 3 : segments;
    rings = rings < 2 ? 2 : rings;

    for (u32 ring = 0; ring <= rings; ++ring) {
        const f32 v = static_cast<f32>(ring) / static_cast<f32>(rings);
        const f32 phi = v * kPi; // 0..pi
        const f32 y = std::cos(phi);
        const f32 r = std::sin(phi);
        for (u32 seg = 0; seg <= segments; ++seg) {
            const f32 u = static_cast<f32>(seg) / static_cast<f32>(segments);
            const f32 theta = u * kTwoPi;
            const Vec3 normal{r * std::cos(theta), y, r * std::sin(theta)};
            Vertex vertex;
            vertex.position = normal * radius;
            vertex.normal = normal;
            vertex.uv = {u, v};
            vertex.tangent = {-std::sin(theta), 0.0f, std::cos(theta), 1.0f};
            mesh.vertices.push_back(vertex);
        }
    }
    const u32 stride = segments + 1;
    for (u32 ring = 0; ring < rings; ++ring) {
        for (u32 seg = 0; seg < segments; ++seg) {
            const u32 a = ring * stride + seg;
            const u32 b = a + stride;
            mesh.indices.insert(mesh.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    computeBounds(mesh);
    return mesh;
}

MeshData makePlaneMesh(f32 size, u32 subdivisions) {
    MeshData mesh;
    subdivisions = subdivisions < 1 ? 1 : subdivisions;
    const f32 half = size * 0.5f;
    const f32 step = size / static_cast<f32>(subdivisions);
    for (u32 z = 0; z <= subdivisions; ++z) {
        for (u32 x = 0; x <= subdivisions; ++x) {
            Vertex vertex;
            vertex.position = {-half + static_cast<f32>(x) * step, 0.0f,
                               -half + static_cast<f32>(z) * step};
            vertex.normal = {0, 1, 0};
            vertex.uv = {static_cast<f32>(x) / static_cast<f32>(subdivisions),
                         static_cast<f32>(z) / static_cast<f32>(subdivisions)};
            vertex.tangent = {1, 0, 0, 1};
            mesh.vertices.push_back(vertex);
        }
    }
    const u32 stride = subdivisions + 1;
    for (u32 z = 0; z < subdivisions; ++z) {
        for (u32 x = 0; x < subdivisions; ++x) {
            const u32 a = z * stride + x;
            const u32 b = a + stride;
            mesh.indices.insert(mesh.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    computeBounds(mesh);
    return mesh;
}

} // namespace phx
