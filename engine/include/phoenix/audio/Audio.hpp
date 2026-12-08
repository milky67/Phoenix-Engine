#pragma once

#include "phoenix/math/Math.hpp"

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace phx {

// Decoded audio in 32-bit float, interleaved. Written by the WAV loader and
// consumed by the AudioEngine backend.
struct AudioClip {
    std::string name;
    std::vector<f32> samples; // interleaved
    u32 sampleRate = 44100;
    u32 channels = 1;

    [[nodiscard]] f32 duration() const {
        const u32 frames = channels > 0 ? static_cast<u32>(samples.size()) / channels : 0;
        return sampleRate > 0 ? static_cast<f32>(frames) / static_cast<f32>(sampleRate) : 0.0f;
    }
    [[nodiscard]] bool valid() const {
        return !samples.empty() && sampleRate > 0 && channels > 0;
    }

    // Parses RIFF/WAVE PCM (8/16-bit) and IEEE float (32-bit) files.
    static std::shared_ptr<AudioClip> loadWav(const std::string& path, std::string* error = nullptr);
    static std::shared_ptr<AudioClip> loadWavFromMemory(const void* data, usize size,
                                                       std::string* error = nullptr);
};

// Audio engine: thin abstraction over a backend. The OpenAL backend is used
// when available; otherwise all calls succeed as no-ops so gameplay code does
// not need to branch.
class AudioEngine {
public:
    using SoundId = u64;

    AudioEngine() = default;
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool init();
    void shutdown();
    [[nodiscard]] bool available() const { return m_available; }
    [[nodiscard]] const char* backendName() const;

    SoundId play(const std::shared_ptr<AudioClip>& clip, f32 volume = 1.0f, bool loop = false);
    void stop(SoundId id);
    void stopAll();
    void setMasterVolume(f32 volume);
    void setListener(const Vec3& position, const Vec3& forward, const Vec3& up);

private:
    struct Impl;
    Impl* m_impl = nullptr;
    bool m_available = false;
    f32 m_masterVolume = 1.0f;
};

} // namespace phx
