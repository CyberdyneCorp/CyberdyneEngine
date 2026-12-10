// SPDX-License-Identifier: MIT
// `integration.play_audio_device` — a played game's sound on a device's own thread: miniaudio's
// null device (`--audio simulated`), which every CI host has, standing in for PipeWire, CoreAudio
// or WASAPI. A tone played on the server reaches the device through the effects bus at the
// player's volume. See play_audio.h.

#include <cy/core/memory/system_allocator.h>
#include <cy/servers/audio/server.h>
#include <cy/test/test.h>

#include <chrono>
#include <string_view>
#include <thread>
#include <vector>

#include "play_audio.h"

using namespace cy::audio;
using cy::f32;
using cy::u32;

namespace {

cy::Allocator& allocator() noexcept {
    return cy::system_allocator(cy::MemoryDomain::Audio);
}

/// Wait, on the game thread, for the device's thread to have pulled `frames`.
[[nodiscard]] bool pulled(const cy::play::PlayAudio& audio, cy::u64 frames) {
    for (int attempt = 0; attempt < 300; ++attempt) {
        if (audio.report().device_frames >= frames) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

}  // namespace

CY_TEST_CASE("play audio device: the game's sound reaches the device's thread at its volume") {
    cy::play::PlayAudio audio(cy::play::PlayAudio::platform_device(allocator(), true));
    AudioBackendConfig device;
    device.requested.sample_rate = 48000;
    device.requested.layout = ChannelLayout::Stereo;
    device.requested.buffer_frames = 480;
    CY_REQUIRE(static_cast<bool>(audio.initialize(device)));
    AudioServer server(allocator());
    AudioServerConfig config;
    config.requested = audio.format();
    config.block_frames = 120;
    CY_REQUIRE(static_cast<bool>(server.configure(config)));
    CY_REQUIRE(static_cast<bool>(server.initialize_with(audio)));
    CY_CHECK(std::string_view(audio.name()) == "miniaudio-simulated");
    CY_CHECK_FALSE(audio.is_null_backend());

    // Before the host's first frame: buses made and volumes set with no device thread running.
    cy::play::PlayMix mix;
    CY_REQUIRE(static_cast<bool>(mix.attach(server, nullptr)));
    cy::play::PlayerSettings settings;
    settings.sfx_volume = 0.5F;
    mix.apply(settings);
    CY_CHECK_FALSE(audio.running());

    // A second of a constant 0.8 on the effects bus, played before the device starts.
    std::vector<f32> samples(48000, 0.8F);
    ClipDescription clip;
    clip.name = cy::Name::intern("tone");
    clip.samples = samples.data();
    clip.frame_count = static_cast<u32>(samples.size());
    clip.channels = 1;
    clip.sample_rate = 48000;
    const auto handle = server.create_clip(clip);
    CY_REQUIRE(static_cast<bool>(handle));
    VoiceDescription voice;
    voice.clip = *handle;
    voice.bus = mix.sfx();
    CY_REQUIRE(static_cast<bool>(server.play(voice)));
    server.update(1.0F / 60.0F);

    audio.release();
    CY_CHECK(audio.running());
    CY_CHECK(pulled(audio, cy::u64{48000} / 10U));
    const cy::play::PlayAudioReport report = audio.report();
    CY_CHECK(std::string_view(report.backend) == "miniaudio-simulated");
    CY_CHECK_EQ(report.losses, 0U);
    CY_CHECK_EQ(report.null_frames, 0U);
    // The tone at half: heard, and through the bus the player turned down. Panned centre, a mono
    // source lands on each ear at or under its level, never over it.
    CY_CHECK_GT(report.device_peak, 0.1F);
    CY_CHECK(report.device_peak <= 0.4F + 1e-3F);

    server.shutdown();
    CY_CHECK_FALSE(audio.running());
}
