#include "TestHarness.hpp"

#include "phoenix/ai/AI.hpp"
#include "phoenix/animation/IK.hpp"
#include "phoenix/cinematic/Timeline.hpp"
#include "phoenix/math/Math.hpp"
#include "phoenix/physics/Cloth.hpp"
#include "phoenix/renderer/Mesh.hpp"
#include "phoenix/vfx/Particles.hpp"
#include "phoenix/world/World.hpp"

#include <algorithm>
#include <cmath>

using namespace phx;

// ---------------------------------------------------------------------------
// IK
// ---------------------------------------------------------------------------
TEST_CASE("ik/fabrik reaches a reachable target") {
    std::vector<Vec3> joints{{0, 0, 0}, {0, 1, 0}, {0, 2, 0}, {0, 3, 0}};
    const Vec3 root = joints[0];
    const IKResult result = solveFABRIK(joints, {1.0f, 2.0f, 0.5f}, 32, 1e-2f);
    CHECK(result.reached);
    CHECK_NEAR((joints.back() - Vec3{1.0f, 2.0f, 0.5f}).length(), 0.0f, 2e-2f);
    CHECK_NEAR((joints[0] - root).length(), 0.0f, 1e-5f); // root fixed
    for (usize i = 0; i + 1 < joints.size(); ++i)
        CHECK_NEAR((joints[i + 1] - joints[i]).length(), 1.0f, 1e-2f);
}

TEST_CASE("ik/fabrik stretches toward unreachable targets") {
    std::vector<Vec3> joints{{0, 0, 0}, {0, 1, 0}, {0, 2, 0}};
    const IKResult result = solveFABRIK(joints, {0, 100, 0}, 16, 1e-2f);
    CHECK(!result.reached);
    CHECK_NEAR(joints.back().y, 2.0f, 1e-3f);
    CHECK_NEAR(joints[1].x, 0.0f, 1e-3f);
}

TEST_CASE("ik/ccd reaches target with constraints") {
    std::vector<Vec3> joints{{0, 0, 0}, {0, 1, 0}, {0, 2, 0}};
    std::vector<f32> maxAngles{kPi, kPi, kPi};
    const IKResult result = solveCCD(joints, {1.5f, 1.0f, 0.0f}, 64, 1e-2f, &maxAngles);
    CHECK(result.reached || result.error < 0.1f);
    for (usize i = 0; i + 1 < joints.size(); ++i)
        CHECK_NEAR((joints[i + 1] - joints[i]).length(), 1.0f, 1e-2f);
}

TEST_CASE("ik/two bone preserves lengths and reaches") {
    std::vector<Vec3> joints{{0, 0, 0}, {0, 1, 0}, {0, 2, 0}};
    const Vec3 target{1.2f, 1.2f, 0.0f};
    const IKResult result = solveTwoBoneIK(joints, target, {0, 0, 1});
    CHECK(result.reached);
    CHECK_NEAR((joints[2] - target).length(), 0.0f, 1e-2f);
    CHECK_NEAR((joints[1] - joints[0]).length(), 1.0f, 1e-3f);
    CHECK_NEAR((joints[2] - joints[1]).length(), 1.0f, 1e-3f);
    // Elbow bends toward the pole (positive Z).
    CHECK(joints[1].z > 0.0f);
}

TEST_CASE("ik/look at aims forward axis") {
    const Quat q = solveLookAt({0, 0, 0}, {5, 0, 0});
    const Vec3 forward = q.rotate({0, 0, -1});
    CHECK_NEAR(forward.x, 1.0f, 1e-3f);
    CHECK_NEAR(forward.y, 0.0f, 1e-3f);
    CHECK_NEAR(forward.z, 0.0f, 1e-3f);
}

