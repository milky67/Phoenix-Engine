#include "phoenix/cinematic/Timeline.hpp"

#include <algorithm>

namespace phx {

Transform TransformTrack::sample(f32 time) const {
    if (keys.empty()) return Transform{};
    if (time <= keys.front().time) return keys.front().value;
    if (time >= keys.back().time) return keys.back().value;

    // Binary search for the segment.
    usize low = 0;
    usize high = keys.size() - 1;
    while (low + 1 < high) {
        const usize mid = (low + high) / 2;
        if (keys[mid].time <= time)
            low = mid;
        else
            high = mid;
    }
    const TransformKeyframe& a = keys[low];
    const TransformKeyframe& b = keys[low + 1];
    const f32 span = b.time - a.time;
    const f32 t = span > 1e-6f ? (time - a.time) / span : 0.0f;

    Transform result;
    result.position = mix(a.value.position, b.value.position, t);
    result.rotation = slerp(a.value.rotation, b.value.rotation, t);
    result.scale = mix(a.value.scale, b.value.scale, t);
    return result;
}

void TransformTrack::addKey(f32 time, const Transform& value) {
    keys.push_back({time, value});
    std::stable_sort(keys.begin(), keys.end(),
                     [](const TransformKeyframe& a, const TransformKeyframe& b) {
                         return a.time < b.time;
                     });
}

std::vector<std::string> EventTrack::eventsIn(f32 from, f32 to) const {
    std::vector<std::string> events;
    if (to < from) std::swap(from, to);
    for (const EventKeyframe& key : keys) {
        if (key.time > from && key.time <= to) events.push_back(key.event);
    }
    return events;
}

void Timeline::seek(f32 newTime) {
    if (duration <= 0.0f) {
        time = 0.0f;
        return;
    }
    if (loop) {
        time = std::fmod(newTime, duration);
        if (time < 0.0f) time += duration;
    } else {
        time = clamp(newTime, 0.0f, duration);
    }
}

std::vector<std::string> Timeline::update(f32 deltaSeconds) {
    std::vector<std::string> events;
    if (!playing || duration <= 0.0f) return events;

    const f32 from = time;
    f32 to = time + deltaSeconds * playbackSpeed;
    if (loop) {
        to = std::fmod(to, duration);
        if (to < 0.0f) to += duration;
        // Wrap: collect events in two ranges.
        for (const EventTrack& track : eventTracks) {
            const auto first = track.eventsIn(from, duration);
            const auto second = track.eventsIn(0.0f, to);
            events.insert(events.end(), first.begin(), first.end());
            events.insert(events.end(), second.begin(), second.end());
        }
    } else {
        to = clamp(to, 0.0f, duration);
        for (const EventTrack& track : eventTracks) {
            const auto fired = track.eventsIn(from, to);
            events.insert(events.end(), fired.begin(), fired.end());
        }
        if (to >= duration) playing = false;
    }
    time = to;
    return events;
}

void Timeline::apply(Scene& scene) const {
    for (const TransformTrack& track : transformTracks) {
        if (!scene.world().alive(track.target)) continue;
        auto* transform = scene.world().get<TransformComponent>(track.target);
        if (!transform) continue;
        transform->local = track.sample(time);
    }
    scene.updateTransforms();
}

u32 Timeline::activeCamera() const {
    u32 camera = 0;
    for (const CameraCut& cut : cameraCuts) {
        if (cut.time <= time) camera = cut.cameraIndex;
    }
    return camera;
}

} // namespace phx
