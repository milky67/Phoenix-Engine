#include "phoenix/world/World.hpp"

#include <algorithm>
#include <cmath>

namespace phx {
namespace {

u32 hash2(u32 seed, i32 x, i32 z) {
    u32 h = seed;
    h ^= static_cast<u32>(x) * 0x8DA6B343u;
    h ^= static_cast<u32>(z) * 0xD8163841u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

f32 valueNoise(u32 seed, f32 x, f32 z) {
    const i32 x0 = static_cast<i32>(std::floor(x));
    const i32 z0 = static_cast<i32>(std::floor(z));
    const f32 fx = x - static_cast<f32>(x0);
    const f32 fz = z - static_cast<f32>(z0);
    const f32 sx = fx * fx * (3.0f - 2.0f * fx);
    const f32 sz = fz * fz * (3.0f - 2.0f * fz);

    const auto randomAt = [seed](i32 ix, i32 iz) {
        return static_cast<f32>(hash2(seed, ix, iz) & 0xFFFFu) / 65535.0f;
    };
    const f32 v00 = randomAt(x0, z0);
    const f32 v10 = randomAt(x0 + 1, z0);
    const f32 v01 = randomAt(x0, z0 + 1);
    const f32 v11 = randomAt(x0 + 1, z0 + 1);
    return lerp(lerp(v00, v10, sx), lerp(v01, v11, sx), sz);
}

} // namespace

// ---------------------------------------------------------------------------
// Terrain
// ---------------------------------------------------------------------------
void Terrain::create(u32 resolution, f32 worldSize, f32 maxHeight) {
    m_resolution = std::max(resolution, 2u);
    m_worldSize = std::max(worldSize, 1.0f);
    m_maxHeight = maxHeight;
    m_heights.assign(static_cast<usize>(m_resolution) * m_resolution, 0.0f);
}

void Terrain::setHeight(u32 x, u32 z, f32 height) {
    if (x >= m_resolution || z >= m_resolution) return;
    m_heights[static_cast<usize>(z) * m_resolution + x] = height;
}

f32 Terrain::height(u32 x, u32 z) const {
    if (x >= m_resolution || z >= m_resolution) return 0.0f;
    return m_heights[static_cast<usize>(z) * m_resolution + x];
}

f32 Terrain::heightAt(i32 x, i32 z) const {
    const i32 clampedX = clamp(x, 0, static_cast<i32>(m_resolution) - 1);
    const i32 clampedZ = clamp(z, 0, static_cast<i32>(m_resolution) - 1);
    return m_heights[static_cast<usize>(clampedZ) * m_resolution + static_cast<usize>(clampedX)];
}

f32 Terrain::sampleHeight(f32 worldX, f32 worldZ) const {
    if (!valid()) return 0.0f;
    // World [-worldSize/2, +worldSize/2] -> grid [0, resolution-1].
    const f32 gx = (worldX / m_worldSize + 0.5f) * static_cast<f32>(m_resolution - 1);
    const f32 gz = (worldZ / m_worldSize + 0.5f) * static_cast<f32>(m_resolution - 1);
    const i32 x0 = static_cast<i32>(std::floor(gx));
    const i32 z0 = static_cast<i32>(std::floor(gz));
    const f32 fx = gx - static_cast<f32>(x0);
    const f32 fz = gz - static_cast<f32>(z0);
    const f32 h00 = heightAt(x0, z0);
    const f32 h10 = heightAt(x0 + 1, z0);
    const f32 h01 = heightAt(x0, z0 + 1);
    const f32 h11 = heightAt(x0 + 1, z0 + 1);
    return lerp(lerp(h00, h10, fx), lerp(h01, h11, fx), fz);
}

Vec3 Terrain::sampleNormal(f32 worldX, f32 worldZ) const {
    const f32 step = m_worldSize / static_cast<f32>(m_resolution - 1);
    const f32 left = sampleHeight(worldX - step, worldZ);
    const f32 right = sampleHeight(worldX + step, worldZ);
    const f32 down = sampleHeight(worldX, worldZ - step);
    const f32 up = sampleHeight(worldX, worldZ + step);
    return Vec3{left - right, 2.0f * step, down - up}.normalized();
}

void Terrain::generate(u32 seed, f32 frequency, u32 octaves) {
    if (!valid()) return;
    const f32 step = m_worldSize / static_cast<f32>(m_resolution - 1);
    for (u32 z = 0; z < m_resolution; ++z) {
        for (u32 x = 0; x < m_resolution; ++x) {
            const f32 worldX = (static_cast<f32>(x) - static_cast<f32>(m_resolution - 1) * 0.5f) * step;
            const f32 worldZ = (static_cast<f32>(z) - static_cast<f32>(m_resolution - 1) * 0.5f) * step;
            f32 value = 0.0f;
            f32 amplitude = 1.0f;
            f32 totalAmplitude = 0.0f;
            f32 freq = frequency / std::max(m_worldSize, 1.0f);
            for (u32 octave = 0; octave < std::max(octaves, 1u); ++octave) {
                value += valueNoise(seed + octave * 1013u, worldX * freq, worldZ * freq) * amplitude;
                totalAmplitude += amplitude;
                amplitude *= 0.5f;
                freq *= 2.0f;
            }
            setHeight(x, z, (value / std::max(totalAmplitude, 1e-5f)) * m_maxHeight);
        }
    }
}

u32 Terrain::lodForDistance(f32 distance) const {
    // Stride doubles every ~150 world units.
    const u32 level = static_cast<u32>(std::max(0.0f, distance) / 150.0f);
    return std::min(1u << std::min(level, 6u), std::max(m_resolution / 4, 1u));
}

// ---------------------------------------------------------------------------
// Water
// ---------------------------------------------------------------------------
Vec3 WaterSurface::displacement(f32 x, f32 z, f32 time) const {
    Vec3 offset{0.0f, baseHeight, 0.0f};
    for (const GerstnerWave& wave : waves) {
        const Vec2 direction = wave.direction.lengthSquared() > 1e-6f
                                   ? Vec2{wave.direction.x, wave.direction.y} *
                                         (1.0f / wave.direction.length())
                                   : Vec2{1.0f, 0.0f};
        const f32 k = wave.waveNumber();
        const f32 phase = k * (direction.x * x + direction.y * z) - wave.phaseSpeed() * k * time;
        const f32 amplitude = wave.amplitude;
        const f32 steep = wave.steepness / std::max(k * amplitude * static_cast<f32>(waves.size()), 1e-4f);
        offset.x += steep * amplitude * direction.x * std::cos(phase);
        offset.z += steep * amplitude * direction.y * std::cos(phase);
        offset.y += amplitude * std::sin(phase);
    }
    return offset;
}

f32 WaterSurface::sampleHeight(f32 x, f32 z, f32 time) const {
    return displacement(x, z, time).y;
}

Vec3 WaterSurface::sampleNormal(f32 x, f32 z, f32 time) const {
    const f32 epsilon = 0.1f;
    const f32 heightL = sampleHeight(x - epsilon, z, time);
    const f32 heightR = sampleHeight(x + epsilon, z, time);
    const f32 heightD = sampleHeight(x, z - epsilon, time);
    const f32 heightU = sampleHeight(x, z + epsilon, time);
    return Vec3{heightL - heightR, 2.0f * epsilon, heightD - heightU}.normalized();
}

f32 WaterSurface::buoyancyForce(f32 x, f32 z, f32 time, f32 objectBottom) const {
    const f32 surface = sampleHeight(x, z, time);
    const f32 depth = surface - objectBottom;
    if (depth <= 0.0f) return 0.0f;
    return clamp(depth, 0.0f, 1.0f) * 9.81f;
}

WaterSurface WaterSurface::ocean() {
    WaterSurface surface;
    surface.waves = {
        {{1.0f, 0.0f}, 0.6f, 12.0f, 0.55f, 1.0f},
        {{0.7f, 0.7f}, 0.3f, 7.0f, 0.4f, 1.2f},
        {{0.2f, 0.9f}, 0.15f, 3.5f, 0.3f, 1.5f},
    };
    return surface;
}

WaterSurface WaterSurface::lake(f32 amplitude) {
    WaterSurface surface;
    surface.waves = {
        {{1.0f, 0.3f}, amplitude, 5.0f, 0.25f, 0.6f},
        {{-0.4f, 0.9f}, amplitude * 0.5f, 2.5f, 0.2f, 0.9f},
    };
    return surface;
}

} // namespace phx
