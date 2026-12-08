#include "TestHarness.hpp"

#include "phoenix/animation/Animation.hpp"

using namespace phx;

TEST_CASE("animation/skeleton world matrices") {
    Skeleton skeleton;
    Bone root;
    root.name = "Root";
    root.parent = -1;
    root.local.position = {1, 0, 0};
    skeleton.bones.push_back(root);

    Bone child;
    child.name = "Child";
    child.parent = 0;
    child.local.position = {0, 2, 0};
    skeleton.bones.push_back(child);

    const auto world = skeleton.boneMatrices();
    CHECK_EQ(world.size(), usize{2});
    const Vec3 rootPos = world[0].translation();
    const Vec3 childPos = world[1].translation();
    CHECK_NEAR(rootPos.x, 1.0f, 1e-5f);
    CHECK_NEAR(childPos.x, 1.0f, 1e-5f);
    CHECK_NEAR(childPos.y, 2.0f, 1e-5f);
}

TEST_CASE("animation/clip samples interpolated rotation") {
    AnimationClip clip;
    clip.name = "Turn";
    clip.duration = 1.0f;
    AnimationChannel channel;
    channel.target = AnimationChannel::Target::Rotation;
    channel.boneIndex = 0;
    channel.quaternionKeys = {{0.0f, Quat::fromAxisAngle(kAxisY, 0.0f)},
                              {1.0f, Quat::fromAxisAngle(kAxisY, radians(90.0f))}};
    clip.channels.push_back(channel);

    std::vector<Bone> bones(1);
    clip.sample(0.5f, bones);
    const Vec3 euler = bones[0].local.rotation.toEuler();
    CHECK_NEAR(euler.y, radians(45.0f), 1e-2f);

    // Looping wraps time.
    clip.sample(1.5f, bones);
    CHECK_NEAR(bones[0].local.rotation.toEuler().y, radians(45.0f), 1e-2f);
}

TEST_CASE("animation/clip samples translation") {
    AnimationClip clip;
    clip.duration = 2.0f;
    AnimationChannel channel;
    channel.target = AnimationChannel::Target::Translation;
    channel.boneIndex = 0;
    channel.vectorKeys = {{0.0f, {0, 0, 0}}, {2.0f, {10, 0, 0}}};
    clip.channels.push_back(channel);

    std::vector<Bone> bones(1);
    clip.sample(1.0f, bones);
    CHECK_NEAR(bones[0].local.position.x, 5.0f, 1e-4f);
}

TEST_CASE("animation/state machine transitions on parameter") {
    const AnimationClip idleClip;
    const AnimationClip walkClip;
    AnimationStateMachine machine;
    machine.addState({"Idle", &idleClip, true, 1.0f});
    machine.addState({"Walk", &walkClip, true, 1.0f});

    AnimationTransition transition;
    transition.from = 0;
    transition.to = 1;
    transition.parameter = "moving";
    transition.compare = AnimationTransition::Compare::True;
    machine.addTransition(transition);

    std::vector<Bone> bones(1);
    machine.play("Idle");
    CHECK_EQ(machine.currentStateName(), std::string("Idle"));

    machine.setBool("moving", true);
    machine.update(1.0f / 60.0f, bones);
    CHECK_EQ(machine.currentStateName(), std::string("Walk"));
}

TEST_CASE("animation/trigger transitions are consumed") {
    const AnimationClip clip;
    AnimationStateMachine machine;
    machine.addState({"Idle", &clip, true, 1.0f});
    machine.addState({"Attack", &clip, false, 1.0f});

    AnimationTransition transition;
    transition.from = 0;
    transition.to = 1;
    transition.parameter = "attack";
    transition.compare = AnimationTransition::Compare::Trigger;
    machine.addTransition(transition);

    std::vector<Bone> bones(1);
    machine.play("Idle");
    machine.setTrigger("attack");
    machine.update(1.0f / 60.0f, bones);
    CHECK_EQ(machine.currentStateName(), std::string("Attack"));
}
