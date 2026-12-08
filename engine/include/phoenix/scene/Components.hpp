#pragma once

#include "phoenix/math/Math.hpp"
#include "phoenix/scene/Scene.hpp"

#include <string>

namespace phx {

// Extra components used by the node library. Kept together so the registry,
// editor and renderer can share them without circular dependencies.

struct CameraComponent {
    f32 fovY = radians(60.0f);
    f32 nearZ = 0.05f;
    f32 farZ = 500.0f;
    bool active = true;
};

struct DirectionalLightComponent {
    Vec3 color{1.0f, 0.96f, 0.9f};
    f32 intensity = 3.0f;
    bool castShadows = true;
};

struct PointLightComponent {
    Vec3 color{1.0f, 0.9f, 0.8f};
    f32 intensity = 5.0f;
    f32 range = 10.0f;
};

struct SpotLightComponent {
    Vec3 color{1.0f, 1.0f, 1.0f};
    f32 intensity = 8.0f;
    f32 range = 15.0f;
    f32 innerAngle = radians(20.0f);
    f32 outerAngle = radians(35.0f);
};

struct MeshRendererComponent {
    std::string mesh; // asset path; empty = primitive
    i32 primitive = 0; // Primitive enum value
    Vec4 color{0.8f, 0.8f, 0.8f, 1.0f};
    f32 metallic = 0.0f;
    f32 roughness = 0.6f;
    bool castShadows = true;
};

struct AreaComponent {
    Vec3 halfExtents{1.0f, 1.0f, 1.0f};
    bool trigger = true;
};

struct EnvironmentComponent {
    Vec3 skyColor{0.35f, 0.5f, 0.75f};
    Vec3 ambientColor{0.12f, 0.13f, 0.16f};
    f32 ambientIntensity = 1.0f;
    f32 fogDensity = 0.0f;
};

struct ScriptComponent {
    std::string source; // agent script path
};

struct AudioSourceComponent {
    std::string clip;
    f32 volume = 1.0f;
    bool loop = false;
    bool playOnStart = true;
};

} // namespace phx
