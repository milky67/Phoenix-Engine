#include "TestHarness.hpp"

#include "phoenix/core/FeatureRegistry.hpp"
#include "phoenix/physics/Physics.hpp"
#include "phoenix/scene/NodeRegistry.hpp"

using namespace phx;

TEST_CASE("registry/node types instantiate") {
    NodeRegistry& registry = NodeRegistry::instance();
    registry.registerBuiltins();
    CHECK(registry.builtinsRegistered());
    CHECK(registry.nodeTypes().size() >= 10);

    Scene scene;
    for (const auto& nodeType : registry.nodeTypes()) {
        const Entity entity = registry.createNode(scene, nodeType.name);
        CHECK_MSG(entity.valid(), "failed to create node type " + nodeType.name);
        CHECK(scene.world().get<TransformComponent>(entity) != nullptr);
        CHECK(scene.world().get<NameComponent>(entity) != nullptr);
    }
    CHECK_EQ(scene.entities().size(), registry.nodeTypes().size());
}

TEST_CASE("registry/component lookup by name and type") {
    NodeRegistry& registry = NodeRegistry::instance();
    registry.registerBuiltins();
    CHECK(registry.findComponent(typeId<RigidBody>()) != nullptr);
    const auto* byName = registry.findComponent("BoxCollider");
    CHECK(byName != nullptr);
    if (byName) CHECK_EQ(byName->type, typeId<BoxCollider>());
    CHECK(registry.findComponent("DoesNotExist") == nullptr);
}

TEST_CASE("registry/scene serialization through registry serializers") {
    NodeRegistry& registry = NodeRegistry::instance();
    registry.registerBuiltins();

    Scene scene;
    applyRegistrySerializers(registry, scene);
    const Entity body = registry.createNode(scene, "RigidBody3D");
    scene.world().get<RigidBody>(body)->mass = 7.5f;
    scene.world().get<BoxCollider>(body)->halfExtents = {0.25f, 0.5f, 0.75f};
    scene.world().get<TransformComponent>(body)->local.position = {1, 2, 3};

    const std::string text = scene.serialize();

    Scene loaded;
    applyRegistrySerializers(registry, loaded);
    CHECK(loaded.deserialize(text));
    const Entity loadedBody = loaded.findByName("RigidBody3D");
    CHECK(loadedBody.valid());
    const auto* loadedRigid = loaded.world().get<RigidBody>(loadedBody);
    CHECK(loadedRigid != nullptr);
    if (loadedRigid) CHECK_NEAR(loadedRigid->mass, 7.5f, 1e-5f);
    const auto* loadedBox = loaded.world().get<BoxCollider>(loadedBody);
    CHECK(loadedBox != nullptr);
    if (loadedBox) CHECK_NEAR(loadedBox->halfExtents.z, 0.75f, 1e-5f);
    CHECK_NEAR(loaded.world().get<TransformComponent>(loadedBody)->local.position.y, 2.0f,
               1e-5f);
}

TEST_CASE("feature registry/statuses are honest") {
    FeatureRegistry& registry = FeatureRegistry::instance();
    registry.registerBuiltins();
    CHECK(registry.features().size() > 30);

    for (const Feature& feature : registry.features()) {
        CHECK_MSG(!feature.name.empty(), "feature with empty name");
        CHECK_MSG(!feature.module.empty(), "feature without module: " + feature.name);
        // Never production-ready without both tests and runtime verification.
        if (feature.status == FeatureStatus::ProductionReady) {
            CHECK_MSG(feature.tests, "PRODUCTION_READY without tests: " + feature.name);
            CHECK_MSG(feature.runtimeSupport,
                      "PRODUCTION_READY without runtime verification: " + feature.name);
        }
        // Dependencies must exist in the registry.
        for (const std::string& dependency : feature.dependencies) {
            CHECK_MSG(registry.find(dependency) != nullptr,
                      "unknown dependency '" + dependency + "' of " + feature.name);
        }
    }

    const std::string markdown = registry.toMarkdown();
    CHECK(markdown.find("Phoenix Engine - Feature Registry") != std::string::npos);
    CHECK(markdown.find("| Feature | Status |") != std::string::npos);

    CHECK(registry.find("Vulkan instance/device") != nullptr);
    CHECK(registry.find("Cloth simulation") != nullptr);
    CHECK_EQ(registry.count(FeatureStatus::ProductionReady), usize{0});
}