// ---------------------------------------------------------------------------
// Cloth / hair
// ---------------------------------------------------------------------------
TEST_CASE("cloth/hangs from pinned row") {
    Cloth cloth;
    ClothSettings settings;
    settings.resolutionX = 10;
    settings.resolutionY = 10;
    settings.width = 1.0f;
    settings.height = 1.0f;
    cloth.create(settings);
    cloth.pinRow(0);
    const Vec3 pinned = cloth.particles()[0].position;

    for (int i = 0; i < 120; ++i) cloth.update(1.0f / 60.0f);

    CHECK_NEAR(cloth.particles()[0].position.x, pinned.x, 1e-4f);
    CHECK_NEAR(cloth.particles()[0].position.y, pinned.y, 1e-4f);
    const ClothParticle& bottom = cloth.particles()[90];
    CHECK_MSG(bottom.position.y < pinned.y - 0.2f,
              "cloth did not sag: " + std::to_string(bottom.position.y));
    CHECK(std::isfinite(bottom.position.x) && std::isfinite(bottom.position.y));
    CHECK(cloth.bounds().valid());
    CHECK_EQ(cloth.triangleIndices().size(), usize{9 * 9 * 6});
}

TEST_CASE("cloth/collides with spheres") {
    Cloth cloth;
    ClothSettings settings;
    settings.resolutionX = 8;
    settings.resolutionY = 8;
    cloth.create(settings);
    cloth.pinRow(0);
    cloth.addSphereCollider({0, 0.5f, 0}, 0.4f);
    for (int i = 0; i < 90; ++i) cloth.update(1.0f / 60.0f);
    // No particle may be inside the collider.
    for (const auto& particle : cloth.particles()) {
        CHECK((particle.position - Vec3{0, 0.5f, 0}).length() >= 0.4f - 1e-3f);
    }
}

TEST_CASE("hair/segments preserved and roots pinned") {
    HairSimulation hair;
    HairSettings settings;
    settings.strandCount = 8;
    settings.segments = 5;
    settings.length = 0.5f;
    hair.create(settings, {0, 2, 0});
    hair.setLod(3);
    CHECK_EQ(hair.simulatedStrands(), u32{3});

    for (int i = 0; i < 60; ++i) hair.update(1.0f / 60.0f);
    const HairStrand& strand = hair.strands()[0];
    CHECK((strand.position[0] - strand.root).length() < 1e-4f);
    const f32 segment = 0.5f / 5.0f;
    for (usize i = 0; i + 1 < strand.position.size(); ++i) {
        const f32 length = (strand.position[i + 1] - strand.position[i]).length();
        CHECK_MSG(std::abs(length - segment) < segment * 0.5f,
                  "hair segment stretched to " + std::to_string(length));
        CHECK(std::isfinite(length));
    }
    // LOD strands keep their rest pose.
    CHECK((hair.strands()[7].position[0] - hair.strands()[7].root).length() < 1e-4f);
}

// ---------------------------------------------------------------------------
// Particles
// ---------------------------------------------------------------------------
TEST_CASE("particles/burst lifetime and cap") {
    ParticleSystem particles;
    ParticleEmitterSettings settings;
    settings.maxParticles = 16;
    settings.spawnRate = 0.0f;
    settings.lifetime = 0.5f;
    particles.configure(settings);

    particles.emitBurst(10);
    CHECK_EQ(particles.aliveCount(), usize{10});
    particles.update(0.25f);
    CHECK_EQ(particles.aliveCount(), usize{10});
    particles.update(0.3f); // total age 0.55 > lifetime
    CHECK_EQ(particles.aliveCount(), usize{0});

    particles.emitBurst(100); // capped by maxParticles
    CHECK(particles.aliveCount() <= usize{16});
}

TEST_CASE("particles/gravity and over-life interpolation") {
    ParticleSystem particles;
    ParticleEmitterSettings settings;
    settings.maxParticles = 8;
    settings.spawnRate = 0.0f;
    settings.lifetime = 1.0f;
    settings.gravity = {0, -10, 0};
    settings.initialVelocity = {0, 0, 0};
    settings.velocitySpread = 0.0f;
    settings.startColor = {0, 0, 0, 1};
    settings.endColor = {1, 1, 1, 0};
    particles.configure(settings);
    particles.emitBurst(1);
    const f32 initialY = particles.particles()[0].velocity.y;
    particles.update(0.25f);
    const Particle& particle = particles.particles()[0];
    CHECK(particle.velocity.y < initialY);
    CHECK_NEAR(particle.color.x, 0.25f, 1e-2f);
    CHECK_NEAR(particle.color.w, 0.75f, 1e-2f);
}

