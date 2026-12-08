#include "phoenix/physics/Cloth.hpp"

#include <algorithm>
#include <cmath>

namespace phx {
namespace {

// Deterministic hash-based noise for hair root placement.
f32 hashNoise(u32 i) {
    u32 x = i * 747796405u + 2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
    x = (x >> 22u) ^ x;
    return static_cast<f32>(x) / static_cast<f32>(~0u);
}

} // namespace

// ---------------------------------------------------------------------------
// Cloth
// ---------------------------------------------------------------------------
void Cloth::create(const ClothSettings& settings) {
    m_settings = settings;
    m_settings.resolutionX = std::max(m_settings.resolutionX, 2u);
    m_settings.resolutionY = std::max(m_settings.resolutionY, 2u);

    m_particles.clear();
    m_constraints.clear();
    m_restLengths.clear();

    const u32 resX = m_settings.resolutionX;
    const u32 resY = m_settings.resolutionY;
    m_particles.reserve(static_cast<usize>(resX) * resY);
    for (u32 y = 0; y < resY; ++y) {
        for (u32 x = 0; x < resX; ++x) {
            ClothParticle particle;
            particle.position = {
                (static_cast<f32>(x) / static_cast<f32>(resX - 1) - 0.5f) * m_settings.width,
                m_settings.height,
                (static_cast<f32>(y) / static_cast<f32>(resY - 1) - 0.5f) * m_settings.height};
            particle.previous = particle.position;
            m_particles.push_back(particle);
        }
    }

    const auto index = [resX](u32 x, u32 y) { return y * resX + x; };
    const auto addConstraint = [&](u32 a, u32 b, u32 type) {
        m_constraints.push_back({a, b, type});
        m_restLengths.push_back((m_particles[a].position - m_particles[b].position).length());
    };

    for (u32 y = 0; y < resY; ++y) {
        for (u32 x = 0; x < resX; ++x) {
            if (x + 1 < resX) addConstraint(index(x, y), index(x + 1, y), 0);
            if (y + 1 < resY) addConstraint(index(x, y), index(x, y + 1), 0);
            if (x + 1 < resX && y + 1 < resY) {
                addConstraint(index(x, y), index(x + 1, y + 1), 1);
                addConstraint(index(x + 1, y), index(x, y + 1), 1);
            }
            if (m_settings.bendingConstraints) {
                if (x + 2 < resX) addConstraint(index(x, y), index(x + 2, y), 2);
                if (y + 2 < resY) addConstraint(index(x, y), index(x, y + 2), 2);
            }
        }
    }
}

void Cloth::pinRow(u32 row) {
    const u32 resX = m_settings.resolutionX;
    const u32 resY = m_settings.resolutionY;
    if (row >= resY) return;
    for (u32 x = 0; x < resX; ++x) m_particles[static_cast<usize>(row) * resX + x].pinned = true;
}

void Cloth::pinCorners() {
    const u32 resX = m_settings.resolutionX;
    const u32 resY = m_settings.resolutionY;
    const auto top = static_cast<usize>(0) * resX;
    m_particles[top].pinned = true;
    m_particles[top + resX - 1].pinned = true;
    const auto bottom = static_cast<usize>(resY - 1) * resX;
    m_particles[bottom].pinned = true;
    m_particles[bottom + resX - 1].pinned = true;
}

void Cloth::addSphereCollider(const Vec3& center, f32 radius) {
    m_sphereColliders.push_back({center, radius});
}

void Cloth::clearColliders() { m_sphereColliders.clear(); }

void Cloth::update(f32 deltaSeconds) {
    if (m_particles.empty() || deltaSeconds <= 0.0f) return;
    const f32 dt = std::min(deltaSeconds, 1.0f / 30.0f);
    const f32 dt2 = dt * dt;

    // Verlet integration.
    for (ClothParticle& particle : m_particles) {
        if (particle.pinned) continue;
        const Vec3 velocity = (particle.position - particle.previous) * m_settings.damping;
        const Vec3 acceleration = m_settings.gravity + m_settings.wind;
        particle.previous = particle.position;
        particle.position += velocity + acceleration * dt2;
    }

    solveConstraints();

    for (u32 iteration = 0; iteration < 2; ++iteration) collide();
}

void Cloth::solveConstraints() {
    for (u32 iteration = 0; iteration < m_settings.constraintIterations; ++iteration) {
        for (usize i = 0; i < m_constraints.size(); ++i) {
            const auto& [aIndex, bIndex, type] = m_constraints[i];
            ClothParticle& a = m_particles[aIndex];
            ClothParticle& b = m_particles[bIndex];
            const Vec3 delta = b.position - a.position;
            const f32 distance = delta.length();
            if (distance < 1e-6f) continue;
            const f32 rest = m_restLengths[i];
            // Bending constraints are softer.
            const f32 stiffness = type == 2 ? 0.2f : 1.0f;
            const f32 correction = ((distance - rest) / distance) * 0.5f * stiffness;
            const Vec3 offset = delta * correction;
            if (!a.pinned) a.position += offset;
            if (!b.pinned) b.position -= offset;
        }
    }
}

void Cloth::collide() {
    for (ClothParticle& particle : m_particles) {
        if (particle.pinned) continue;
        for (const auto& [center, radius] : m_sphereColliders) {
            const Vec3 delta = particle.position - center;
            const f32 distance = delta.length();
            if (distance < radius && distance > 1e-6f) {
                particle.position = center + delta * (radius / distance);
            }
        }
    }
}

std::vector<u32> Cloth::triangleIndices() const {
    std::vector<u32> indices;
    const u32 resX = m_settings.resolutionX;
    const u32 resY = m_settings.resolutionY;
    indices.reserve(static_cast<usize>(resX - 1) * (resY - 1) * 6);
    for (u32 y = 0; y + 1 < resY; ++y) {
        for (u32 x = 0; x + 1 < resX; ++x) {
            const u32 a = y * resX + x;
            const u32 b = a + resX;
            indices.insert(indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    return indices;
}

AABB Cloth::bounds() const {
    AABB box;
    for (const auto& particle : m_particles) box.expand(particle.position);
    return box;
}

// ---------------------------------------------------------------------------
// Hair
// ---------------------------------------------------------------------------
void HairSimulation::create(const HairSettings& settings, const Vec3& rootCenter) {
    m_settings = settings;
    m_settings.strandCount = std::max(m_settings.strandCount, 1u);
    m_settings.segments = std::max(m_settings.segments, 2u);
    m_strands.clear();
    m_strands.reserve(m_settings.strandCount);

    for (u32 i = 0; i < m_settings.strandCount; ++i) {
        HairStrand strand;
        const f32 angle = hashNoise(i * 2) * kTwoPi;
        const f32 radius = hashNoise(i * 2 + 1) * m_settings.rootRadius;
        strand.root = rootCenter + Vec3{std::cos(angle) * radius, 0.0f, std::sin(angle) * radius};
        strand.position.resize(m_settings.segments + 1);
        strand.previous.resize(m_settings.segments + 1);
        for (u32 s = 0; s <= m_settings.segments; ++s) {
            const f32 t = static_cast<f32>(s) / static_cast<f32>(m_settings.segments);
            strand.position[s] = strand.root + Vec3{0.0f, -t * m_settings.length, 0.0f};
            strand.previous[s] = strand.position[s];
        }
        m_strands.push_back(std::move(strand));
    }
    m_simulatedStrands = m_settings.strandCount;
}

void HairSimulation::setLod(u32 maxStrands) {
    m_simulatedStrands = std::min(maxStrands, m_settings.strandCount);
}

void HairSimulation::addSphereCollider(const Vec3& center, f32 radius) {
    m_sphereColliders.push_back({center, radius});
}

void HairSimulation::update(f32 deltaSeconds) {
    if (m_strands.empty() || deltaSeconds <= 0.0f) return;
    const f32 dt = std::min(deltaSeconds, 1.0f / 30.0f);
    const f32 dt2 = dt * dt;
    const Vec3 acceleration = m_settings.gravity + m_settings.wind;

    for (u32 strandIndex = 0; strandIndex < m_simulatedStrands; ++strandIndex) {
        HairStrand& strand = m_strands[strandIndex];
        const usize count = strand.position.size();
        for (usize i = 0; i < count; ++i) {
            if (i == 0) { // root is pinned
                strand.position[0] = strand.root;
                strand.previous[0] = strand.root;
                continue;
            }
            const Vec3 velocity = (strand.position[i] - strand.previous[i]) * m_settings.damping;
            strand.previous[i] = strand.position[i];
            strand.position[i] += velocity + acceleration * dt2;
        }

        const f32 segmentLength = m_settings.length / static_cast<f32>(m_settings.segments);
        for (u32 iteration = 0; iteration < m_settings.constraintIterations; ++iteration) {
            strand.position[0] = strand.root;
            for (usize i = 0; i + 1 < count; ++i) {
                const Vec3 delta = strand.position[i + 1] - strand.position[i];
                const f32 distance = delta.length();
                if (distance < 1e-6f) continue;
                const f32 deltaLength = (distance - segmentLength) / distance;
                // Stiffness biases the correction toward the tip.
                const f32 rootWeight = 1.0f - m_settings.stiffness;
                strand.position[i] += delta * deltaLength * rootWeight;
                strand.position[i + 1] -= delta * deltaLength * (1.0f - rootWeight);
            }
            for (usize i = 1; i < count; ++i) {
                for (const auto& [center, radius] : m_sphereColliders) {
                    const Vec3 toParticle = strand.position[i] - center;
                    const f32 distance = toParticle.length();
                    if (distance < radius && distance > 1e-6f)
                        strand.position[i] = center + toParticle * (radius / distance);
                }
            }
        }
    }
}

} // namespace phx
