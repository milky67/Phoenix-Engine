#include "phoenix/vfx/Particles.hpp"

#include <algorithm>
#include <cmath>

namespace phx {

f32 ParticleSystem::random01() {
    // xorshift32 - deterministic across platforms.
    u32 x = m_rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    m_rngState = x;
    return static_cast<f32>(x & 0xFFFFFF) / static_cast<f32>(0x1000000);
}

void ParticleSystem::configure(const ParticleEmitterSettings& settings) {
    m_settings = settings;
    m_particles.clear();
    m_particles.resize(settings.maxParticles);
    for (auto& particle : m_particles) particle.alive = false;
    m_spawnAccumulator = 0.0f;
}

void ParticleSystem::spawnParticle() {
    auto it = std::find_if(m_particles.begin(), m_particles.end(),
                          [](const Particle& p) { return !p.alive; });
    if (it == m_particles.end()) return;

    Particle& particle = *it;
    particle.alive = true;
    particle.age = 0.0f;
    particle.lifetime = m_settings.lifetime;
    particle.position = {
        (random01() * 2.0f - 1.0f) * m_settings.spawnExtents.x,
        (random01() * 2.0f - 1.0f) * m_settings.spawnExtents.y,
        (random01() * 2.0f - 1.0f) * m_settings.spawnExtents.z};
    particle.velocity = m_settings.initialVelocity +
                        Vec3{random01() * 2.0f - 1.0f, random01() * 2.0f - 1.0f,
                             random01() * 2.0f - 1.0f} *
                            m_settings.velocitySpread;
    particle.color = m_settings.startColor;
    particle.size = m_settings.startSize;
    particle.rotation = random01() * kTwoPi;
    ++m_totalSpawned;
}

void ParticleSystem::emitBurst(u32 count) {
    for (u32 i = 0; i < count; ++i) spawnParticle();
}

void ParticleSystem::addAttractor(const Vec3& position, f32 strength, f32 radius) {
    m_attractors.push_back({position, strength, radius});
}

void ParticleSystem::clearAttractors() { m_attractors.clear(); }

void ParticleSystem::clear() {
    for (auto& particle : m_particles) particle.alive = false;
    m_spawnAccumulator = 0.0f;
    m_elapsed = 0.0f;
}

void ParticleSystem::update(f32 deltaSeconds) {
    if (deltaSeconds <= 0.0f || m_particles.empty()) return;
    m_elapsed += deltaSeconds;

    // Spawn.
    m_spawnAccumulator += m_settings.spawnRate * deltaSeconds;
    while (m_spawnAccumulator >= 1.0f) {
        m_spawnAccumulator -= 1.0f;
        spawnParticle();
    }

    for (Particle& particle : m_particles) {
        if (!particle.alive) continue;
        particle.age += deltaSeconds;
        if (particle.age >= particle.lifetime) {
            particle.alive = false;
            continue;
        }

        Vec3 acceleration = m_settings.gravity + m_wind;
        for (const Attractor& attractor : m_attractors) {
            const Vec3 delta = attractor.position - particle.position;
            const f32 distance = delta.length();
            if (distance > 1e-3f && distance < attractor.radius) {
                acceleration += delta * (attractor.strength / distance);
            }
        }
        if (m_turbulence > 0.0f) {
            const f32 t = m_elapsed;
            acceleration += Vec3{std::sin(particle.position.y * 3.0f + t),
                                 std::cos(particle.position.x * 3.0f + t),
                                 std::sin(particle.position.z * 3.0f + t)} *
                            m_turbulence;
        }

        particle.velocity += acceleration * deltaSeconds;
        if (m_settings.drag > 0.0f)
            particle.velocity *= std::max(0.0f, 1.0f - m_settings.drag * deltaSeconds);
        particle.position += particle.velocity * deltaSeconds;

        const f32 t = particle.normalizedAge();
        particle.color = mix(m_settings.startColor, m_settings.endColor, t);
        particle.size = lerp(m_settings.startSize, m_settings.endSize, t);
        particle.rotation += deltaSeconds;
    }
}

usize ParticleSystem::aliveCount() const {
    return static_cast<usize>(
        std::count_if(m_particles.begin(), m_particles.end(),
                      [](const Particle& p) { return p.alive; }));
}

} // namespace phx
