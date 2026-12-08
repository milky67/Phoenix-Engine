#include "TestHarness.hpp"

#include "phoenix/editor/Editor.hpp"
#include "phoenix/scene/NodeRegistry.hpp"

#include <memory>

using namespace phx;

namespace {

struct EditorFixture {
    NodeRegistry& registry = NodeRegistry::instance();
    Scene scene;
    std::unique_ptr<Editor> editor;

    EditorFixture() {
        registry.registerBuiltins();
        applyRegistrySerializers(registry, scene);
        editor = std::make_unique<Editor>(scene, registry);
    }
};

} // namespace

TEST_CASE("editor/create node with undo and redo") {
    EditorFixture f;
    const Entity entity = f.editor->createNode("MeshInstance3D");
    CHECK(entity.valid());
    CHECK_EQ(f.scene.entities().size(), usize{1});
    CHECK(f.editor->selected() == entity);
    CHECK_EQ(f.editor->commands().undoCount(), usize{1});

    CHECK(f.editor->undo());
    CHECK_EQ(f.scene.entities().size(), usize{0});
    CHECK(!f.editor->selected().valid());

    CHECK(f.editor->redo());
    CHECK_EQ(f.scene.entities().size(), usize{1});
    CHECK(f.scene.findByName("MeshInstance3D").valid());
    CHECK(!f.editor->redo()); // nothing left
}

TEST_CASE("editor/rename and transform undo") {
    EditorFixture f;
    const Entity entity = f.editor->createNode("Node3D");
    CHECK(f.editor->renameEntity(entity, "Player"));
    CHECK_EQ(f.scene.world().get<NameComponent>(entity)->name, std::string("Player"));
    CHECK(f.editor->undo());
    CHECK_EQ(f.scene.world().get<NameComponent>(entity)->name, std::string("Node3D"));
    CHECK(f.editor->redo());

    Transform transform;
    transform.position = {3, 4, 5};
    CHECK(f.editor->setTransform(entity, transform));
    CHECK_NEAR(f.scene.world().get<TransformComponent>(entity)->local.position.x, 3.0f, 1e-5f);
    CHECK(f.editor->undo());
    CHECK_NEAR(f.scene.world().get<TransformComponent>(entity)->local.position.x, 0.0f, 1e-5f);
    CHECK(f.editor->redo());
    CHECK_NEAR(f.scene.world().get<TransformComponent>(entity)->local.position.y, 4.0f, 1e-5f);
}

TEST_CASE("editor/delete and undo restores entity") {
    EditorFixture f;
    const Entity entity = f.editor->createNode("PointLight3D");
    CHECK(f.editor->deleteEntity(entity));
    CHECK_EQ(f.scene.entities().size(), usize{0});
    CHECK(f.editor->undo());
    CHECK_EQ(f.scene.entities().size(), usize{1});
    CHECK(f.scene.findByName("PointLight3D").valid());
}

TEST_CASE("editor/play mode restores the scene") {
    EditorFixture f;
    const Entity entity = f.editor->createNode("Node3D");
    auto* transform = f.scene.world().get<TransformComponent>(entity);

    f.editor->play();
    CHECK(f.editor->playing());
    transform->local.position = {99, 99, 99};
    f.scene.updateTransforms();

    f.editor->stop();
    CHECK(!f.editor->playing());
    const Entity restored = f.scene.findByName("Node3D");
    CHECK(restored.valid());
    CHECK_NEAR(f.scene.world().get<TransformComponent>(restored)->local.position.x, 0.0f, 1e-5f);
}

TEST_CASE("editor/scene save and load") {
    EditorFixture f;
    f.editor->createNode("RigidBody3D");
    f.editor->createNode("Camera3D");
    const std::string path = "./test_output/editor_scene.json";
    CHECK(f.editor->saveScene(path));

    EditorFixture g;
    CHECK(g.editor->loadScene(path));
    CHECK_EQ(g.scene.entities().size(), usize{2});
    CHECK(g.scene.findByName("RigidBody3D").valid());
    CHECK(g.scene.findByName("Camera3D").valid());

    CHECK(g.editor->newScene());
    CHECK_EQ(g.scene.entities().size(), usize{0});
}

TEST_CASE("editor/inspector lists components with summaries") {
    EditorFixture f;
    const Entity entity = f.editor->createNode("RigidBody3D");
    const auto info = f.editor->inspect(entity);
    bool hasRigidBody = false;
    bool hasBoxCollider = false;
    for (const auto& component : info) {
        if (component.name == "RigidBody") {
            hasRigidBody = true;
            CHECK(!component.summary.empty());
        }
        if (component.name == "BoxCollider") hasBoxCollider = true;
    }
    CHECK(hasRigidBody);
    CHECK(hasBoxCollider);
}

TEST_CASE("editor/reparent with undo") {
    EditorFixture f;
    const Entity parent = f.editor->createNode("Node3D");
    const Entity child = f.editor->createNode("Node3D");
    CHECK(f.editor->reparent(child, parent));
    CHECK(f.scene.world().get<HierarchyComponent>(child)->parent == parent);
    CHECK(f.editor->undo());
    // After the snapshot restore both entities exist again, disconnected.
    CHECK_EQ(f.scene.entities().size(), usize{2});
    for (const Entity entity : f.scene.entities()) {
        const auto* hierarchy = f.scene.world().get<HierarchyComponent>(entity);
        CHECK(hierarchy != nullptr);
        if (hierarchy) CHECK(!hierarchy->parent.valid());
    }
}
