// SPDX-License-Identifier: MIT
// `unit.play_audio` — a played game's output device: held until the host's first frame, the
// null backend standing in when there is none or it is lost, the retries and the recovery, and the
// buses a player's volumes scale. See play_audio.h.
//
// The device here is a fake one a case unplugs and plugs back in, and whose "thread" is the case
// itself calling `pull`; test_play_audio_device.cpp is the real device's own thread.

#include <cy/core/memory/system_allocator.h>
#include <cy/servers/audio/server.h>
#include <cy/test/test.h>

#include <memory>
#include <vector>

#include "play_audio.h"

using namespace cy::audio;
using cy::f32;
using cy::u32;
using cy::play::PlayAudio;

namespace {

constexpr u32 kRate = 48000;
constexpr u32 kBlock = 480;

/// The socket the fake device sits in: what a case controls and what it reads back.
struct Socket {
    bool plugged = true;
    /// The rate a device opens at; another than the first is a device the server cannot mix for.
    u32 rate = kRate;
    u32 opens = 0;
    u32 attempts = 0;
};

class FakeDevice final : public AudioBackend {
public:
    explicit FakeDevice(Socket& socket) noexcept : socket_(&socket) {}

    [[nodiscard]] const char* name() const noexcept override { return "fake"; }
    [[nodiscard]] cy::Status initialize(const AudioBackendConfig& config) noexcept override {
        ++socket_->attempts;
        if (!socket_->plugged) {
            return cy::fail(cy::ErrorCode::Unavailable, "unplugged");
        }
        ++socket_->opens;
        format_ = config.requested;
        format_.sample_rate = socket_->rate;
        return cy::ok();
    }
    void shutdown() noexcept override { started_ = false; }
    [[nodiscard]] AudioFormat format() const noexcept override { return format_; }
    [[nodiscard]] cy::Status enumerate_outputs(cy::Array<AudioDeviceInfo>&) noexcept override {
        return cy::ok();
    }
    [[nodiscard]] cy::Status select_output(cy::Name) noexcept override { return cy::ok(); }
    [[nodiscard]] cy::Status start(AudioRenderFn render, void* user) noexcept override {
        render_ = render;
        user_ = user;
        started_ = true;
        return cy::ok();
    }
    void stop() noexcept override { started_ = false; }
    [[nodiscard]] bool running() const noexcept override { return started_ && socket_->plugged; }
    [[nodiscard]] cy::u64 frames_played() const noexcept override { return played_; }
    [[nodiscard]] u32 output_latency_frames() const noexcept override { return 0; }

    /// The device's thread asking for a block.
    void pull(std::vector<f32>& out) noexcept {
        out.assign(static_cast<cy::usize>(kBlock) * 2U, 0.0F);
        render_(out.data(), kBlock, 2, user_);
        played_ += kBlock;
    }

private:
    Socket* socket_;
    AudioFormat format_;
    AudioRenderFn render_ = nullptr;
    void* user_ = nullptr;
    bool started_ = false;
    cy::u64 played_ = 0;
};

/// The server's side: a render that writes a constant and counts the blocks.
struct Mixer {
    u32 blocks = 0;
    static void render(f32* frames, u32 frame_count, u32 channels, void* user) noexcept {
        auto* self = static_cast<Mixer*>(user);
        ++self->blocks;
        for (u32 index = 0; index < frame_count * channels; ++index) {
            frames[index] = 0.5F;
        }
    }
};

/// A `PlayAudio` over the fake device, keeping hold of the last one it made.
struct Rig {
    Socket socket;
    FakeDevice* device = nullptr;
    Mixer mixer;
    std::vector<f32> block;
    PlayAudio audio{[this]() -> std::unique_ptr<AudioBackend> {
        auto made = std::make_unique<FakeDevice>(socket);
        device = made.get();
        return made;
    }};

    [[nodiscard]] bool open() noexcept {
        AudioBackendConfig config;
        config.requested.sample_rate = kRate;
        config.requested.layout = ChannelLayout::Stereo;
        config.requested.buffer_frames = kBlock;
        return audio.initialize(config) && audio.start(&Mixer::render, &mixer);
    }
};

}  // namespace

