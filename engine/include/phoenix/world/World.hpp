#pragma once

#include "phoenix/math/Math.hpp"

#include <string>
#include <vector>

namespace phx {

// ---------------------------------------------------------------------------
// Heightmap terrain
// ---------------------------------------------------------------------------
struct TerrainLayer {
    std::string name;
    std::string albedoTexture;
    std::string normalTexture;
    f32 tiling = 1.0f;
};

class Terrain {
public:
    void create(u32 resolution, f32 worldSize, f32 maxHeight = 10.0f);

    void setHeight(u32 x, u32 z, f32 height);
    [[nodiscard]] f32 height(u32 x, u32 z) const;
    // Bilinear world-space sampling.
    [[nodiscard]] f32 sampleHeight(f32 worldX, f32 worldZ) const;
    [[nodiscard]] Vec3 sampleNormal(f32 worldX, f32 worldZ) const;

    // Deterministic value-noise fBm.
    void generate(u32 seed, f32 frequency = 4.0f, u32 octaves = 4);

    // Distance-based LOD: returns the grid stride to use.
    [[nodiscard]] u32 lodForDistance(f32 distance) const;

    [[nodiscard]] u32 resolution() const { return m_resolution; }
    [[nodiscard]] f32 worldSize() const { return m_worldSize; }
    [[nodiscard]] f32 maxHeight() const { return m_maxHeight; }
    [[nodiscard]] bool valid() const { return m_resolution >= 2 && !m_heights.empty(); }

    std::vector<TerrainLayer>& layers() { return m_layers; }
    [[nodiscard]] const std::vector<TerrainLayer>& layers() const { return m_layers; }

private:
    [[nodiscard]] f32 heightAt(i32 x, i32 z) const;

    u32 m_resolution = 0;
    f32 m_worldSize = 100.0f;
    f32 m_maxHeight = 10.0f;
    std::vector<f32> m_heights;
    std::vector<TerrainLayer> m_layers;
};

// ---------------------------------------------------------------------------
// Water: Gerstner waves
// ---------------------------------------------------------------------------
struct GerstnerWave {
    Vec2 direction{1.0f, 0.0f}; // normalized in XZ
    f32 amplitude = 0.5f;
    f32 wavelength = 8.0f;
    f32 steepness = 0.5f;
    f32 speed = 1.0f;

    [[nodiscard]] f32 waveNumber() const { return kTwoPi / wavelength; }
    [[nodiscard]] f32 phaseSpeed() const { return std::sqrt(9.81f / waveNumber()) * speed; }
};

struct WaterSurface {
    f32 baseHeight = 0.0f;
    std::vector<GerstnerWave> waves;
    f32 foamThreshold = 0.6f;

    [[nodiscard]] Vec3 displacement(f32 x, f32 z, f32 time) const;
    [[nodiscard]] f32 sampleHeight(f32 x, f32 z, f32 time) const;
    [[nodiscard]] Vec3 sampleNormal(f32 x, f32 z, f32 time) const;
    // Upward force for an object whose bottom is at `objectBottom` (-1 when
    // fully submerged, scaled by depth).
    [[nodiscard]] f32 buoyancyForce(f32 x, f32 z, f32 time, f32 objectBottom) const;

    static WaterSurface ocean();
    static WaterSurface lake(f32 amplitude = 0.08f);
};

} // namespace phx
