#include "phoenix/core/FeatureRegistry.hpp"

#include <algorithm>
#include <map>
#include <sstream>

namespace phx {

const char* toString(FeatureStatus status) {
    switch (status) {
        case FeatureStatus::Planned: return "PLANNED";
        case FeatureStatus::Prototype: return "PROTOTYPE";
        case FeatureStatus::Implemented: return "IMPLEMENTED";
        case FeatureStatus::Tested: return "TESTED";
        case FeatureStatus::ProductionReady: return "PRODUCTION_READY";
    }
    return "UNKNOWN";
}

FeatureRegistry& FeatureRegistry::instance() {
    static FeatureRegistry registry;
    return registry;
}

void FeatureRegistry::add(Feature feature) {
    for (auto& existing : m_features) {
        if (existing.name == feature.name) {
            existing = std::move(feature);
            return;
        }
    }
    m_features.push_back(std::move(feature));
}

const Feature* FeatureRegistry::find(std::string_view name) const {
    for (const auto& feature : m_features) {
        if (feature.name == name) return &feature;
    }
    return nullptr;
}

usize FeatureRegistry::count(FeatureStatus status) const {
    return static_cast<usize>(std::count_if(m_features.begin(), m_features.end(),
                                            [status](const Feature& f) { return f.status == status; }));
}

std::string FeatureRegistry::toMarkdown() const {
    std::map<std::string, std::vector<const Feature*>> byModule;
    for (const auto& feature : m_features) byModule[feature.module].push_back(&feature);

    std::ostringstream out;
    out << "# Phoenix Engine - Feature Registry\n\n";
    out << "Generated from `phx::FeatureRegistry` (" << m_features.size()
        << " features). Status meanings: PLANNED (specified, not started), "
           "PROTOTYPE (partial), IMPLEMENTED (works, not fully tested), TESTED "
           "(automated tests), PRODUCTION_READY (tested + runtime verified).\n\n";
    out << "Summary: ";
    for (const FeatureStatus status :
         {FeatureStatus::ProductionReady, FeatureStatus::Tested, FeatureStatus::Implemented,
          FeatureStatus::Prototype, FeatureStatus::Planned}) {
        out << "**" << toString(status) << "** " << count(status) << "  ";
    }
    out << "\n\n";

    for (const auto& [module, features] : byModule) {
        out << "## " << module << "\n\n";
        out << "| Feature | Status | Tests | Runtime | Editor | Notes |\n";
        out << "|---|---|---|---|---|---|\n";
        for (const Feature* feature : features) {
            out << "| " << feature->name << " | " << toString(feature->status) << " | "
                << (feature->tests ? "yes" : "-") << " | "
                << (feature->runtimeSupport ? "yes" : "-") << " | "
                << (feature->editorSupport ? "yes" : "-") << " | " << feature->notes << " |\n";
        }
        out << '\n';
    }
    return out.str();
}

void FeatureRegistry::clear() {
    m_features.clear();
    m_builtinsRegistered = false;
}

void FeatureRegistry::registerBuiltins() {
    if (m_builtinsRegistered) return;
    m_builtinsRegistered = true;

    const auto feature = [this](const char* name, const char* module, FeatureStatus status,
                                bool tests, bool runtime, bool editor, const char* notes,
                                std::vector<std::string> dependencies = {}) {
        add({name, module, status, std::move(dependencies), tests, runtime, editor, notes});
    };

    using S = FeatureStatus;

    // --- Core ---------------------------------------------------------------
    feature("Logging", "Core", S::Tested, false, true, true, "levels, file sink, history, editor console sink");
    feature("Math library", "Core", S::Tested, true, true, false, "column-major, Vulkan depth range");
    feature("ECS (sparse set)", "Core", S::Tested, true, true, true, "generational entities, multi-component views");
    feature("Scene graph + transforms", "Core", S::Tested, true, true, true, "hierarchy, world matrices");
    feature("Scene JSON serialization", "Core", S::Tested, true, true, true, "extensible component serializers");
    feature("Event bus", "Core", S::Tested, true, true, false, "typed events with consumption");
    feature("Job system", "Core", S::Tested, true, true, false, "thread pool with futures");
    feature("Frame scheduler", "Core", S::Tested, true, true, false, "fixed timestep phases");
    feature("Generational handle pool", "Core", S::Tested, true, true, false, "resource handles");
    feature("Node/component registry", "Core", S::Implemented, true, true, true, "node types + component serializers",
            {"ECS (sparse set)"});
    feature("Feature registry", "Core", S::Tested, true, true, true, "this table");

    // --- Renderer -------------------------------------------------------------
    feature("Vulkan instance/device", "Renderer", S::Implemented, false, true, false, "validated with lavapipe (headless)");
    feature("Swapchain + resize", "Renderer", S::Implemented, false, false, false, "windowed path needs a display", {"Vulkan instance/device"});
    feature("Headless offscreen rendering", "Renderer", S::Tested, true, true, false, "PNG readback verified in sandbox");
    feature("PBR forward shading", "Renderer", S::Implemented, false, true, false, "Cook-Torrance GGX, one directional light");
    feature("Infinite-style grid + axes", "Renderer", S::Implemented, false, true, true, "camera-centered line grid");
    feature("Transform gizmos", "Renderer", S::Implemented, false, true, true, "translate/rotate/scale, overlay");
    feature("Object selection (ray pick)", "Renderer", S::Implemented, true, true, true, "ray vs world AABB");
    feature("Dynamic GPU meshes", "Renderer", S::Tested, true, true, false, "create/draw/destroy mesh ids");
    feature("Shadow mapping", "Renderer", S::Planned, false, false, false, "cascaded shadow maps specified");
    feature("Image-based lighting", "Renderer", S::Planned, false, false, false, "");
    feature("Bloom + tone mapping", "Renderer", S::Prototype, false, true, false, "Reinhard tone mapping only; no bloom pass yet");
    feature("Anti-aliasing (MSAA/TAA)", "Renderer", S::Planned, false, false, false, "");
    feature("Deferred / Forward+", "Renderer", S::Planned, false, false, false, "currently a simple forward pass");
    feature("Frustum culling", "Renderer", S::Planned, false, false, false, "");
    feature("GPU profiler", "Renderer", S::Planned, false, false, false, "");

    // --- Assets ---------------------------------------------------------------
    feature("glTF/GLB import", "Assets", S::Tested, true, true, false, "via Assimp, node transforms baked");
    feature("OBJ import", "Assets", S::Tested, true, true, false, "via Assimp");
    feature("Texture import (stb)", "Assets", S::Tested, true, true, false, "PNG/JPG/TGA/PPM to RGBA8");
    feature("Asset cache + async load", "Assets", S::Tested, true, true, false, "weak-ownership cache on the job system");
    feature("Mesh optimization", "Assets", S::Prototype, false, true, false, "Assimp join/cache-locality postprocess only");
    feature("Skeletal animation import", "Assets", S::Planned, false, false, false, "bones not yet extracted from Assimp");

    // --- Physics ----------------------------------------------------------------
    feature("Rigid bodies (box/sphere)", "Physics", S::Tested, true, true, false, "impulse solver, ground plane");
    feature("Character controller", "Physics", S::Tested, true, true, false, "gravity, jump, basic slide");
    feature("Collision queries", "Physics", S::Tested, true, true, false, "AABB/sphere intersections");
    feature("Collision layers/masks", "Physics", S::Planned, false, false, false, "");
    feature("Joints (fixed/hinge/slider/spring/6DOF)", "Physics", S::Planned, false, false, false, "");
    feature("Continuous collision detection", "Physics", S::Planned, false, false, false, "");
    feature("Soft body / rope / cable", "Physics", S::Planned, false, false, false, "");
    feature("Vehicle physics", "Physics", S::Planned, false, false, false, "");
    feature("Buoyancy", "Physics", S::Planned, false, false, false, "");
    feature("Deterministic simulation", "Physics", S::Prototype, false, true, false, "fixed step + no broadphase randomization; not formally verified");

    // --- Animation ----------------------------------------------------------------
    feature("Skeleton/bone hierarchy", "Animation", S::Tested, true, true, false, "world + skin matrices");
    feature("Animation clips + sampling", "Animation", S::Tested, true, true, false, "lerp/slerp keyframes");
    feature("Animation state machine", "Animation", S::Tested, true, true, false, "bool/float/trigger transitions");
    feature("Blend trees / blend spaces", "Animation", S::Planned, false, false, false, "");
    feature("IK solvers", "Animation", S::Tested, true, true, false, "two-bone, FABRIK, CCD, look-at");
    feature("Root motion", "Animation", S::Planned, false, false, false, "");
    feature("Morph targets / blend shapes", "Animation", S::Planned, false, false, false, "");
    feature("Facial animation", "Animation", S::Planned, false, false, false, "");
    feature("Motion matching", "Animation", S::Planned, false, false, false, "");
    feature("Animation compression", "Animation", S::Planned, false, false, false, "");

    // --- Hair / cloth ---------------------------------------------------------------
    feature("Cloth simulation", "Simulation", S::Tested, true, true, false, "CPU Verlet cloth: stretch/shear/bend, pins, colliders, wind");
    feature("Hair strands / groom", "Simulation", S::Prototype, true, true, false, "Verlet strand simulation with LOD tested; groom import and rendering pending");
    feature("GPU cloth / hair", "Simulation", S::Planned, false, false, false, "");

    // --- Materials / shaders -----------------------------------------------------------
    feature("PBR material model", "Materials", S::Implemented, false, true, false, "base color/metallic/roughness");
    feature("Shader graph editor + compiler", "Materials", S::Planned, false, false, false, "");
    feature("Material instances / presets", "Materials", S::Planned, false, false, false, "");
    feature("Shader hot reload", "Materials", S::Planned, false, false, false, "");

    // --- World ---------------------------------------------------------------------------
    feature("Terrain heightmap", "World", S::Prototype, true, true, false, "data, bilinear sampling, normals, fBm generation, LOD factor; rendering pending");
    feature("Water (Gerstner waves)", "World", S::Prototype, true, true, false, "Gerstner simulation, normals, buoyancy tested; rendering pending");
    feature("Sky / atmosphere", "World", S::Planned, false, false, false, "");
    feature("Volumetric clouds/fog", "World", S::Planned, false, false, false, "");

    // --- VFX ---------------------------------------------------------------------------------
    feature("CPU particle system", "VFX", S::Tested, true, true, false, "emitter, gravity, attractors, turbulence, over-life color/size");
    feature("GPU particles", "VFX", S::Planned, false, false, false, "");
    feature("Trails / ribbons / beams", "VFX", S::Planned, false, false, false, "");

    // --- Audio ---------------------------------------------------------------------------------
    feature("WAV decoding", "Audio", S::Tested, true, true, false, "PCM 8/16 + float32");
    feature("OpenAL playback backend", "Audio", S::Implemented, false, false, false, "needs an audio device to verify");
    feature("3D positional audio / occlusion / reverb", "Audio", S::Planned, false, false, false, "listener API exists");
    feature("Audio streaming", "Audio", S::Planned, false, false, false, "");

    // --- Scripting -------------------------------------------------------------------------------
    feature("Lua scripting", "Scripting", S::Tested, true, true, true, "sandboxed environments, entity API");
    feature("Visual scripting graph", "Scripting", S::Planned, false, false, false, "");
    feature("Script hot reload", "Scripting", S::Planned, false, false, false, "");

    // --- Editor ------------------------------------------------------------------------------------
    feature("ImGui editor shell", "Editor", S::Planned, false, false, false, "panels specified; not yet built");
    feature("Editor core (selection, undo/redo, play mode, inspector, scene I/O)", "Editor", S::Tested, true, true, true, "shared by terminal and future ImGui frontends");
    feature("Undo/redo system", "Editor", S::Tested, true, true, true, "command stack with scene-snapshot and fine-grained commands");
    feature("Terminal editor", "Editor", S::Implemented, false, true, false, "working REPL editor: nodes, inspect, transforms, save/load, Lua");
    feature("Prefabs", "Editor", S::Planned, false, false, false, "");
    feature("Asset browser", "Editor", S::Planned, false, false, false, "");
    feature("Console panel", "Editor", S::Planned, false, false, true, "logger ring buffer already available");

    // --- Cinematics / AI ---------------------------------------------------------------------------
    feature("Timeline / sequencer", "Cinematics", S::Prototype, true, true, false, "tracks, sampling, events, camera cuts tested; editor UI pending");
    feature("Navigation mesh + A*", "AI", S::Prototype, true, true, false, "grid A* with octile heuristic tested; navmesh baking pending");
    feature("Behavior trees", "AI", S::Tested, true, true, false, "sequence/selector/inverter/condition/action/repeat");

    // --- Platforms ---------------------------------------------------------------------------------
    feature("Linux desktop build", "Platform", S::Tested, true, true, false, "CI: build + tests + headless render");
    feature("Android APK build", "Platform", S::Implemented, false, false, false, "NativeActivity + Vulkan; verified in CI only",
            {"Vulkan instance/device"});
    feature("Windows export", "Platform", S::Planned, false, false, false, "");
    feature("macOS export", "Platform", S::Planned, false, false, false, "");
}

} // namespace phx