TEST_CASE("particles/spawn rate and attraction") {
    ParticleSystem particles;
    ParticleEmitterSettings settings;
    settings.maxParticles = 64;
    settings.spawnRate = 100.0f;
    settings.lifetime = 5.0f;
    settings.gravity = {};
    particles.configure(settings);
    particles.update(0.1f);
    CHECK(particles.aliveCount() >= usize{8});
    CHECK(particles.totalSpawned() >= u64{8});

    particles.clearAttractors();
    particles.addAttractor({0, 0, 0}, 10.0f, 100.0f);
    // Give the particles some velocity away from the attractor first.
    for (int i = 0; i < 10; ++i) particles.update(1.0f / 60.0f);
    CHECK(particles.aliveCount() > usize{0});
}

// ---------------------------------------------------------------------------
// AI
// ---------------------------------------------------------------------------
TEST_CASE("ai/navigation path around obstacles") {
    NavigationGrid grid;
    grid.resize(10, 10);
    for (u32 z = 0; z < 10; ++z) grid.setWalkable(5, z, false); // wall at x=5
    grid.setWalkable(5, 0, true); // gap at z=0

    const auto path = grid.findPath({1, 0, 1}, {8, 0, 8}, 1.0f);
    CHECK(!path.empty());
    if (!path.empty()) {
        CHECK_NEAR(path.front().x, 1.0f, 1e-3f);
        CHECK_NEAR(path.back().x, 8.0f, 1e-3f);
        CHECK_NEAR(path.back().z, 8.0f, 1e-3f);
        // Must pass through the gap row z == 0 at x == 5.
        bool throughGap = false;
        for (const Vec3& point : path)
            if (std::abs(point.x - 5.0f) < 1e-3f && std::abs(point.z) < 1e-3f) throughGap = true;
        CHECK(throughGap);
    }

    grid.setWalkable(8, 8, false);
    CHECK(grid.findPath({1, 0, 1}, {8, 0, 8}, 1.0f).empty());
}

TEST_CASE("ai/behavior tree sequence and selector") {
    Blackboard blackboard;
    BehaviorTree tree;

    int counter = 0;
    tree.setRoot(makeSequence({makeCondition([](Blackboard&) { return true; }),
                              makeAction([&](Blackboard& bb) {
                                  counter = bb.get<int>("counter", 0) + 1;
                                  bb.set("counter", counter);
                                  return BTStatus::Success;
                              }),
                              makeAction([](Blackboard&) { return BTStatus::Success; })}));
    CHECK(tree.tick(blackboard) == BTStatus::Success);
    CHECK_EQ(blackboard.get<int>("counter", 0), 1);

    tree.setRoot(makeSequence({makeCondition([](Blackboard&) { return false; }),
                               makeAction([&](Blackboard&) {
                                   counter = 100;
                                   return BTStatus::Success;
                               })}));
    CHECK(tree.tick(blackboard) == BTStatus::Failure);
    CHECK_EQ(counter, 1); // second action never ran

    tree.setRoot(makeSelector({makeCondition([](Blackboard&) { return false; }),
                               makeCondition([](Blackboard&) { return true; })}));
    CHECK(tree.tick(blackboard) == BTStatus::Success);
}

TEST_CASE("ai/behavior tree repeat and inverter") {
    Blackboard blackboard;
    BehaviorTree tree;
    int runs = 0;
    tree.setRoot(makeRepeat(
        makeAction([&](Blackboard&) {
            ++runs;
            return BTStatus::Success;
        }),
        3));
    CHECK(tree.tick(blackboard) == BTStatus::Success);
    CHECK_EQ(runs, 3);

    tree.setRoot(makeInverter(makeCondition([](Blackboard&) { return false; })));
    CHECK(tree.tick(blackboard) == BTStatus::Success);
}

