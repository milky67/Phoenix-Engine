#include "TestHarness.hpp"

#include "phoenix/audio/Audio.hpp"

#include <cstring>
#include <vector>

using namespace phx;

namespace {

std::vector<u8> makeWav(u32 sampleRate, u16 channels, u16 bitsPerSample, u32 frames) {
    const u32 bytesPerSample = bitsPerSample / 8;
    const u32 dataSize = frames * channels * bytesPerSample;
    std::vector<u8> wav;
    const auto append32 = [&](u32 v) {
        wav.push_back(static_cast<u8>(v & 0xFF));
        wav.push_back(static_cast<u8>((v >> 8) & 0xFF));
        wav.push_back(static_cast<u8>((v >> 16) & 0xFF));
        wav.push_back(static_cast<u8>((v >> 24) & 0xFF));
    };
    const auto append16 = [&](u16 v) {
        wav.push_back(static_cast<u8>(v & 0xFF));
        wav.push_back(static_cast<u8>((v >> 8) & 0xFF));
    };
    const auto appendTag = [&](const char* tag) {
        for (int i = 0; i < 4; ++i) wav.push_back(static_cast<u8>(tag[i]));
    };

    appendTag("RIFF");
    append32(36 + dataSize);
    appendTag("WAVE");
    appendTag("fmt ");
    append32(16);
    append16(1); // PCM
    append16(channels);
    append32(sampleRate);
    append32(sampleRate * channels * bytesPerSample);
    append16(static_cast<u16>(channels * bytesPerSample));
    append16(bitsPerSample);
    appendTag("data");
    append32(dataSize);
    for (u32 i = 0; i < frames; ++i) {
        const i16 value = static_cast<i16>(10000 * (i % 2 == 0 ? 1 : -1));
        for (u16 c = 0; c < channels; ++c) append16(static_cast<u16>(value));
    }
    return wav;
}

} // namespace

TEST_CASE("audio/wav parsing") {
    const auto wav = makeWav(44100, 1, 16, 4410); // 0.1 s mono
    std::string error;
    auto clip = AudioClip::loadWavFromMemory(wav.data(), wav.size(), &error);
    CHECK_MSG(clip != nullptr, error);
    if (!clip) return;
    CHECK_EQ(clip->sampleRate, u32{44100});
    CHECK_EQ(clip->channels, u32{1});
    CHECK_EQ(clip->samples.size(), usize{4410});
    CHECK_NEAR(clip->duration(), 0.1f, 1e-3f);
    CHECK(clip->valid());
    CHECK_NEAR(clip->samples[0], 10000.0f / 32768.0f, 1e-4f);
}

TEST_CASE("audio/stereo wav") {
    const auto wav = makeWav(22050, 2, 16, 100);
    auto clip = AudioClip::loadWavFromMemory(wav.data(), wav.size());
    CHECK(clip != nullptr);
    if (!clip) return;
    CHECK_EQ(clip->channels, u32{2});
    CHECK_EQ(clip->samples.size(), usize{200});
    CHECK_NEAR(clip->duration(), 100.0f / 22050.0f, 1e-5f);
}

TEST_CASE("audio/rejects malformed wav") {
    std::string error;
    const char garbage[] = "this is definitely not a wav file";
    auto clip = AudioClip::loadWavFromMemory(garbage, sizeof(garbage), &error);
    CHECK(clip == nullptr);
    CHECK(!error.empty());

    // Truncated RIFF header.
    const u8 truncated[] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E'};
    CHECK(AudioClip::loadWavFromMemory(truncated, sizeof(truncated)) == nullptr);
}

TEST_CASE("audio/engine degrades gracefully without a device") {
    AudioEngine audio;
    const bool ok = audio.init();
    // Either a real backend or a silent one: the API must stay usable.
    CHECK_EQ(audio.available(), ok);
    CHECK(audio.play(nullptr) == 0);
    audio.setMasterVolume(0.5f);
    audio.stop(1234);
    audio.stopAll();
    audio.shutdown();
    CHECK(!audio.available());
}