CY_TEST_CASE("play audio: the device sounds the mix, and not before the host's first frame") {
    Rig rig;
    CY_REQUIRE(rig.open());
    CY_CHECK_EQ(rig.socket.opens, 1U);
    CY_CHECK_FALSE(rig.audio.is_null_backend());
    // Held: the server asked to start, and nothing has.
    CY_CHECK_FALSE(rig.audio.running());
    CY_CHECK_FALSE(rig.device->running());
    rig.audio.release();
    CY_CHECK(rig.audio.running());
    CY_CHECK(rig.audio.on_device());
    rig.device->pull(rig.block);
    rig.device->pull(rig.block);
    CY_CHECK_EQ(rig.mixer.blocks, 2U);
    const cy::play::PlayAudioReport report = rig.audio.report();
    CY_CHECK_EQ(report.device_frames, static_cast<cy::u64>(kBlock) * 2U);
    CY_CHECK_EQ(report.device_peak, 0.5F);
    CY_CHECK_EQ(report.null_frames, 0U);
    // A device that keeps running: pump leaves it be, and mixes nothing itself.
    rig.audio.pump(1.0);
    CY_CHECK_EQ(rig.mixer.blocks, 2U);
}

CY_TEST_CASE("play audio: a device lost under the game falls back, keeps mixing, and recovers") {
    Rig rig;
    CY_REQUIRE(rig.open());
    rig.audio.release();
    rig.socket.plugged = false;
    rig.audio.pump(0.1);
    CY_CHECK(rig.audio.is_null_backend());
    CY_CHECK(rig.audio.running());
    CY_CHECK_EQ(rig.audio.report().losses, 1U);
    // The null backend mixes by the wall clock meanwhile: one-shots end, streams drain.
    const u32 before = rig.mixer.blocks;
    rig.audio.pump(0.1);
    CY_CHECK_GT(rig.mixer.blocks, before);
    CY_CHECK_GT(rig.audio.report().null_frames, 0U);
    // Still unplugged at the first retry: refused, and the next waits twice as long.
    rig.audio.pump(PlayAudio::kFirstRetrySeconds);
    CY_CHECK_EQ(rig.socket.attempts, 2U);
    CY_CHECK(rig.audio.is_null_backend());
    // Plugged back in: the next retry opens it and it takes over.
    rig.socket.plugged = true;
    rig.audio.pump(PlayAudio::kFirstRetrySeconds);
    CY_CHECK_EQ(rig.socket.attempts, 2U);
    rig.audio.pump(PlayAudio::kFirstRetrySeconds);
    CY_CHECK(rig.audio.on_device());
    CY_CHECK_EQ(rig.audio.report().recoveries, 1U);
    rig.device->pull(rig.block);
    CY_CHECK_EQ(rig.block[0], 0.5F);
}

CY_TEST_CASE("play audio: with no device at start the null backend plays until one appears") {
    Rig rig;
    rig.socket.plugged = false;
    CY_REQUIRE(rig.open());
    CY_CHECK(rig.audio.is_null_backend());
    CY_CHECK_EQ(rig.audio.report().failed_opens, 1U);
    rig.audio.release();
    CY_CHECK(rig.audio.running());
    // The retries back off — two, four, eight, sixteen seconds, then thirty — and do not hammer.
    const double waits[] = {2.0, 4.0, 8.0, 16.0, 30.0, 30.0};
    u32 attempts = rig.socket.attempts;
    for (const double wait : waits) {
        rig.audio.pump(wait - 0.25);
        CY_CHECK_EQ(rig.socket.attempts, attempts);
        rig.audio.pump(0.25);
        CY_CHECK_EQ(rig.socket.attempts, attempts + 1U);
        attempts = rig.socket.attempts;
    }
    rig.socket.plugged = true;
    rig.audio.pump(30.0);
    CY_CHECK(rig.audio.on_device());
    CY_CHECK_EQ(rig.audio.report().recoveries, 1U);
    // Recovered: the next loss starts the backoff from two seconds again.
    rig.socket.plugged = false;
    rig.audio.pump(0.0);
    attempts = rig.socket.attempts;
    rig.audio.pump(PlayAudio::kFirstRetrySeconds);
    CY_CHECK_EQ(rig.socket.attempts, attempts + 1U);
}

CY_TEST_CASE("play audio: a device that comes back at another rate is not taken") {
    Rig rig;
    CY_REQUIRE(rig.open());
    rig.audio.release();
    rig.socket.plugged = false;
    rig.audio.pump(0.0);
    rig.socket.plugged = true;
    rig.socket.rate = 44100;
    rig.audio.pump(PlayAudio::kFirstRetrySeconds);
    // The server mixes at 48 kHz; a 44.1 kHz device would play everything sharp.
    CY_CHECK(rig.audio.is_null_backend());
    CY_CHECK_EQ(rig.audio.report().recoveries, 0U);
    CY_CHECK_EQ(rig.audio.format().sample_rate, kRate);
}

