#include "TestHarness.hpp"

#include "phoenix/scene/Scene.hpp"

using namespace phx;

TEST_CASE("scene/hierarchy and transforms") {
    Scene scene;
    const Entity root = scene.createEntity("Root");
    const Entity child = scene.createEntity("Child");
    const Entity grandchild = scene.createEntity("Grandchild");

    scene.setParent(child, root);
    scene.setParent(grandchild, child);

    scene.world().get<TransformComponent>(root)->local.position = {10, 0, 0};
    scene.world().get<TransformComponent>(child)->local.position = {0, 5, 0};
    scene.world().get<TransformComponent>(grandchild)->local.position = {0, 0, 2};
    scene.updateTransforms();

    const Vec3 world = scene.world().get<TransformComponent>(grandchild)->world.translation();
    CHECK_NEAR(world.x, 10.0f, 1e-5f);
    CHECK_NEAR(world.y, 5.0f, 1e-5f);
    CHECK_NEAR(world.z, 2.0f, 1e-5f);

    CHECK_EQ(scene.roots().size(), usize{1});
}

TEST_CASE("scene/cycle rejected") {
    Scene scene;
    const Entity a = scene.createEntity("A");
    const Entity b = scene.createEntity("B");
    scene.setParent(b, a);
    scene.setParent(a, b); // must be rejected
    CHECK(!scene.world().get<HierarchyComponent>(a)->parent.valid());
}

TEST_CASE("scene/destroy recursive") {
    Scene scene;
    const Entity root = scene.createEntity("Root");
    const Entity child = scene.createEntity("Child");
    const Entity grandchild = scene.createEntity("Grandchild");
    scene.setParent(child, root);
    scene.setParent(grandchild, child);

    scene.destroyEntity(root);
    CHECK(!scene.world().alive(root));
    CHECK(!scene.world().alive(child));
    CHECK(!scene.world().alive(grandchild));
    CHECK_EQ(scene.entities().size(), usize{0});
}

TEST_CASE("scene/serialization roundtrip") {
    Scene scene;
    const Entity root = scene.createEntity("Root");
    const Entity child = scene.createEntity("Child");
    scene.setParent(child, root);
    auto* rootTransform = scene.world().get<TransformComponent>(root);
    rootTransform->local.position = {1, 2, 3};
    rootTransform->local.scale = {2, 2, 2};
    scene.world().get<TransformComponent>(child)->local.position = {4, 5, 6};

    const std::string text = scene.serialize();

    Scene loaded;
    CHECK(loaded.deserialize(text));
    CHECK_EQ(loaded.entities().size(), usize{2});
    const Entity loadedRoot = loaded.findByName("Root");
    const Entity loadedChild = loaded.findByName("Child");
    CHECK(loadedRoot.valid());
    CHECK(loadedChild.valid());
    CHECK(loaded.world().get<HierarchyComponent>(loadedChild)->parent == loadedRoot);

    const Transform& t = loaded.world().get<TransformComponent>(loadedRoot)->local;
    CHECK_NEAR(t.position.x, 1.0f, 1e-5f);
    CHECK_NEAR(t.position.y, 2.0f, 1e-5f);
    CHECK_NEAR(t.position.z, 3.0f, 1e-5f);
    CHECK_NEAR(t.scale.x, 2.0f, 1e-5f);
}

TEST_CASE("scene/custom component serializer") {
    struct ScriptComponent {
        std::string source;
    };
    Scene scene;
    scene.registerComponentSerializer({
        "Script",
        [](const World& world, Entity entity) -> Json {
            const auto* script = world.get<ScriptComponent>(entity);
            if (!script) return Json();
            Json value;
            value["source"] = script->source;
            return value;
        },
        [](World& world, Entity entity, const Json& json) {
            world.add<ScriptComponent>(entity,
                                       ScriptComponent{json["source"].asString()});
        },
    });

    const Entity e = scene.createEntity("Scripted");
    scene.world().add<ScriptComponent>(e, ScriptComponent{"print('hi')"});

    Scene loaded;
    loaded.registerComponentSerializer({
        "Script",
        [](const World&, Entity) { return Json(); },
        [](World& world, Entity entity, const Json& json) {
            world.add<ScriptComponent>(entity,
                                       ScriptComponent{json["source"].asString()});
        },
    });
    CHECK(loaded.deserialize(scene.serialize()));
    const Entity loadedEntity = loaded.findByName("Scripted");
    const auto* script = loaded.world().get<ScriptComponent>(loadedEntity);
    CHECK(script != nullptr);
    CHECK_EQ(script->source, std::string("print('hi')"));
}
