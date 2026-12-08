#pragma once

#include "phoenix/math/Math.hpp"

#include <vector>

namespace phx {

// CPU particle system with emitter, force fields and over-life interpolation.
// The GPU path (compute/instanced rendering) consumes this same state.

struct Particle {
    Vec3 position{};
    Vec3 velocity{};
    Vec4 color{1, 1, 1, 1};
    f32 size = 0.1f;
    f32 rotation = 0.0f;
    f32 age = 0.0f;
    f32 lifetime = 1.0f;
    bool alive = true;

    [[nodiscard]] f32 normalizedAge() const {
        return lifetime > 0.0f ? clamp(age / lifetime, 0.0f, 1.0f) : 1.0f;
    }
};

struct ParticleEmitterSettings {
    u32 maxParticles = 512;
    f32 spawnRate = 60.0f; // particles per second
    f32 lifetime = 2.0f;
    Vec3 spawnExtents{0.2f, 0.0f, 0.2f};
    Vec3 initialVelocity{0.0f, 2.0f, 0.0f};
    f32 velocitySpread = 1.0f;
    Vec4 startColor{1.0f, 0.8f, 0.3f, 1.0f};
    Vec4 endColor{1.0f, 0.1f, 0.05f, 0.0f};
    f32 startSize = 0.15f;
    f32 endSize = 0.0f;
    Vec3 gravity{0.0f, -9.81f, 0.0f};
    f32 drag = 0.0f;
};

struct Attractor {
    Vec3 position{};
    f32 strength = 5.0f;
    f32 radius = 5.0f;
};

class ParticleSystem {
public:
    void configure(const ParticleEmitterSettings& settings);
    void update(f32 deltaSeconds);
    void emitBurst(u32 count);
    void clear();

    void addAttractor(const Vec3& position, f32 strength, f32 radius);
    void clearAttractors();
    void setTurbulence(f32 strength) { m_turbulence = strength; }
    void setWind(const Vec3& wind) { m_wind = wind; }

    [[nodiscard]] const std::vector<Particle>& particles() const { return m_particles; }
    [[nodiscard]] usize aliveCount() const;
    [[nodiscard]] const ParticleEmitterSettings& settings() const { return m_settings; }
    [[nodiscard]] u64 totalSpawned() const { return m_totalSpawned; }

private:
    void spawnParticle();
    f32 random01();

    ParticleEmitterSettings m_settings;
    std::vector<Particle> m_particles;
    std::vector<Attractor> m_attractors;
    Vec3 m_wind{};
    f32 m_turbulence = 0.0f;
    f32 m_spawnAccumulator = 0.0f;
    f32 m_elapsed = 0.0f;
    u64 m_totalSpawned = 0;
    u32 m_rngState = 0x12345678u;
};

} // namespace phx
