// Phoenix Engine sandbox: interactive 3D viewport demo.
//
// Runs windowed when a display is available, or headless:
//     phoenix_sandbox --headless --screenshot out.png
// which renders one frame offscreen and writes it as PNG (used by CI).

#include "phoenix/assets/AssetLoader.hpp"
#include "phoenix/core/FeatureRegistry.hpp"
#include "phoenix/core/FileSystem.hpp"
#include "phoenix/core/Log.hpp"
#include "phoenix/core/Time.hpp"
#include "phoenix/platform/Window.hpp"
#include "phoenix/scene/Scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#ifdef PHX_HAS_STB_IMAGE_WRITE
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#endif

#if PHX_HAS_VULKAN
#include "phoenix/renderer/Renderer.hpp"
#endif

using namespace phx;

namespace {

struct Options {
    bool headless = false;
    bool validation = false;
    u32 width = 1280;
    u32 height = 720;
    int frames = 0; // 0 = infinite (windowed) / 1 (headless)
    std::string screenshot = "phoenix_viewport.png";
    std::string model; // optional glTF/GLB/OBJ to load
    bool features = false; // print the feature registry and exit
};

Options parseArgs(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--headless") options.headless = true;
        else if (arg == "--validation") options.validation = true;
        else if (arg == "--width" && i + 1 < argc) options.width = static_cast<u32>(std::stoi(argv[++i]));
        else if (arg == "--height" && i + 1 < argc) options.height = static_cast<u32>(std::stoi(argv[++i]));
        else if (arg == "--frames" && i + 1 < argc) options.frames = std::stoi(argv[++i]);
        else if (arg == "--screenshot" && i + 1 < argc) options.screenshot = argv[++i];
        else if (arg == "--model" && i + 1 < argc) options.model = argv[++i];
        else if (arg == "--features") options.features = true;
        else if (arg == "--help") {
            Log::write(LogLevel::Info, "Sandbox",
                       "usage: phoenix_sandbox [--headless] [--validation] [--width N] "
                       "[--height N] [--frames N] [--screenshot file.png] [--model file.gltf]");
        }
    }
    return options;
}

#if PHX_HAS_VULKAN
struct DemoObject {
    Entity entity;
    MeshId meshId = 0;
    Vec4 color{1, 1, 1, 1};
    f32 metallic = 0.0f;
    f32 roughness = 0.6f;
    AABB localBounds;
};

AABB localBoundsFor(Primitive primitive) {
    AABB box;
    switch (primitive) {
        case Primitive::Cube:
        case Primitive::Sphere:
            box.expand({-0.5f, -0.5f, -0.5f});
            box.expand({0.5f, 0.5f, 0.5f});
            break;
        case Primitive::Plane:
            box.expand({-0.5f, 0.0f, -0.5f});
            box.expand({0.5f, 0.0f, 0.5f});
            break;
    }
    return box;
}

class Sandbox {
public:
    bool init(const Options& options) {
        m_options = options;
        if (!m_options.headless) {
            WindowConfig windowConfig;
            windowConfig.title = "Phoenix Engine - Sandbox";
            windowConfig.width = m_options.width;
            windowConfig.height = m_options.height;
            if (!m_window.init(windowConfig)) {
                PHX_WARN("Sandbox", "window creation failed - falling back to headless");
                m_options.headless = true;
            }
        }

        Renderer::Config config;
        config.appName = "Phoenix Sandbox";
        config.width = m_options.width;
        config.height = m_options.height;
        config.headless = m_options.headless;
        config.validation = m_options.validation;
        if (!m_renderer.init(config, m_options.headless ? nullptr : &m_window)) {
            PHX_ERROR("Sandbox", "renderer unavailable: " << m_renderer.lastError());
            return false;
        }

        buildScene();
        if (!m_options.model.empty()) {
            m_scene.clear();
            m_objects.clear();
            m_selected = {};
            loadModel(m_options.model);
        }
        m_camera.target = {0, 0.5f, 0};
        m_camera.distance = 8.0f;
        m_camera.yaw = radians(45.0f);
        m_camera.pitch = radians(-25.0f);
        return true;
    }

