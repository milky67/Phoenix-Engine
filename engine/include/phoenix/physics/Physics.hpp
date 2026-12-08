#pragma once

#include "phoenix/math/Math.hpp"
#include "phoenix/scene/Scene.hpp"

#include <vector>

namespace phx {

// Dynamic body attached to an entity with a TransformComponent.
struct RigidBody {
    Vec3 velocity{};
    f32 mass = 1.0f;
    f32 restitution = 0.3f;
    f32 friction = 0.4f;
    f32 linearDamping = 0.01f;
    bool useGravity = true;
    bool kinematic = false;

    [[nodiscard]] f32 inverseMass() const { return mass > 0.0f ? 1.0f / mass : 0.0f; }
};

// Colliders are axis-aligned in this revision: rotation is used for rendering
// but not for collision shape orientation (documented limitation).
struct BoxCollider {
    Vec3 halfExtents{0.5f, 0.5f, 0.5f};
    Vec3 offset{};
};

struct SphereCollider {
    f32 radius = 0.5f;
    Vec3 offset{};
};

// Kinematic character with gravity, jumping and simple collide-and-slide.
struct CharacterController {
    f32 moveSpeed = 5.0f;
    f32 jumpSpeed = 6.0f;
    f32 gravity = -20.0f;
    f32 radius = 0.35f;
    f32 height = 1.6f;
    bool grounded = false;
    Vec3 wishDirection{};
    bool jumpRequested = false;
    Vec3 velocity{};
};

struct PhysicsSettings {
    Vec3 gravity{0.0f, -9.81f, 0.0f};
    bool enableGroundPlane = true;
    f32 groundPlaneY = 0.0f;
    f32 positionalCorrection = 0.8f;
    f32 penetrationSlop = 0.001f;
    u32 solverIterations = 4;
};

struct Contact {
    Entity a;
    Entity b;
    Vec3 normal{};
    f32 penetration = 0.0f;
};

class PhysicsSystem {
public:
    explicit PhysicsSystem(PhysicsSettings settings = {}) : m_settings(settings) {}

    // Advances the simulation by deltaSeconds (call from the scheduler's
    // FixedUpdate phase so behaviour is deterministic).
    void step(Scene& scene, f32 deltaSeconds);

    [[nodiscard]] const std::vector<Contact>& contacts() const { return m_contacts; }
    [[nodiscard]] PhysicsSettings& settings() { return m_settings; }
    [[nodiscard]] const PhysicsSettings& settings() const { return m_settings; }

    // Collision queries (also used by picking and tests).
    static bool intersectAABB(const AABB& a, const AABB& b, Vec3& normal, f32& penetration);
    static bool intersectSphereAABB(const Vec3& center, f32 radius, const AABB& box,
                                    Vec3& normal, f32& penetration);
    static bool intersectSphereSphere(const Vec3& centerA, f32 radiusA, const Vec3& centerB,
                                      f32 radiusB, Vec3& normal, f32& penetration);

private:
    void integrate(Scene& scene, f32 deltaSeconds);
    void updateCharacters(Scene& scene, f32 deltaSeconds);
    void resolveCollisions(Scene& scene);
    void resolveGround(Scene& scene);

    PhysicsSettings m_settings;
    std::vector<Contact> m_contacts;
};

} // namespace phx
