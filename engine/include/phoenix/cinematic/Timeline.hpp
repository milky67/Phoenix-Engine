#pragma once

#include "phoenix/math/Math.hpp"
#include "phoenix/scene/Scene.hpp"

#include <string>
#include <vector>

namespace phx {

// Cinematic sequencer: keyframed transform/camera tracks plus event tracks,
// evaluated at a playback time. The editor timeline panel edits this data.

struct TransformKeyframe {
    f32 time = 0.0f;
    Transform value;
};

struct TransformTrack {
    Entity target{};
    std::vector<TransformKeyframe> keys;

    [[nodiscard]] Transform sample(f32 time) const;
    void addKey(f32 time, const Transform& value); // keeps keys sorted
};

struct EventKeyframe {
    f32 time = 0.0f;
    std::string event;
};

struct EventTrack {
    std::vector<EventKeyframe> keys;
    // Events with from < time <= to (used when advancing playback).
    [[nodiscard]] std::vector<std::string> eventsIn(f32 from, f32 to) const;
};

struct CameraCut {
    f32 time = 0.0f;
    u32 cameraIndex = 0;
};

class Timeline {
public:
    f32 duration = 5.0f;
    bool loop = false;
    f32 time = 0.0f;
    bool playing = false;
    f32 playbackSpeed = 1.0f;

    std::vector<TransformTrack> transformTracks;
    std::vector<EventTrack> eventTracks;
    std::vector<CameraCut> cameraCuts;

    void play() { playing = true; }
    void pause() { playing = false; }
    void stop() {
        playing = false;
        time = 0.0f;
    }
    void seek(f32 newTime);

    // Advances time, collects events, returns them for this frame.
    std::vector<std::string> update(f32 deltaSeconds);

    // Writes sampled transforms into the scene entities.
    void apply(Scene& scene) const;

    [[nodiscard]] u32 activeCamera() const;
};

} // namespace phx