    void buildScene() {
        m_scene.clear();
        m_objects.clear();

        auto add = [&](std::string_view name, Primitive primitive, Vec3 position, Vec3 scale,
                       Vec4 color, f32 metallic, f32 roughness) {
            const Entity entity = m_scene.createEntity(name);
            auto* transform = m_scene.world().get<TransformComponent>(entity);
            transform->local.position = position;
            transform->local.scale = scale;
            DemoObject object;
            object.entity = entity;
            object.meshId = static_cast<MeshId>(primitive);
            object.color = color;
            object.metallic = metallic;
            object.roughness = roughness;
            object.localBounds = localBoundsFor(primitive);
            m_objects.push_back(object);
            return entity;
        };

        add("Ground", Primitive::Plane, {0, -0.01f, 0}, {40, 1, 40}, {0.35f, 0.36f, 0.38f, 1},
            0.0f, 0.9f);
        add("Cube", Primitive::Cube, {-2.2f, 0.5f, 0}, {1, 1, 1}, {0.85f, 0.3f, 0.25f, 1}, 0.05f,
            0.45f);
        const Entity sphere =
            add("Sphere", Primitive::Sphere, {0, 0.6f, 0}, {1.2f, 1.2f, 1.2f},
                {0.25f, 0.7f, 0.7f, 1}, 0.7f, 0.25f);
        add("Gold Cube", Primitive::Cube, {2.2f, 0.5f, 0}, {1, 1, 1}, {0.95f, 0.75f, 0.25f, 1},
            1.0f, 0.3f);
        add("Small Sphere", Primitive::Sphere, {0.5f, 1.8f, -2.2f}, {0.6f, 0.6f, 0.6f},
            {0.8f, 0.8f, 0.85f, 1}, 0.2f, 0.5f);

        m_selected = sphere;
        if (auto* transform = m_scene.world().get<TransformComponent>(m_objects[2].entity)) {
            transform->local.rotation = Quat::fromEuler({0.0f, radians(20.0f), 0.0f});
        }
        m_scene.updateTransforms();
    }

    void loadModel(const std::string& path) {
        std::string error;
        auto model = m_assets.loadModel(path, &error);
        if (!model) {
            PHX_ERROR("Sandbox", "failed to load model '" << path << "': " << error);
            return;
        }
        PHX_INFO("Sandbox", "loaded " << model->name << ": " << model->meshes.size()
                                      << " mesh(es), " << model->totalTriangles()
                                      << " triangles");
        for (const MeshAsset& meshAsset : model->meshes) {
            const MeshData data{meshAsset.vertices, meshAsset.indices, meshAsset.bounds};
            const MeshId id = m_renderer.createMesh(data);
            if (id == 0) {
                PHX_WARN("Sandbox", "skipping mesh '" << meshAsset.name
                                                     << "' (GPU upload failed)");
                continue;
            }
            Vec4 color{0.8f, 0.8f, 0.8f, 1.0f};
            f32 metallic = 0.0f;
            f32 roughness = 0.6f;
            if (meshAsset.materialIndex >= 0 &&
                static_cast<usize>(meshAsset.materialIndex) < model->materials.size()) {
                const Material& material = model->materials[static_cast<usize>(meshAsset.materialIndex)];
                color = material.baseColor;
                metallic = material.metallic;
                roughness = material.roughness;
            }
            const Entity entity = m_scene.createEntity(meshAsset.name);
            DemoObject object;
            object.entity = entity;
            object.meshId = id;
            object.color = color;
            object.metallic = metallic;
            object.roughness = roughness;
            object.localBounds = meshAsset.bounds;
            m_objects.push_back(object);
        }
        m_scene.updateTransforms();
        if (!m_objects.empty()) m_selected = m_objects.front().entity;
    }

    void handleInput() {
        if (m_options.headless) return;
        const InputState& input = m_window.input();
        const Vec2 viewport{static_cast<f32>(input.width), static_cast<f32>(input.height)};

        if (input.mouseDown(MouseButton::Right) || (input.mouseDown(MouseButton::Left) &&
                                                   input.keyDown(Key::LeftShift))) {
            m_camera.orbit(input.mouseDelta);
        } else if (input.mouseDown(MouseButton::Middle)) {
            m_camera.pan(input.mouseDelta, viewport.y);
        }
        if (input.scrollDelta != 0.0f) m_camera.zoom(input.scrollDelta);

        if (input.mousePressed[0] && !input.keyDown(Key::LeftShift)) {
            pickObject(input.mousePosition, viewport);
        }
        if (input.keyPressed(Key::F) && m_selected.valid()) {
            if (const auto* transform = m_scene.world().get<TransformComponent>(m_selected)) {
                m_camera.focus(transform->world.translation(), 1.5f);
            }
        }
        if (input.keyPressed(Key::W)) m_gizmoMode = GizmoMode::Translate;
        if (input.keyPressed(Key::E)) m_gizmoMode = GizmoMode::Rotate;
        if (input.keyPressed(Key::R)) m_gizmoMode = GizmoMode::Scale;
        if (input.keyPressed(Key::Delete) && m_selected.valid()) {
            m_scene.destroyEntity(m_selected);
            m_objects.erase(
                std::remove_if(m_objects.begin(), m_objects.end(),
                               [&](const DemoObject& o) { return o.entity == m_selected; }),
                m_objects.end());
            m_selected = {};
        }
        if (input.keyPressed(Key::Escape)) m_selected = {};
    }

    void pickObject(Vec2 mouse, Vec2 viewport) {
        const Ray ray = m_camera.screenRay(mouse, viewport);
        f32 closest = 1e30f;
        Entity hit{};
        for (const DemoObject& object : m_objects) {
            const auto* transform = m_scene.world().get<TransformComponent>(object.entity);
            if (!transform) continue;
            const AABB worldBounds = object.localBounds.transformed(transform->world);
            f32 t = 0.0f;
            if (intersectRayAABB(ray, worldBounds, t) && t < closest) {
                closest = t;
                hit = object.entity;
            }
        }
        m_selected = hit;
    }