// ---------------------------------------------------------------------------
// Terrain / water
// ---------------------------------------------------------------------------
TEST_CASE("world/terrain sampling and generation") {
    Terrain terrain;
    terrain.create(9, 8.0f, 4.0f); // 1 unit per cell
    CHECK(terrain.valid());
    CHECK_NEAR(terrain.sampleHeight(0, 0), 0.0f, 1e-5f);

    terrain.setHeight(4, 4, 8.0f); // center of the grid = world origin
    CHECK_NEAR(terrain.sampleHeight(0, 0), 8.0f, 1e-4f);
    CHECK_NEAR(terrain.sampleHeight(0.5f, 0.0f), 4.0f, 1e-3f);
    CHECK_NEAR(terrain.sampleHeight(1.0f, 0.0f), 0.0f, 1e-4f);

    terrain.generate(1337, 4.0f, 4);
    f32 lowest = terrain.height(0, 0);
    f32 highest = lowest;
    for (u32 z = 0; z < 9; ++z)
        for (u32 x = 0; x < 9; ++x) {
            lowest = std::min(lowest, terrain.height(x, z));
            highest = std::max(highest, terrain.height(x, z));
        }
    CHECK(highest > lowest); // procedural terrain varies
    CHECK(highest <= terrain.maxHeight() + 1e-3f);

    CHECK(terrain.lodForDistance(1000.0f) > terrain.lodForDistance(0.0f));
}

TEST_CASE("world/water gerstner waves") {
    WaterSurface water;
    GerstnerWave wave;
    wave.direction = {1, 0};
    wave.amplitude = 0.5f;
    wave.wavelength = 10.0f;
    wave.steepness = 0.5f;
    wave.speed = 1.0f;
    water.waves = {wave};

    const f32 y0 = water.sampleHeight(3.0f, 2.0f, 0.0f);
    CHECK_NEAR(water.sampleHeight(3.0f, 2.0f, 0.0f), y0, 1e-6f);
    CHECK(std::abs(y0) <= wave.amplitude + 1e-4f);

    // Wave period: the surface repeats after 2*pi/(k*phaseSpeed).
    const f32 k = wave.waveNumber();
    const f32 period = kTwoPi / (k * wave.phaseSpeed());
    CHECK_NEAR(water.sampleHeight(3.0f, 2.0f, period), y0, 1e-3f);

    const Vec3 normal = water.sampleNormal(1.0f, 1.0f, 0.3f);
    CHECK_NEAR(normal.length(), 1.0f, 1e-4f);

    CHECK(water.buoyancyForce(0, 0, 0, -5.0f) > 0.0f);
    CHECK_NEAR(water.buoyancyForce(0, 0, 0, 5.0f), 0.0f, 1e-5f);

    const WaterSurface ocean = WaterSurface::ocean();
    CHECK(ocean.waves.size() >= 3);
}

// ---------------------------------------------------------------------------
// Cinematics
// ---------------------------------------------------------------------------
TEST_CASE("timeline/transform track sampling") {
    TransformTrack track;
    Transform a;
    a.position = {0, 0, 0};
    Transform b;
    b.position = {10, 0, 0};
    b.rotation = Quat::fromAxisAngle(kAxisY, radians(90.0f));
    track.addKey(2.0f, b); // inserted out of order
    track.addKey(0.0f, a);

    CHECK_NEAR(track.sample(0.0f).position.x, 0.0f, 1e-5f);
    CHECK_NEAR(track.sample(1.0f).position.x, 5.0f, 1e-4f);
    CHECK_NEAR(track.sample(5.0f).position.x, 10.0f, 1e-5f); // clamped
}

TEST_CASE("timeline/events and camera cuts") {
    EventTrack events;
    events.keys = {{0.5f, "footstep"}, {1.5f, "jump"}, {2.5f, "land"}};
    const auto fired = events.eventsIn(0.0f, 1.5f);
    CHECK_EQ(fired.size(), usize{2});
    CHECK_EQ(fired[0], std::string("footstep"));

    Timeline timeline;
    timeline.duration = 2.0f;
    timeline.eventTracks = {events};
    timeline.cameraCuts = {{0.0f, 0}, {1.0f, 1}};
    timeline.play();
    const auto first = timeline.update(0.6f);
    CHECK_EQ(first.size(), usize{1});
    const auto second = timeline.update(1.0f);
    CHECK_EQ(second.size(), usize{1});
    CHECK_EQ(second[0], std::string("jump"));
    CHECK_EQ(timeline.activeCamera(), u32{1});
}

