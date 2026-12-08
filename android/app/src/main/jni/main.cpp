// Android entry point for Phoenix Engine.
//
// Uses NativeActivity + android_native_app_glue: this shared library
// (libmain.so) is loaded by the Android framework, which calls
// android_main() on a dedicated thread with the app state.

#include "phoenix/core/Log.hpp"
#include "phoenix/platform/Window.hpp"
#include "phoenix/renderer/Renderer.hpp"
#include "phoenix/scene/Scene.hpp"

#include <android_native_app_glue.h>

#include <vector>

using namespace phx;

namespace {

struct DemoObject {
    Entity entity;
    Primitive primitive;
    Vec4 color;
    f32 metallic;
    f32 roughness;
    AABB localBounds;
};

AABB boundsFor(Primitive primitive) {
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

struct Demo {
    Scene scene;
    std::vector<DemoObject> objects;
    Entity selected;
    Camera camera;
    GizmoMode gizmo = GizmoMode::Translate;

    void build() {
        auto add = [&](const char* name, Primitive primitive, Vec3 position, Vec3 scale,
                       Vec4 color, f32 metallic, f32 roughness) {
            const Entity entity = scene.createEntity(name);
            auto* transform = scene.world().get<TransformComponent>(entity);
            transform->local.position = position;
            transform->local.scale = scale;
            objects.push_back({entity, primitive, color, metallic, roughness,
                               boundsFor(primitive)});
            return entity;
        };
        add("Ground", Primitive::Plane, {0, -0.01f, 0}, {40, 1, 40}, {0.35f, 0.36f, 0.38f, 1},
            0.0f, 0.9f);
        add("Cube", Primitive::Cube, {-2.2f, 0.5f, 0}, {1, 1, 1}, {0.85f, 0.3f, 0.25f, 1},
            0.05f, 0.45f);
        selected = add("Sphere", Primitive::Sphere, {0, 0.6f, 0}, {1.2f, 1.2f, 1.2f},
                       {0.25f, 0.7f, 0.7f, 1}, 0.7f, 0.25f);
        add("Gold", Primitive::Cube, {2.2f, 0.5f, 0}, {1, 1, 1}, {0.95f, 0.75f, 0.25f, 1},
            1.0f, 0.3f);
        scene.updateTransforms();

        camera.target = {0, 0.5f, 0};
        camera.distance = 9.0f;
        camera.yaw = radians(45.0f);
        camera.pitch = radians(-25.0f);
    }

    void pick(const InputState& input) {
        const Vec2 viewport{static_cast<f32>(input.width), static_cast<f32>(input.height)};
        const Ray ray = camera.screenRay(input.mousePosition, viewport);
        f32 closest = 1e30f;
        Entity hit{};
        for (const DemoObject& object : objects) {
            const auto* transform = scene.world().get<TransformComponent>(object.entity);
            if (!transform) continue;
            f32 t = 0.0f;
            if (intersectRayAABB(ray, object.localBounds.transformed(transform->world), t) &&
                t < closest) {
                closest = t;
                hit = object.entity;
            }
        }
        selected = hit;
    }

    void render(Renderer& renderer) {
        renderer.setCamera(camera);
        renderer.beginFrame({0.055f, 0.06f, 0.08f, 1.0f});
        renderer.drawGrid(camera);
        renderer.drawAxes({0, 0, 0}, 2.0f);
        for (const DemoObject& object : objects) {
            const auto* transform = scene.world().get<TransformComponent>(object.entity);
            if (!transform) continue;
            const bool isSelected = object.entity == selected;
            Vec4 color = object.color;
            if (isSelected) color = mix(color, Vec4{1.0f, 0.6f, 0.1f, 1.0f}, 0.35f);
            renderer.drawPrimitive(object.primitive, transform->world, color, object.metallic,
                                   object.roughness);
            if (isSelected) {
                renderer.drawAABB(object.localBounds.transformed(transform->world),
                                  {1.0f, 0.6f, 0.1f, 1.0f}, true);
                renderer.drawGizmo(transform->world, gizmo, 1.5f);
            }
        }
        renderer.endFrame();
    }
};

} // namespace

void android_main(android_app* app) {
    Log::init("Phoenix Android");

    Window window;
    window.attachAndroidApp(app);
    WindowConfig windowConfig;
    windowConfig.title = "Phoenix Engine";
    windowConfig.width = 1280;
    windowConfig.height = 720;
    if (!window.init(windowConfig)) return;

    // The native window arrives asynchronously from the Activity.
    while (!window.nativeHandle() && !window.shouldClose()) window.pollEvents();
    if (window.shouldClose()) return;

    Renderer renderer;
    Renderer::Config rendererConfig;
    rendererConfig.appName = "Phoenix Engine";
    rendererConfig.width = window.width();
    rendererConfig.height = window.height();
    rendererConfig.headless = false;
    if (!renderer.init(rendererConfig, &window)) {
        PHX_ERROR("Android", "renderer init failed: " << renderer.lastError());
        return;
    }

    Demo demo;
    demo.build();

    while (!window.shouldClose()) {
        if (!window.pollEvents()) break;
        const InputState& input = window.input();
        if (!window.nativeHandle()) continue;
        if (input.resized) renderer.resize(input.width, input.height);
        if (input.mouseDown(MouseButton::Left)) {
            demo.camera.orbit(input.mouseDelta);
        }
        if (input.scrollDelta != 0.0f) demo.camera.zoom(input.scrollDelta);
        if (input.mousePressed[0]) demo.pick(input);
        demo.render(renderer);
    }

    renderer.shutdown();
    PHX_INFO("Android", "engine shutdown");
}
