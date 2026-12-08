#include "phoenix/physics/Physics.hpp"

#include "phoenix/core/Log.hpp"

#include <algorithm>
#include <cmath>

namespace phx {
namespace {

struct BodyView {
    Entity entity;
    Transform* transform = nullptr; // points at TransformComponent::local
    RigidBody* body = nullptr;
    AABB box;
    bool isSphere = false;
    Vec3 sphereCenter{};
    f32 sphereRadius = 0.0f;

    [[nodiscard]] f32 invMass() const { return body ? body->inverseMass() : 0.0f; }
    [[nodiscard]] f32 restitution() const { return body ? body->restitution : 0.2f; }
    [[nodiscard]] bool dynamic() const { return body && !body->kinematic; }
};

AABB boxFor(const Transform& transform, const BoxCollider& collider) {
    const Vec3 center = transform.position + collider.offset;
    AABB box;
    box.expand(center - collider.halfExtents);
    box.expand(center + collider.halfExtents);
    return box;
}

AABB boxForSphere(const Vec3& center, f32 radius) {
    AABB box;
    box.expand(center - Vec3{radius, radius, radius});
    box.expand(center + Vec3{radius, radius, radius});
    return box;
}

void applyImpulse(BodyView& a, BodyView& b, const Vec3& normal, f32 restitution) {
    const Vec3 relativeVelocity = (a.body ? a.body->velocity : Vec3{}) -
                                  (b.body ? b.body->velocity : Vec3{});
    const f32 velocityAlongNormal = relativeVelocity.dot(normal);
    if (velocityAlongNormal > 0.0f) return; // separating

    const f32 invMassSum = a.invMass() + b.invMass();
    if (invMassSum <= 0.0f) return;

    const f32 j = -(1.0f + restitution) * velocityAlongNormal / invMassSum;
    const Vec3 impulse = normal * j;
    if (a.dynamic()) a.body->velocity += impulse * a.invMass();
    if (b.dynamic()) b.body->velocity -= impulse * b.invMass();

    // Approximate friction: damp the tangential velocity a bit.
    const Vec3 tangentVelocity =
        relativeVelocity - normal * velocityAlongNormal;
    if (tangentVelocity.lengthSquared() > 1e-8f) {
        const Vec3 tangent = tangentVelocity.normalized();
        const f32 frictionImpulse =
            -relativeVelocity.dot(tangent) / invMassSum * 0.3f;
        if (a.dynamic()) a.body->velocity += tangent * frictionImpulse * a.invMass();
        if (b.dynamic()) b.body->velocity -= tangent * frictionImpulse * b.invMass();
    }
}

} // namespace

bool PhysicsSystem::intersectAABB(const AABB& a, const AABB& b, Vec3& normal, f32& penetration) {
    if (!a.valid() || !b.valid()) return false;
    const f32 overlapX = std::min(a.max.x, b.max.x) - std::max(a.min.x, b.min.x);
    const f32 overlapY = std::min(a.max.y, b.max.y) - std::max(a.min.y, b.min.y);
    const f32 overlapZ = std::min(a.max.z, b.max.z) - std::max(a.min.z, b.min.z);
    if (overlapX <= 0.0f || overlapY <= 0.0f || overlapZ <= 0.0f) return false;

    // Minimum translation axis.
    if (overlapX <= overlapY && overlapX <= overlapZ) {
        penetration = overlapX;
        normal = {a.center().x < b.center().x ? -1.0f : 1.0f, 0, 0};
    } else if (overlapY <= overlapX && overlapY <= overlapZ) {
        penetration = overlapY;
        normal = {0, a.center().y < b.center().y ? -1.0f : 1.0f, 0};
    } else {
        penetration = overlapZ;
        normal = {0, 0, a.center().z < b.center().z ? -1.0f : 1.0f};
    }
    return true;
}

bool PhysicsSystem::intersectSphereAABB(const Vec3& center, f32 radius, const AABB& box,
                                        Vec3& normal, f32& penetration) {
    const Vec3 closest{clamp(center.x, box.min.x, box.max.x),
                       clamp(center.y, box.min.y, box.max.y),
                       clamp(center.z, box.min.z, box.max.z)};
    const Vec3 delta = center - closest;
    const f32 distanceSq = delta.lengthSquared();
    if (distanceSq > radius * radius) return false;

    if (distanceSq > 1e-8f) {
        const f32 distance = std::sqrt(distanceSq);
        normal = delta / distance;
        penetration = radius - distance;
    } else {
        // Center inside the box: push out along the nearest face.
        f32 best = box.max.x - center.x;
        normal = {1, 0, 0};
        f32 candidate = center.x - box.min.x;
        if (candidate < best) { best = candidate; normal = {-1, 0, 0}; }
        candidate = box.max.y - center.y;
        if (candidate < best) { best = candidate; normal = {0, 1, 0}; }
        candidate = center.y - box.min.y;
        if (candidate < best) { best = candidate; normal = {0, -1, 0}; }
        candidate = box.max.z - center.z;
        if (candidate < best) { best = candidate; normal = {0, 0, 1}; }
        candidate = center.z - box.min.z;
        if (candidate < best) { best = candidate; normal = {0, 0, -1}; }
        penetration = radius + best;
    }
    return true;
}

bool PhysicsSystem::intersectSphereSphere(const Vec3& centerA, f32 radiusA, const Vec3& centerB,
                                          f32 radiusB, Vec3& normal, f32& penetration) {
    const Vec3 delta = centerA - centerB;
    const f32 distanceSq = delta.lengthSquared();
    const f32 radiusSum = radiusA + radiusB;
    if (distanceSq > radiusSum * radiusSum || distanceSq < 1e-12f) return false;
    const f32 distance = std::sqrt(distanceSq);
    normal = delta / distance;
    penetration = radiusSum - distance;
    return true;
}

void PhysicsSystem::step(Scene& scene, f32 deltaSeconds) {
    if (deltaSeconds <= 0.0f) return;
    m_contacts.clear();
    integrate(scene, deltaSeconds);
    updateCharacters(scene, deltaSeconds);
    for (u32 iteration = 0; iteration < m_settings.solverIterations; ++iteration) {
        resolveCollisions(scene);
        resolveGround(scene);
    }
    scene.updateTransforms();
}

void PhysicsSystem::integrate(Scene& scene, f32 deltaSeconds) {
    scene.world().each<TransformComponent, RigidBody>(
        [&](Entity, TransformComponent& transform, RigidBody& body) {
            if (body.kinematic) return;
            if (body.useGravity) body.velocity += m_settings.gravity * deltaSeconds;
            body.velocity *= (1.0f - body.linearDamping);
            transform.local.position += body.velocity * deltaSeconds;
        });
}

void PhysicsSystem::updateCharacters(Scene& scene, f32 deltaSeconds) {
    scene.world().each<TransformComponent, CharacterController>(
        [&](Entity, TransformComponent& transform, CharacterController& character) {
            character.velocity.x = character.wishDirection.x * character.moveSpeed;
            character.velocity.z = character.wishDirection.z * character.moveSpeed;
            character.velocity.y += character.gravity * deltaSeconds;
            if (character.jumpRequested && character.grounded) {
                character.velocity.y = character.jumpSpeed;
                character.grounded = false;
            }
            character.jumpRequested = false;
            transform.local.position += character.velocity * deltaSeconds;

            // Ground plane.
            const f32 feet =
                transform.local.position.y - character.height * 0.5f;
            if (m_settings.enableGroundPlane && feet <= m_settings.groundPlaneY) {
                transform.local.position.y =
                    m_settings.groundPlaneY + character.height * 0.5f;
                character.velocity.y = 0.0f;
                character.grounded = true;
            } else if (character.velocity.y > 0.0f) {
                character.grounded = false;
            }

            // Simple collide-and-slide against static box colliders.
            const Vec3 center = transform.local.position;
            const AABB characterBox = [&] {
                AABB box;
                box.expand(center - Vec3{character.radius, character.height * 0.5f,
                                         character.radius});
                box.expand(center + Vec3{character.radius, character.height * 0.5f,
                                         character.radius});
                return box;
            }();
            scene.world().each<TransformComponent, BoxCollider>(
                [&](Entity, TransformComponent& otherTransform, BoxCollider& collider) {
                    const AABB otherBox = boxFor(otherTransform.local, collider);
                    Vec3 normal;
                    f32 penetration = 0.0f;
                    if (intersectAABB(characterBox, otherBox, normal, penetration)) {
                        // Push out along the horizontal axes only; vertical is
                        // handled by the ground plane.
                        if (std::abs(normal.y) < 0.5f) {
                            transform.local.position.x += normal.x * penetration;
                            transform.local.position.z += normal.z * penetration;
                            character.velocity.x = 0.0f;
                            character.velocity.z = 0.0f;
                        }
                    }
                });
        });
}

void PhysicsSystem::resolveCollisions(Scene& scene) {
    std::vector<BodyView> bodies;
    scene.world().each<TransformComponent>(
        [&](Entity entity, TransformComponent& transform) {
            auto* body = scene.world().get<RigidBody>(entity);
            auto* box = scene.world().get<BoxCollider>(entity);
            auto* sphere = scene.world().get<SphereCollider>(entity);
            if (!body && !box && !sphere) return;

            BodyView view;
            view.entity = entity;
            view.transform = &transform.local;
            view.body = body;
            if (box) view.box = boxFor(transform.local, *box);
            if (sphere) {
                view.isSphere = true;
                view.sphereCenter = transform.local.position + sphere->offset;
                view.sphereRadius = sphere->radius;
                view.box = boxForSphere(view.sphereCenter, sphere->radius);
            }
            if (!view.box.valid()) return;
            bodies.push_back(view);
        });

    for (usize i = 0; i < bodies.size(); ++i) {
        for (usize j = i + 1; j < bodies.size(); ++j) {
            BodyView& a = bodies[i];
            BodyView& b = bodies[j];
            if (!a.dynamic() && !b.dynamic()) continue;

            Vec3 normal;
            f32 penetration = 0.0f;
            bool hit = false;
            if (a.isSphere && b.isSphere) {
                hit = intersectSphereSphere(a.sphereCenter, a.sphereRadius, b.sphereCenter,
                                            b.sphereRadius, normal, penetration);
            } else if (a.isSphere) {
                hit = intersectSphereAABB(a.sphereCenter, a.sphereRadius, b.box, normal,
                                          penetration);
            } else if (b.isSphere) {
                hit = intersectSphereAABB(b.sphereCenter, b.sphereRadius, a.box, normal,
                                          penetration);
                normal = -normal;
            } else {
                hit = intersectAABB(a.box, b.box, normal, penetration);
            }
            if (!hit) continue;

            m_contacts.push_back({a.entity, b.entity, normal, penetration});
            applyImpulse(a, b, normal, std::min(a.restitution(), b.restitution()));

            // Positional correction.
            const f32 invMassSum = a.invMass() + b.invMass();
            if (invMassSum <= 0.0f) continue;
            const f32 correction =
                std::max(penetration - m_settings.penetrationSlop, 0.0f) /
                invMassSum * m_settings.positionalCorrection;
            if (a.dynamic()) {
                a.transform->position += normal * (correction * a.invMass());
                if (a.isSphere) a.sphereCenter += normal * (correction * a.invMass());
            }
            if (b.dynamic()) {
                b.transform->position -= normal * (correction * b.invMass());
                if (b.isSphere) b.sphereCenter -= normal * (correction * b.invMass());
            }

            // Refresh cached boxes after moving.
            if (a.isSphere) a.box = boxForSphere(a.sphereCenter, a.sphereRadius);
            if (b.isSphere) b.box = boxForSphere(b.sphereCenter, b.sphereRadius);
        }
    }
}

void PhysicsSystem::resolveGround(Scene& scene) {
    if (!m_settings.enableGroundPlane) return;
    scene.world().each<TransformComponent, RigidBody>(
        [&](Entity entity, TransformComponent& transform, RigidBody& body) {
            if (body.kinematic) return;
            f32 lowest = transform.local.position.y;
            if (auto* box = scene.world().get<BoxCollider>(entity))
                lowest = transform.local.position.y + box->offset.y - box->halfExtents.y;
            else if (auto* sphere = scene.world().get<SphereCollider>(entity))
                lowest = transform.local.position.y + sphere->offset.y - sphere->radius;

            if (lowest < m_settings.groundPlaneY) {
                const f32 penetration = m_settings.groundPlaneY - lowest;
                transform.local.position.y += penetration;
                if (body.velocity.y < 0.0f) {
                    body.velocity.y = -body.velocity.y * body.restitution;
                    if (std::abs(body.velocity.y) < 0.5f) body.velocity.y = 0.0f;
                }
                // Ground friction.
                body.velocity.x *= (1.0f - body.friction);
                body.velocity.z *= (1.0f - body.friction);
                m_contacts.push_back({entity, Entity{}, {0, 1, 0}, penetration});
            }
        });
}

} // namespace phx