    void renderFrame() {
        Renderer& renderer = m_renderer;
        renderer.setCamera(m_camera);
        renderer.beginFrame({0.055f, 0.06f, 0.08f, 1.0f});

        renderer.drawGrid(m_camera);
        renderer.drawAxes({0, 0, 0}, 2.0f);

        for (const DemoObject& object : m_objects) {
            const auto* transform = m_scene.world().get<TransformComponent>(object.entity);
            if (!transform) continue;
            const bool selected = object.entity == m_selected;
            Vec4 color = object.color;
            if (selected) color = mix(color, Vec4{1.0f, 0.6f, 0.1f, 1.0f}, 0.35f);
            renderer.drawMesh(object.meshId, transform->world, color, object.metallic,
                              object.roughness);
            if (selected) {
                renderer.drawAABB(object.localBounds.transformed(transform->world),
                                  {1.0f, 0.6f, 0.1f, 1.0f}, true);
                renderer.drawGizmo(transform->world, m_gizmoMode, 1.5f);
            }
        }

        renderer.endFrame();
    }

    int run() {
        const bool singleFrame = m_options.headless || m_options.frames == 1;
        int frame = 0;
        Clock clock;
        while (!singleFrame || frame < 1) {
            if (!m_options.headless) {
                if (!m_window.pollEvents()) break;
                handleInput();
            }
            renderFrame();
            ++frame;
            if (singleFrame) break;
            if (m_options.frames > 0 && frame >= m_options.frames) break;
            (void)clock.deltaSeconds();
        }

        if (m_options.headless) {
            std::vector<u8> pixels;
            u32 width = 0, height = 0;
            if (!m_renderer.readPixels(pixels, width, height)) {
                PHX_ERROR("Sandbox", "could not read back the rendered image");
                return 1;
            }
            if (!saveScreenshot(pixels, width, height, m_options.screenshot)) return 1;
            PHX_INFO("Sandbox", "rendered " << width << 'x' << height << " -> "
                                            << m_options.screenshot
                                            << " (draws: " << m_renderer.stats().drawCalls
                                            << ", triangles: " << m_renderer.stats().triangles
                                            << ')');
        }
        PHX_INFO("Sandbox", "finished after " << frame << " frame(s)");
        return 0;
    }

    bool saveScreenshot(const std::vector<u8>& rgba, u32 width, u32 height,
                        const std::string& path) {
#ifdef PHX_HAS_STB_IMAGE_WRITE
        if (!stbi_write_png(path.c_str(), static_cast<int>(width), static_cast<int>(height), 4,
                            rgba.data(), static_cast<int>(width * 4))) {
            PHX_ERROR("Sandbox", "stbi_write_png failed for " << path);
            return false;
        }
        return true;
#else
        // Fallback: binary PPM (no compression, widely supported).
        std::string ppmPath = path;
        const auto dot = ppmPath.find_last_of('.');
        if (dot != std::string::npos) ppmPath = ppmPath.substr(0, dot) + ".ppm";
        std::string data = "P6\n" + std::to_string(width) + " " + std::to_string(height) +
                           "\n255\n";
        data.reserve(data.size() + static_cast<usize>(width) * height * 3);
        for (usize i = 0; i < rgba.size(); i += 4) {
            data.push_back(static_cast<char>(rgba[i + 0]));
            data.push_back(static_cast<char>(rgba[i + 1]));
            data.push_back(static_cast<char>(rgba[i + 2]));
        }
        if (!fs::writeBinary(ppmPath, data.data(), data.size())) {
            PHX_ERROR("Sandbox", "could not write " << ppmPath);
            return false;
        }
        PHX_WARN("Sandbox", "PNG writer unavailable, wrote " << ppmPath << " instead");
        return true;
#endif
    }

private:
    Options m_options;
    Window m_window;
    Renderer m_renderer;
    Scene m_scene;
    AssetRegistry m_assets;
    std::vector<DemoObject> m_objects;
    Camera m_camera;
    Entity m_selected{};
    GizmoMode m_gizmoMode = GizmoMode::Translate;
};
#endif // PHX_HAS_VULKAN

} // namespace

int main(int argc, char** argv) {
    Log::init("Phoenix Sandbox");
    const Options options = parseArgs(argc, argv);

    if (options.features) {
        FeatureRegistry::instance().registerBuiltins();
        std::cout << FeatureRegistry::instance().toMarkdown();
        return 0;
    }

#if PHX_HAS_VULKAN
    Sandbox sandbox;
    if (!sandbox.init(options)) {
        Log::write(LogLevel::Error, "Sandbox", "initialization failed");
        return 1;
    }
    return sandbox.run();
#else
    (void)options;
    Log::write(LogLevel::Error, "Sandbox", "this build has no Vulkan renderer");
    return 1;
#endif
}