TEST_CASE("timeline/applies to scene entities") {
    Scene scene;
    const Entity entity = scene.createEntity("Animated");
    Timeline timeline;
    timeline.duration = 1.0f;
    TransformTrack track;
    track.target = entity;
    Transform end;
    end.position = {0, 4, 0};
    track.addKey(0.0f, Transform{});
    track.addKey(1.0f, end);
    timeline.transformTracks.push_back(track);
    timeline.seek(0.5f);
    timeline.apply(scene);
    CHECK_NEAR(scene.world().get<TransformComponent>(entity)->local.position.y, 2.0f, 1e-4f);
}

// ---------------------------------------------------------------------------
// Procedural meshes
// ---------------------------------------------------------------------------
namespace {
// Signed volume of a triangle soup: positive when the winding is outward
// (counter-clockwise seen from outside), negative when inside-out.
f32 signedVolume(const MeshData& mesh) {
    f32 volume = 0.0f;
    for (usize i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vec3& a = mesh.vertices[mesh.indices[i]].position;
        const Vec3& b = mesh.vertices[mesh.indices[i + 1]].position;
        const Vec3& c = mesh.vertices[mesh.indices[i + 2]].position;
        volume += a.dot(b.cross(c)) / 6.0f;
    }
    return volume;
}
} // namespace

TEST_CASE("mesh/winding is outward for closed primitives") {
    CHECK(makeCubeMesh(1.0f).indices.size() > 0);
    CHECK_MSG(signedVolume(makeCubeMesh(1.0f)) > 0.0f, "cube is inside-out");
    CHECK_MSG(signedVolume(makeSphereMesh(0.5f, 24, 12)) > 0.0f, "sphere is inside-out");
    CHECK_MSG(signedVolume(makeCylinderMesh(0.5f, 1.0f)) > 0.0f, "cylinder is inside-out");
    CHECK_MSG(signedVolume(makeCapsuleMesh(0.4f, 1.6f)) > 0.0f, "capsule is inside-out");
    CHECK_MSG(signedVolume(makeTorusMesh()) > 0.0f, "torus is inside-out");
    // The cube's volume should approximate its geometric volume.
    CHECK_NEAR(signedVolume(makeCubeMesh(2.0f)), 8.0f, 1e-3f);
}

TEST_CASE("mesh/procedural primitives") {
    const MeshData capsule = makeCapsuleMesh(0.4f, 1.6f);
    CHECK(capsule.vertices.size() > 0);
    CHECK(capsule.indices.size() > 0);
    CHECK(capsule.bounds.valid());
    CHECK_NEAR(capsule.bounds.max.y, 1.6f * 0.5f, 1e-3f);
    for (const Vertex& vertex : capsule.vertices)
        CHECK_NEAR(vertex.normal.length(), 1.0f, 1e-3f);

    const MeshData cylinder = makeCylinderMesh(0.5f, 1.0f);
    CHECK(cylinder.indices.size() > 0);
    CHECK_NEAR(cylinder.bounds.max.y, 0.5f, 1e-4f);
    CHECK_NEAR(cylinder.bounds.max.x, 0.5f, 1e-4f);

    const MeshData torus = makeTorusMesh();
    CHECK(torus.indices.size() > 0);
    CHECK_NEAR(torus.bounds.max.x, 0.7f, 1e-3f); // major + minor radius

    const MeshData quad = makeQuadMesh(2.0f);
    CHECK_EQ(quad.vertices.size(), usize{4});
    CHECK_EQ(quad.indices.size(), usize{6});
    CHECK_NEAR(quad.bounds.max.x, 1.0f, 1e-5f);
}
