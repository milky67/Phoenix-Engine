#pragma once

#include "phoenix/math/Math.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace phx {

// ---------------------------------------------------------------------------
// Skeleton
// ---------------------------------------------------------------------------
struct Bone {
    std::string name;
    i32 parent = -1;
    Mat4 inverseBindPose = Mat4::identity();
    Transform local; // animated local pose
};

struct Skeleton {
    std::vector<Bone> bones;

    [[nodiscard]] i32 findBone(std::string_view name) const;
    // Concatenates local poses through the hierarchy.
    [[nodiscard]] std::vector<Mat4> boneMatrices() const;
    // boneMatrices() * inverseBindPose - ready for skinning.
    [[nodiscard]] std::vector<Mat4> skinMatrices() const;
    void resetPose();
};

// ---------------------------------------------------------------------------
// Keyframes and clips
// ---------------------------------------------------------------------------
struct VectorKey {
    f32 time = 0.0f;
    Vec3 value{};
};

struct QuaternionKey {
    f32 time = 0.0f;
    Quat value{};
};

struct AnimationChannel {
    enum class Target { Translation, Rotation, Scale };
    Target target = Target::Translation;
    i32 boneIndex = -1;
    std::vector<VectorKey> vectorKeys;
    std::vector<QuaternionKey> quaternionKeys;
};

struct AnimationClip {
    std::string name;
    f32 duration = 0.0f;
    std::vector<AnimationChannel> channels;

    // Applies the clip at `time` (seconds, wrapped if `loop`) to the bones.
    void sample(f32 time, std::vector<Bone>& bones, bool loop = true) const;
};

// ---------------------------------------------------------------------------
// State machine
// ---------------------------------------------------------------------------
struct AnimationState {
    std::string name;
    const AnimationClip* clip = nullptr;
    bool loop = true;
    f32 speed = 1.0f;
};

struct AnimationTransition {
    static constexpr usize kAnyState = ~usize{0};
    usize from = kAnyState;
    usize to = 0;
    std::string parameter;
    enum class Compare { True, False, Greater, Less, Trigger } compare = Compare::True;
    f32 threshold = 0.0f;

    [[nodiscard]] bool evaluate(const class AnimationStateMachine& machine) const;
};

class AnimationStateMachine {
public:
    void addState(AnimationState state);
    void addTransition(AnimationTransition transition);

    void setFloat(const std::string& name, f32 value);
    void setBool(const std::string& name, bool value);
    void setTrigger(const std::string& name);
    [[nodiscard]] f32 getFloat(const std::string& name) const;
    [[nodiscard]] bool getBool(const std::string& name) const;

    void play(usize stateIndex, bool restart = true);
    void play(const std::string& name, bool restart = true);
    void update(f32 deltaSeconds, std::vector<Bone>& bones);

    [[nodiscard]] const std::string& currentStateName() const;
    [[nodiscard]] usize currentState() const { return m_current; }
    [[nodiscard]] f32 currentTime() const { return m_time; }
    [[nodiscard]] bool hasState(const std::string& name) const;

private:
    friend struct AnimationTransition;
    std::vector<AnimationState> m_states;
    std::vector<AnimationTransition> m_transitions;
    std::unordered_map<std::string, f32> m_floats;
    std::unordered_map<std::string, bool> m_bools;
    std::unordered_set<std::string> m_triggers;
    usize m_current = 0;
    f32 m_time = 0.0f;
    bool m_hasState = false;
};

} // namespace phx