CY_TEST_CASE("play audio: a build without a device backend is the null backend and never retries") {
    Mixer mixer;
    PlayAudio audio{PlayAudio::DeviceFactory{}};
    AudioBackendConfig config;
    config.requested.sample_rate = kRate;
    config.requested.buffer_frames = kBlock;
    CY_REQUIRE(audio.initialize(config));
    CY_REQUIRE(audio.start(&Mixer::render, &mixer));
    audio.release();
    audio.pump(60.0);
    CY_CHECK(audio.is_null_backend());
    CY_CHECK_EQ(audio.report().failed_opens, 0U);
    CY_CHECK_GT(mixer.blocks, 0U);
}

CY_TEST_CASE("play audio: an unknown --audio is refused, the three modes read") {
    cy::play::AudioMode mode = cy::play::AudioMode::Off;
    CY_CHECK(cy::play::parse_audio_mode("simulated", mode));
    CY_CHECK(mode == cy::play::AudioMode::Simulated);
    CY_CHECK(cy::play::parse_audio_mode("device", mode));
    CY_CHECK(mode == cy::play::AudioMode::Device);
    CY_CHECK_FALSE(cy::play::parse_audio_mode("loud", mode));
    CY_CHECK(mode == cy::play::AudioMode::Device);
}

CY_TEST_CASE("play mix: cues and tracks go through the effects and music buses at the volumes") {
    cy::Allocator& allocator = cy::system_allocator(cy::MemoryDomain::Audio);
    NullAudioBackend backend;
    AudioServer server(allocator);
    AudioBackendConfig backend_config;
    backend_config.requested.sample_rate = kRate;
    backend_config.requested.buffer_frames = kBlock;
    CY_REQUIRE(backend.initialize(backend_config));
    AudioServerConfig config;
    config.requested = backend_config.requested;
    config.block_frames = kBlock;
    CY_REQUIRE(server.configure(config));
    CY_REQUIRE(server.initialize_with(backend));

    cy::play::PlayMix mix;
    CY_REQUIRE(mix.attach(server, nullptr));
    CY_CHECK(server.buses().alive(mix.music()));
    CY_CHECK(server.buses().alive(mix.sfx()));
    // Into the master, or they are mixed and heard nowhere.
    CY_CHECK(server.buses().description(mix.music())->output == server.buses().master());
    CY_CHECK(server.buses().description(mix.sfx())->output == server.buses().master());
    // Attached twice — a game that made its own `music` bus — finds the buses, not new ones.
    const cy::usize buses = server.buses().size();
    cy::play::PlayMix again;
    CY_REQUIRE(again.attach(server, nullptr));
    CY_CHECK(again.music() == mix.music());
    CY_CHECK_EQ(server.buses().size(), buses);

    cy::play::PlayerSettings settings;
    settings.master_volume = 0.5F;
    settings.music_volume = 0.25F;
    settings.sfx_volume = 0.75F;
    mix.apply(settings);
    std::vector<f32> out(static_cast<cy::usize>(kBlock) * 2U);
    (void)backend.advance(out.data(), kBlock);
    CY_CHECK_EQ(server.buses().description(server.buses().master())->volume, 0.5F);
    CY_CHECK_EQ(server.buses().description(mix.music())->volume, 0.25F);
    CY_CHECK_EQ(server.buses().description(mix.sfx())->volume, 0.75F);
}

CY_TEST_CASE("play mix: a mixer's own Music and SFX are the player's, at their own levels") {
    NullAudioBackend backend;
    AudioServer server(cy::system_allocator(cy::MemoryDomain::Audio));
    AudioBackendConfig backend_config;
    backend_config.requested.sample_rate = kRate;
    backend_config.requested.buffer_frames = kBlock;
    CY_REQUIRE(backend.initialize(backend_config));
    AudioServerConfig config;
    config.requested = backend_config.requested;
    config.block_frames = kBlock;
    CY_REQUIRE(server.configure(config));
    CY_REQUIRE(server.initialize_with(backend));
    BusDescription authored;
    authored.name = cy::Name::intern("SFX");
    authored.output = server.buses().master();
    authored.volume = 0.8F;
    const auto effects = server.buses().create(authored);
    CY_REQUIRE(effects);
    CY_REQUIRE(server.buses().set_volume(server.buses().master(), 0.5F));

    cy::play::PlayMix mix;
    CY_REQUIRE(mix.attach(server, nullptr));
    CY_CHECK(mix.sfx() == *effects);
    cy::play::PlayerSettings settings;
    settings.master_volume = 1.0F;
    settings.sfx_volume = 0.5F;
    mix.apply(settings);
    std::vector<f32> out(static_cast<cy::usize>(kBlock) * 2U);
    (void)backend.advance(out.data(), kBlock);
    CY_CHECK_EQ(server.buses().description(server.buses().master())->volume, 0.5F);
    CY_CHECK_EQ(server.buses().description(mix.sfx())->volume, 0.4F);
}
