#pragma once

#include "phoenix/math/Math.hpp"

#include <array>
#include <utility>
#include <vector>

namespace phx {

// ---------------------------------------------------------------------------
// Cloth: Verlet particle grid with structural, shear and bending constraints,
// pinning, sphere colliders and wind.
// ---------------------------------------------------------------------------
struct ClothSettings {
    u32 resolutionX = 16;
    u32 resolutionY = 16;
    f32 width = 2.0f;
    f32 height = 2.0f;
    Vec3 gravity{0.0f, -9.81f, 0.0f};
    Vec3 wind{};
    f32 damping = 0.98f;
    u32 constraintIterations = 8;
    bool bendingConstraints = true;
};

struct ClothParticle {
    Vec3 position{};
    Vec3 previous{};
    bool pinned = false;
};

class Cloth {
public:
    void create(const ClothSettings& settings);
    void update(f32 deltaSeconds);

    void pinRow(u32 row);
    void pinCorners();
    void setWind(const Vec3& wind) { m_settings.wind = wind; }
    void setGravity(const Vec3& gravity) { m_settings.gravity = gravity; }
    void addSphereCollider(const Vec3& center, f32 radius);
    void clearColliders();

    [[nodiscard]] const std::vector<ClothParticle>& particles() const { return m_particles; }
    [[nodiscard]] std::vector<u32> triangleIndices() const;
    [[nodiscard]] AABB bounds() const;
    [[nodiscard]] ClothSettings& settings() { return m_settings; }
    [[nodiscard]] const ClothSettings& settings() const { return m_settings; }
    [[nodiscard]] bool valid() const { return !m_particles.empty(); }

private:
    void solveConstraints();
    void collide();

    ClothSettings m_settings;
    std::vector<ClothParticle> m_particles;
    std::vector<std::array<u32, 3>> m_constraints; // a, b, type (0 structural, 1 shear, 2 bend)
    std::vector<f32> m_restLengths;
    std::vector<std::pair<Vec3, f32>> m_sphereColliders;
};

// ---------------------------------------------------------------------------
// Hair: bundles of strands simulated as chains with root pinning, stiffness,
// wind and simple sphere collision. LOD limits how many strands are simulated.
// ---------------------------------------------------------------------------
struct HairSettings {
    u32 strandCount = 16;
    u32 segments = 8;
    f32 length = 0.5f;
    f32 stiffness = 0.8f;
    f32 damping = 0.97f;
    Vec3 wind{};
    Vec3 gravity{0.0f, -9.81f, 0.0f};
    u32 constraintIterations = 4;
    f32 rootRadius = 0.1f;
};

struct HairStrand {
    std::vector<Vec3> position;
    std::vector<Vec3> previous;
    Vec3 root{};
};

class HairSimulation {
public:
    void create(const HairSettings& settings, const Vec3& rootCenter = {0, 2, 0});
    void update(f32 deltaSeconds);
    void setWind(const Vec3& wind) { m_settings.wind = wind; }
    // Only the first maxStrands are simulated; the rest keep their rest pose.
    void setLod(u32 maxStrands);
    void addSphereCollider(const Vec3& center, f32 radius);

    [[nodiscard]] const std::vector<HairStrand>& strands() const { return m_strands; }
    [[nodiscard]] u32 simulatedStrands() const { return m_simulatedStrands; }
    [[nodiscard]] const HairSettings& settings() const { return m_settings; }

private:
    HairSettings m_settings;
    std::vector<HairStrand> m_strands;
    std::vector<std::pair<Vec3, f32>> m_sphereColliders;
    u32 m_simulatedStrands = 0;
};

} // namespace phx
