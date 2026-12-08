#include "phoenix/animation/Animation.hpp"

#include "phoenix/core/Log.hpp"

#include <algorithm>
#include <cmath>

namespace phx {
namespace {

template <class Key>
const Key* findKeyPair(const std::vector<Key>& keys, f32 time, usize& outNext) {
    if (keys.empty()) return nullptr;
    if (keys.size() == 1) return &keys[0];
    usize low = 0;
    usize high = keys.size() - 1;
    while (low + 1 < high) {
        const usize mid = (low + high) / 2;
        if (keys[mid].time <= time)
            low = mid;
        else
            high = mid;
    }
    outNext = low + 1;
    return &keys[low];
}

} // namespace

i32 Skeleton::findBone(std::string_view name) const {
    for (usize i = 0; i < bones.size(); ++i) {
        if (bones[i].name == name) return static_cast<i32>(i);
    }
    return -1;
}

std::vector<Mat4> Skeleton::boneMatrices() const {
    std::vector<Mat4> world(bones.size(), Mat4::identity());
    // Bones are assumed to be stored parents-first (asset import guarantees it);
    // fall back to fixed-point iteration otherwise.
    std::vector<Mat4> local(bones.size());
    for (usize i = 0; i < bones.size(); ++i) local[i] = bones[i].local.matrix();

    std::vector<bool> resolved(bones.size(), false);
    for (usize iteration = 0; iteration < bones.size(); ++iteration) {
        bool progress = false;
        for (usize i = 0; i < bones.size(); ++i) {
            if (resolved[i]) continue;
            const i32 parent = bones[i].parent;
            if (parent < 0) {
                world[i] = local[i];
                resolved[i] = true;
                progress = true;
            } else if (resolved[static_cast<usize>(parent)]) {
                world[i] = world[static_cast<usize>(parent)] * local[i];
                resolved[i] = true;
                progress = true;
            }
        }
        if (!progress) break;
    }
    return world;
}

std::vector<Mat4> Skeleton::skinMatrices() const {
    const std::vector<Mat4> world = boneMatrices();
    std::vector<Mat4> skins(world.size());
    for (usize i = 0; i < world.size(); ++i) skins[i] = world[i] * bones[i].inverseBindPose;
    return skins;
}

void Skeleton::resetPose() {
    for (auto& bone : bones) bone.local = Transform{};
}

// ---------------------------------------------------------------------------
// Clip sampling
// ---------------------------------------------------------------------------
void AnimationClip::sample(f32 time, std::vector<Bone>& bones, bool loop) const {
    if (duration <= 0.0f) return;
    f32 t = time;
    if (loop) {
        t = std::fmod(t, duration);
        if (t < 0.0f) t += duration;
    } else {
        t = clamp(t, 0.0f, duration);
    }

    for (const AnimationChannel& channel : channels) {
        if (channel.boneIndex < 0 ||
            static_cast<usize>(channel.boneIndex) >= bones.size())
            continue;
        Bone& bone = bones[static_cast<usize>(channel.boneIndex)];

        if (channel.target == AnimationChannel::Target::Rotation) {
            const auto& keys = channel.quaternionKeys;
            usize next = 0;
            const QuaternionKey* key = findKeyPair(keys, t, next);
            if (!key) continue;
            if (next >= keys.size() || keys[next].time <= key->time) {
                bone.local.rotation = key->value;
            } else {
                const f32 span = keys[next].time - key->time;
                const f32 factor = span > 1e-6f ? (t - key->time) / span : 0.0f;
                bone.local.rotation = slerp(key->value, keys[next].value, factor);
            }
        } else {
            const auto& keys = channel.vectorKeys;
            usize next = 0;
            const VectorKey* key = findKeyPair(keys, t, next);
            if (!key) continue;
            Vec3 value = key->value;
            if (next < keys.size() && keys[next].time > key->time) {
                const f32 span = keys[next].time - key->time;
                const f32 factor = span > 1e-6f ? (t - key->time) / span : 0.0f;
                value = mix(key->value, keys[next].value, factor);
            }
            if (channel.target == AnimationChannel::Target::Translation)
                bone.local.position = value;
            else
                bone.local.scale = value;
        }
    }
}

// ---------------------------------------------------------------------------
// State machine
// ---------------------------------------------------------------------------
bool AnimationTransition::evaluate(const AnimationStateMachine& machine) const {
    switch (compare) {
        case Compare::True: {
            const auto it = machine.m_bools.find(parameter);
            return it != machine.m_bools.end() && it->second;
        }
        case Compare::False: {
            const auto it = machine.m_bools.find(parameter);
            return it != machine.m_bools.end() && !it->second;
        }
        case Compare::Greater: return machine.getFloat(parameter) > threshold;
        case Compare::Less: return machine.getFloat(parameter) < threshold;
        case Compare::Trigger:
            return machine.m_triggers.find(parameter) != machine.m_triggers.end();
    }
    return false;
}

void AnimationStateMachine::addState(AnimationState state) {
    m_states.push_back(std::move(state));
    if (!m_hasState) {
        m_hasState = true;
        m_current = 0;
    }
}

void AnimationStateMachine::addTransition(AnimationTransition transition) {
    m_transitions.push_back(std::move(transition));
}

void AnimationStateMachine::setFloat(const std::string& name, f32 value) {
    m_floats[name] = value;
}
void AnimationStateMachine::setBool(const std::string& name, bool value) {
    m_bools[name] = value;
}
void AnimationStateMachine::setTrigger(const std::string& name) {
    m_triggers.insert(name);
}
f32 AnimationStateMachine::getFloat(const std::string& name) const {
    const auto it = m_floats.find(name);
    return it == m_floats.end() ? 0.0f : it->second;
}
bool AnimationStateMachine::getBool(const std::string& name) const {
    const auto it = m_bools.find(name);
    return it != m_bools.end() && it->second;
}

void AnimationStateMachine::play(usize stateIndex, bool restart) {
    if (stateIndex >= m_states.size()) return;
    if (m_current == stateIndex && !restart) return;
    m_current = stateIndex;
    m_time = 0.0f;
    m_hasState = true;
}

void AnimationStateMachine::play(const std::string& name, bool restart) {
    for (usize i = 0; i < m_states.size(); ++i) {
        if (m_states[i].name == name) {
            play(i, restart);
            return;
        }
    }
    PHX_WARN("Animation", "unknown state '" << name << "'");
}

bool AnimationStateMachine::hasState(const std::string& name) const {
    return std::any_of(m_states.begin(), m_states.end(),
                       [&](const AnimationState& state) { return state.name == name; });
}

void AnimationStateMachine::update(f32 deltaSeconds, std::vector<Bone>& bones) {
    if (!m_hasState || m_states.empty()) return;

    // Evaluate transitions from the current state (any-state transitions
    // first, then state-specific ones).
    for (const AnimationTransition& transition : m_transitions) {
        if (transition.from != AnimationTransition::kAnyState &&
            transition.from != m_current)
            continue;
        if (transition.to >= m_states.size() || transition.to == m_current) continue;
        if (!transition.evaluate(*this)) continue;

        if (transition.compare == AnimationTransition::Compare::Trigger)
            m_triggers.erase(transition.parameter);
        m_current = transition.to;
        m_time = 0.0f;
        break;
    }

    AnimationState& state = m_states[m_current];
    m_time += deltaSeconds * state.speed;
    if (state.clip) state.clip->sample(m_time, bones, state.loop);
    if (state.clip && !state.loop && m_time > state.clip->duration)
        m_time = state.clip->duration;
}

const std::string& AnimationStateMachine::currentStateName() const {
    static const std::string empty;
    return m_states.empty() ? empty : m_states[m_current].name;
}

} // namespace phx
