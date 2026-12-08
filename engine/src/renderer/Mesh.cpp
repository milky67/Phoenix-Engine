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
            mesh.indices.insert(mesh.indices.end(), {a, a + 1, b, a + 1, b + 1, b});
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

MeshData makeQuadMesh(f32 size) {
    MeshData mesh;
    const f32 h = size * 0.5f;
    const Vec3 positions[4] = {{-h, 0, -h}, {h, 0, -h}, {h, 0, h}, {-h, 0, h}};
    const Vec2 uvs[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int i = 0; i < 4; ++i) {
        Vertex vertex;
        vertex.position = positions[i];
        vertex.normal = {0, 1, 0};
        vertex.uv = uvs[i];
        vertex.tangent = {1, 0, 0, 1};
        mesh.vertices.push_back(vertex);
    }
    mesh.indices = {0, 1, 2, 2, 3, 0};
    computeBounds(mesh);
    return mesh;
}

MeshData makeCylinderMesh(f32 radius, f32 height, u32 segments) {
    MeshData mesh;
    segments = segments < 3 ? 3 : segments;
    const f32 half = height * 0.5f;

    // Side wall (duplicated vertices per ring for correct normals/uvs).
    for (u32 i = 0; i <= segments; ++i) {
        const f32 u = static_cast<f32>(i) / static_cast<f32>(segments);
        const f32 angle = u * kTwoPi;
        const f32 x = std::cos(angle);
        const f32 z = std::sin(angle);
        Vertex top;
        top.position = {x * radius, half, z * radius};
        top.normal = {x, 0, z};
        top.uv = {u, 0};
        top.tangent = {-z, 0, x, 1};
        mesh.vertices.push_back(top);
        Vertex bottom = top;
        bottom.position.y = -half;
        bottom.uv = {u, 1};
        mesh.vertices.push_back(bottom);
    }
    for (u32 i = 0; i < segments; ++i) {
        const u32 a = i * 2;
        mesh.indices.insert(mesh.indices.end(), {a, a + 2, a + 1, a + 1, a + 2, a + 3});
    }

    // Caps.
    for (int cap = 0; cap < 2; ++cap) {
        const f32 y = cap == 0 ? half : -half;
        const Vec3 normal = cap == 0 ? Vec3{0, 1, 0} : Vec3{0, -1, 0};
        const u32 center = static_cast<u32>(mesh.vertices.size());
        Vertex middle;
        middle.position = {0, y, 0};
        middle.normal = normal;
        middle.uv = {0.5f, 0.5f};
        middle.tangent = {1, 0, 0, 1};
        mesh.vertices.push_back(middle);
        for (u32 i = 0; i <= segments; ++i) {
            const f32 angle = static_cast<f32>(i) / static_cast<f32>(segments) * kTwoPi;
            Vertex rim;
            rim.position = {std::cos(angle) * radius, y, std::sin(angle) * radius};
            rim.normal = normal;
            rim.uv = {std::cos(angle) * 0.5f + 0.5f, std::sin(angle) * 0.5f + 0.5f};
            rim.tangent = {1, 0, 0, 1};
            mesh.vertices.push_back(rim);
        }
        for (u32 i = 0; i < segments; ++i) {
            if (cap == 0) // +Y cap: clockwise when seen from above in XZ
                mesh.indices.insert(mesh.indices.end(), {center, center + 2 + i, center + 1 + i});
            else
                mesh.indices.insert(mesh.indices.end(), {center, center + 1 + i, center + 2 + i});
        }
    }
    computeBounds(mesh);
    return mesh;
}

MeshData makeCapsuleMesh(f32 radius, f32 height, u32 segments, u32 rings) {
    MeshData mesh;
    segments = segments < 3 ? 3 : segments;
    rings = rings < 2 ? 2 : rings;
    const f32 halfBody = std::max((height - 2.0f * radius) * 0.5f, 0.0f);

    for (u32 ring = 0; ring <= rings; ++ring) {
        const f32 v = static_cast<f32>(ring) / static_cast<f32>(rings);
        const f32 phi = v * kPi;
        const f32 cosPhi = std::cos(phi);
        const f32 sinPhi = std::sin(phi);
        const f32 centerY = cosPhi >= 0.0f ? halfBody : -halfBody;
        for (u32 seg = 0; seg <= segments; ++seg) {
            const f32 u = static_cast<f32>(seg) / static_cast<f32>(segments);
            const f32 theta = u * kTwoPi;
            Vertex vertex;
            vertex.position = {sinPhi * std::cos(theta) * radius,
                               cosPhi * radius + centerY,
                               sinPhi * std::sin(theta) * radius};
            vertex.normal = {sinPhi * std::cos(theta), cosPhi, sinPhi * std::sin(theta)};
            vertex.uv = {u, v};
            vertex.tangent = {-std::sin(theta), 0, std::cos(theta), 1};
            mesh.vertices.push_back(vertex);
        }
    }
    const u32 stride = segments + 1;
    for (u32 ring = 0; ring < rings; ++ring) {
        for (u32 seg = 0; seg < segments; ++seg) {
            const u32 a = ring * stride + seg;
            const u32 b = a + stride;
            mesh.indices.insert(mesh.indices.end(), {a, a + 1, b, a + 1, b + 1, b});
        }
    }
    computeBounds(mesh);
    return mesh;
}

MeshData makeTorusMesh(f32 majorRadius, f32 minorRadius, u32 majorSegments,
                       u32 minorSegments) {
    MeshData mesh;
    majorSegments = majorSegments < 3 ? 3 : majorSegments;
    minorSegments = minorSegments < 3 ? 3 : minorSegments;

    for (u32 i = 0; i <= majorSegments; ++i) {
        const f32 u = static_cast<f32>(i) / static_cast<f32>(majorSegments);
        const f32 theta = u * kTwoPi;
        const Vec3 center{std::cos(theta) * majorRadius, 0.0f, std::sin(theta) * majorRadius};
        const Vec3 outward{std::cos(theta), 0.0f, std::sin(theta)};
        for (u32 j = 0; j <= minorSegments; ++j) {
            const f32 v = static_cast<f32>(j) / static_cast<f32>(minorSegments);
            const f32 phi = v * kTwoPi;
            Vertex vertex;
            vertex.normal = outward * std::cos(phi) + kAxisY * std::sin(phi);
            vertex.position = center + vertex.normal * minorRadius;
            vertex.uv = {u, v};
            vertex.tangent = {-std::sin(theta), 0, std::cos(theta), 1};
            mesh.vertices.push_back(vertex);
        }
    }
    const u32 stride = minorSegments + 1;
    for (u32 i = 0; i < majorSegments; ++i) {
        for (u32 j = 0; j < minorSegments; ++j) {
            const u32 a = i * stride + j;
            const u32 b = a + stride;
            mesh.indices.insert(mesh.indices.end(), {a, a + 1, b, a + 1, b + 1, b});
        }
    }
    computeBounds(mesh);
    return mesh;
}

} // namespace phx
