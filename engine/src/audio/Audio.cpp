#include "phoenix/audio/Audio.hpp"

#include "phoenix/core/FileSystem.hpp"
#include "phoenix/core/Log.hpp"

#ifdef PHX_HAS_OPENAL
#include <AL/al.h>
#include <AL/alc.h>
#endif

#include <cstring>

namespace phx {
namespace {

void setError(std::string* error, const char* message) {
    if (error) *error = message;
}

// Little-endian readers for the RIFF parser.
u16 readU16(const u8* data) { return static_cast<u16>(data[0] | (data[1] << 8)); }
u32 readU32(const u8* data) {
    return static_cast<u32>(data[0]) | (static_cast<u32>(data[1]) << 8) |
           (static_cast<u32>(data[2]) << 16) | (static_cast<u32>(data[3]) << 24);
}

} // namespace

std::shared_ptr<AudioClip> AudioClip::loadWav(const std::string& path, std::string* error) {
    const auto data = fs::readBinary(path);
    if (!data) {
        setError(error, "could not read file");
        return nullptr;
    }
    auto clip = loadWavFromMemory(data->data(), data->size(), error);
    if (clip) {
        clip->name = fs::stem(path);
    }
    return clip;
}

std::shared_ptr<AudioClip> AudioClip::loadWavFromMemory(const void* data, usize size,
                                                        std::string* error) {
    const auto* bytes = static_cast<const u8*>(data);
    if (size < 12 || std::memcmp(bytes, "RIFF", 4) != 0 || std::memcmp(bytes + 8, "WAVE", 4) != 0) {
        setError(error, "not a RIFF/WAVE file");
        return nullptr;
    }

    u16 audioFormat = 0;
    u16 channels = 0;
    u32 sampleRate = 0;
    u16 bitsPerSample = 0;
    const u8* sampleData = nullptr;
    u32 sampleBytes = 0;

    usize offset = 12;
    while (offset + 8 <= size) {
        const u8* chunk = bytes + offset;
        const u32 chunkSize = readU32(chunk + 4);
        const u8* payload = chunk + 8;
        if (offset + 8 + chunkSize > size) break;

        if (std::memcmp(chunk, "fmt ", 4) == 0 && chunkSize >= 16) {
            audioFormat = readU16(payload + 0);
            channels = readU16(payload + 2);
            sampleRate = readU32(payload + 4);
            bitsPerSample = readU16(payload + 14);
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            sampleData = payload;
            sampleBytes = chunkSize;
        }
        offset += 8 + chunkSize + (chunkSize & 1); // chunks are word aligned
    }

    if (!sampleData || channels == 0 || sampleRate == 0 || bitsPerSample == 0) {
        setError(error, "missing fmt/data chunks");
        return nullptr;
    }
    // Format 1 = PCM, format 3 = IEEE float.
    const bool isFloat = audioFormat == 3;
    const bool isPcm = audioFormat == 1;
    if ((!isFloat && !isPcm) || (isFloat && bitsPerSample != 32) ||
        (isPcm && bitsPerSample != 8 && bitsPerSample != 16)) {
        setError(error, "unsupported WAV encoding (only PCM 8/16 and float32)");
        return nullptr;
    }

    auto clip = std::make_shared<AudioClip>();
    clip->channels = channels;
    clip->sampleRate = sampleRate;

    const usize bytesPerSample = bitsPerSample / 8;
    const usize sampleCount = sampleBytes / bytesPerSample;
    clip->samples.reserve(sampleCount);
    for (usize i = 0; i < sampleCount; ++i) {
        const u8* sample = sampleData + i * bytesPerSample;
        f32 value = 0.0f;
        if (isFloat) {
            std::memcpy(&value, sample, 4);
        } else if (bitsPerSample == 16) {
            const auto raw = static_cast<i16>(readU16(sample));
            value = static_cast<f32>(raw) / 32768.0f;
        } else {
            value = (static_cast<f32>(sample[0]) - 128.0f) / 128.0f;
        }
        clip->samples.push_back(value);
    }
    return clip;
}

// ---------------------------------------------------------------------------
// AudioEngine
// ---------------------------------------------------------------------------
struct AudioEngine::Impl {
#ifdef PHX_HAS_OPENAL
    ALCdevice* device = nullptr;
    ALCcontext* context = nullptr;
    struct Voice {
        ALuint source = 0;
        ALuint buffer = 0;
        std::shared_ptr<AudioClip> clip;
    };
    std::unordered_map<SoundId, Voice> voices;
    SoundId nextId = 1;
#endif
};

AudioEngine::~AudioEngine() { shutdown(); }

bool AudioEngine::init() {
    if (m_impl) return m_available;
    m_impl = new Impl();
#ifdef PHX_HAS_OPENAL
    m_impl->device = alcOpenDevice(nullptr);
    if (!m_impl->device) {
        PHX_WARN("Audio", "no OpenAL device - audio disabled");
        return false;
    }
    m_impl->context = alcCreateContext(m_impl->device, nullptr);
    if (!m_impl->context || alcMakeContextCurrent(m_impl->context) == ALC_FALSE) {
        PHX_WARN("Audio", "could not create an OpenAL context - audio disabled");
        alcCloseDevice(m_impl->device);
        m_impl->device = nullptr;
        return false;
    }
    m_available = true;
    PHX_INFO("Audio", "OpenAL backend: " << alcGetString(m_impl->device, ALC_DEVICE_SPECIFIER));
#else
    m_available = false;
    PHX_INFO("Audio", "no audio backend compiled in - using silent backend");
#endif
    return m_available;
}

void AudioEngine::shutdown() {
    if (!m_impl) return;
#ifdef PHX_HAS_OPENAL
    for (auto& [id, voice] : m_impl->voices) {
        if (voice.source) {
            alSourceStop(voice.source);
            alDeleteSources(1, &voice.source);
        }
        if (voice.buffer) alDeleteBuffers(1, &voice.buffer);
    }
    m_impl->voices.clear();
    if (m_impl->context) {
        alcMakeContextCurrent(nullptr);
        alcDestroyContext(m_impl->context);
    }
    if (m_impl->device) alcCloseDevice(m_impl->device);
#endif
    delete m_impl;
    m_impl = nullptr;
    m_available = false;
}

const char* AudioEngine::backendName() const {
    return m_available ? "OpenAL" : "none";
}

AudioEngine::SoundId AudioEngine::play(const std::shared_ptr<AudioClip>& clip, f32 volume,
                                       bool loop) {
    if (!m_available || !clip || !clip->valid()) return 0;
#ifdef PHX_HAS_OPENAL
    Impl::Voice voice;
    voice.clip = clip;

    // Convert float samples to 16-bit PCM for OpenAL.
    std::vector<i16> pcm;
    pcm.reserve(clip->samples.size());
    for (const f32 sample : clip->samples) {
        pcm.push_back(static_cast<i16>(clamp(sample, -1.0f, 1.0f) * 32767.0f));
    }
    alGenBuffers(1, &voice.buffer);
    const ALenum format =
        clip->channels == 1 ? AL_FORMAT_MONO16
                           : (clip->channels == 2 ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16);
    alBufferData(voice.buffer, format, pcm.data(),
                 static_cast<ALsizei>(pcm.size() * sizeof(i16)),
                 static_cast<ALsizei>(clip->sampleRate));

    alGenSources(1, &voice.source);
    alSourcei(voice.source, AL_BUFFER, static_cast<ALint>(voice.buffer));
    alSourcef(voice.source, AL_GAIN, volume * m_masterVolume);
    alSourcei(voice.source, AL_LOOPING, loop ? AL_TRUE : AL_FALSE);
    alSourcePlay(voice.source);

    const SoundId id = m_impl->nextId++;
    m_impl->voices[id] = voice;
    return id;
#else
    (void)volume;
    (void)loop;
    return 0;
#endif
}

void AudioEngine::stop(SoundId id) {
#ifdef PHX_HAS_OPENAL
    if (!m_impl) return;
    const auto it = m_impl->voices.find(id);
    if (it == m_impl->voices.end()) return;
    alSourceStop(it->second.source);
    alDeleteSources(1, &it->second.source);
    alDeleteBuffers(1, &it->second.buffer);
    m_impl->voices.erase(it);
#else
    (void)id;
#endif
}

void AudioEngine::stopAll() {
#ifdef PHX_HAS_OPENAL
    if (!m_impl) return;
    for (auto& [id, voice] : m_impl->voices) {
        alSourceStop(voice.source);
        alDeleteSources(1, &voice.source);
        alDeleteBuffers(1, &voice.buffer);
    }
    m_impl->voices.clear();
#endif
}

void AudioEngine::setMasterVolume(f32 volume) {
    m_masterVolume = clamp(volume, 0.0f, 1.0f);
#ifdef PHX_HAS_OPENAL
    if (m_impl) {
        for (auto& [id, voice] : m_impl->voices)
            alSourcef(voice.source, AL_GAIN, m_masterVolume);
    }
#endif
}

void AudioEngine::setListener(const Vec3& position, const Vec3& forward, const Vec3& up) {
#ifdef PHX_HAS_OPENAL
    if (!m_available) return;
    alListener3f(AL_POSITION, position.x, position.y, position.z);
    const ALfloat orientation[6] = {forward.x, forward.y, forward.z, up.x, up.y, up.z};
    alListenerfv(AL_ORIENTATION, orientation);
#else
    (void)position;
    (void)forward;
    (void)up;
#endif
}

} // namespace phx
