#include "TestHarness.hpp"

#include "phoenix/physics/Physics.hpp"

using namespace phx;

TEST_CASE("physics/aabb intersection") {
    const AABB a{{0, 0, 0}, {1, 1, 1}};
    const AABB b{{0.5f, 0.5f, 0.5f}, {2, 2, 2}};
    Vec3 normal;
    f32 penetration = 0;
    CHECK(PhysicsSystem::intersectAABB(a, b, normal, penetration));
    CHECK_NEAR(penetration, 0.5f, 1e-5f);
    CHECK_NEAR(std::abs(normal.x) + std::abs(normal.y) + std::abs(normal.z), 1.0f, 1e-5f);

    const AABB far{{5, 5, 5}, {6, 6, 6}};
    CHECK(!PhysicsSystem::intersectAABB(a, far, normal, penetration));
}

TEST_CASE("physics/sphere aabb intersection") {
    const AABB box{{-1, -1, -1}, {1, 1, 1}};
    Vec3 normal;
    f32 penetration = 0;
    CHECK(PhysicsSystem::intersectSphereAABB({1.5f, 0, 0}, 1.0f, box, normal, penetration));
    CHECK_NEAR(penetration, 0.5f, 1e-5f);
    CHECK_NEAR(normal.x, 1.0f, 1e-5f);

    CHECK(!PhysicsSystem::intersectSphereAABB({5, 0, 0}, 1.0f, box, normal, penetration));
}

TEST_CASE("physics/sphere sphere intersection") {
    Vec3 normal;
    f32 penetration = 0;
    CHECK(PhysicsSystem::intersectSphereSphere({0, 0, 0}, 1.0f, {1.5f, 0, 0}, 1.0f, normal,
                                               penetration));
    CHECK_NEAR(penetration, 0.5f, 1e-5f);
    CHECK_NEAR(normal.x, -1.0f, 1e-5f);
    CHECK(!PhysicsSystem::intersectSphereSphere({0, 0, 0}, 1.0f, {5, 0, 0}, 1.0f, normal,
                                                penetration));
}

TEST_CASE("physics/free fall comes to rest on the ground") {
    Scene scene;
    const Entity body = scene.createEntity("Body");
    scene.world().add<BoxCollider>(body, BoxCollider{{0.5f, 0.5f, 0.5f}, {}});
    scene.world().add<RigidBody>(body, RigidBody{});
    scene.world().get<TransformComponent>(body)->local.position = {0, 5, 0};

    PhysicsSystem physics;
    for (int i = 0; i < 400; ++i) physics.step(scene, 1.0f / 60.0f);

    const auto* transform = scene.world().get<TransformComponent>(body);
    CHECK_MSG(transform->local.position.y > 0.45f,
              "body fell through the ground: " + std::to_string(transform->local.position.y));
    CHECK(transform->local.position.y < 0.6f);
    CHECK_NEAR(scene.world().get<RigidBody>(body)->velocity.y, 0.0f, 0.6f);
}

TEST_CASE("physics/boxes do not interpenetrate") {
    Scene scene;
    const Entity lower = scene.createEntity("Lower");
    scene.world().add<BoxCollider>(lower, BoxCollider{{0.5f, 0.5f, 0.5f}, {}});
    scene.world().add<RigidBody>(lower, RigidBody{});
    scene.world().get<TransformComponent>(lower)->local.position = {0, 0.5f, 0};

    const Entity upper = scene.createEntity("Upper");
    scene.world().add<BoxCollider>(upper, BoxCollider{{0.5f, 0.5f, 0.5f}, {}});
    scene.world().add<RigidBody>(upper, RigidBody{});
    scene.world().get<TransformComponent>(upper)->local.position = {0, 1.8f, 0};

    PhysicsSystem physics;
    for (int i = 0; i < 400; ++i) physics.step(scene, 1.0f / 60.0f);

    const f32 lowerY = scene.world().get<TransformComponent>(lower)->local.position.y;
    const f32 upperY = scene.world().get<TransformComponent>(upper)->local.position.y;
    CHECK(upperY > lowerY);
    CHECK_MSG(upperY - lowerY > 0.9f, "boxes interpenetrated: " + std::to_string(upperY - lowerY));
}

TEST_CASE("physics/character controller grounding and jump") {
    Scene scene;
    const Entity character = scene.createEntity("Character");
    scene.world().add<CharacterController>(character, CharacterController{});
    auto* transform = scene.world().get<TransformComponent>(character);
    transform->local.position = {0, 0.8f, 0}; // feet exactly on the ground

    PhysicsSystem physics;
    CharacterController* controller = scene.world().get<CharacterController>(character);
    physics.step(scene, 1.0f / 60.0f);
    CHECK(controller->grounded);

    controller->jumpRequested = true;
    physics.step(scene, 1.0f / 60.0f);
    CHECK(controller->velocity.y > 0.0f);
    CHECK(!controller->grounded);

    for (int i = 0; i < 200; ++i) physics.step(scene, 1.0f / 60.0f);
    CHECK(controller->grounded); // landed again
}

TEST_CASE("physics/contact reporting") {
    Scene scene;
    const Entity a = scene.createEntity("A");
    scene.world().add<BoxCollider>(a, BoxCollider{{0.5f, 0.5f, 0.5f}, {}});
    scene.world().add<RigidBody>(a, RigidBody{});
    scene.world().get<TransformComponent>(a)->local.position = {0, 0.5f, 0};

    const Entity b = scene.createEntity("B");
    scene.world().add<BoxCollider>(b, BoxCollider{{0.5f, 0.5f, 0.5f}, {}});
    scene.world().add<RigidBody>(b, RigidBody{});
    scene.world().get<TransformComponent>(b)->local.position = {0.6f, 0.5f, 0};

    PhysicsSystem physics;
    physics.step(scene, 1.0f / 60.0f);
    CHECK(!physics.contacts().empty());
}
