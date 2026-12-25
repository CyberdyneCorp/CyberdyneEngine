// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_PLAY_PLAY_AUDIO_H
#define CY_SAMPLE_PLAY_PLAY_AUDIO_H
// play_audio.h — the sound a played game makes: the platform's output device, through miniaudio
// (PipeWire or PulseAudio, then ALSA, on Linux; CoreAudio on macOS; WASAPI on Windows), with the
// engine's null backend behind it for when there is none, and the music and effects buses a
// player's volumes scale.
//
// `PlayAudio` IS AN `AudioBackend`: a game host hands it to `AudioServer::initialize_with` in place
// of its own null backend, and the server neither knows nor cares which of the two is behind it.
//
//   a device              the server's `render` runs on the device's thread, as it would on any
//                         device; the game host stops driving its null backend (`advance`)
//   no device at start    the engine's null backend, driven by the wall clock from `pump` so the
//   or a device lost      mix still advances — one-shots end, streams drain — and silent
//   recovery              every so often (two seconds, doubling to thirty), the device is opened
//                         again at the format the server mixes at; on success it takes over
//
// A device is LOST when it stops without being asked to — unplugged, its server gone — which
// `pump` sees as `running()` turning false. Moving between outputs while a device runs (a headset
// plugged in) is the platform's to do and miniaudio's to follow: PipeWire and PulseAudio move the
// stream, and CoreAudio and WASAPI reroute the default device.
//
// STARTED HELD. `start` records the server's render function and starts nothing until `release`,
// which the play host calls on its first frame: the play host routes the game's sounds through its
// buses (`PlayMix`) between the game host's start and that frame, and a bus graph must not change
// while a device thread mixes it.
//
// HEADLESS AND SCRIPTED RUNS DO NOT USE THIS. They keep the game host's driven null backend, and so
// their mixes and digests.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/allocator.h>
#include <cy/servers/audio/backend.h>
#include <cy/servers/audio/handles.h>

#include <atomic>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

#include "player_settings.h"

namespace cy::audio {
class AudioServer;
}  // namespace cy::audio

namespace cy::game_backend {
class AudioAdapter;
}  // namespace cy::game_backend

namespace cy::play {

/// What `--audio` asks for.
enum class AudioMode : u8 {
    /// The platform's output device: a person's `--play`.
    Device,
    /// miniaudio's null device: a device thread and no sound card (MiniaudioOptions::simulated).
    Simulated,
    /// The game host's own driven null backend, as a scripted run has.
    Off,
};

/// `device`, `simulated` or `off`; false for anything else.
[[nodiscard]] bool parse_audio_mode(std::string_view text, AudioMode& out) noexcept;
[[nodiscard]] const char* audio_mode_name(AudioMode mode) noexcept;

/// What the audio did over a run, for the play report.
struct PlayAudioReport {
    /// The backend sounding at the end: "miniaudio", "miniaudio-simulated" or "null".
    const char* backend = "null";
    /// Frames the device's thread pulled, and frames the null backend mixed in its place.
    u64 device_frames = 0;
    u64 null_frames = 0;
    /// The loudest sample the device was handed: proof the game's sounds reached it.
    f32 device_peak = 0.0F;
    /// Devices that stopped underneath the game, and devices opened again after one.
    u32 losses = 0;
    u32 recoveries = 0;
    /// Opens that failed: at start, and on each retry.
    u32 failed_opens = 0;
};

class PlayAudio final : public audio::AudioBackend {
public:
    /// A device backend, made fresh for each attempt to open one.
    using DeviceFactory = std::function<std::unique_ptr<audio::AudioBackend>()>;

    /// The first retry after a failed open or a loss, and the longest wait between retries.
    static constexpr f64 kFirstRetrySeconds = 2.0;
    static constexpr f64 kLongestRetrySeconds = 30.0;

    /// `factory` empty is a build with no device backend: the null backend, always.
    explicit PlayAudio(DeviceFactory factory) noexcept;
    ~PlayAudio() override;

    PlayAudio(const PlayAudio&) = delete;
    PlayAudio& operator=(const PlayAudio&) = delete;
    PlayAudio(PlayAudio&&) = delete;
    PlayAudio& operator=(PlayAudio&&) = delete;

    /// The platform's device (miniaudio), or miniaudio's null device when `simulated`; an empty
    /// factory in a build without CY_AUDIO.
    [[nodiscard]] static DeviceFactory platform_device(Allocator& allocator, bool simulated);

    // --- AudioBackend ----------------------------------------------------------------------------

    [[nodiscard]] const char* name() const noexcept override;
    [[nodiscard]] Status initialize(const audio::AudioBackendConfig& config) noexcept override;
    void shutdown() noexcept override;
    [[nodiscard]] audio::AudioFormat format() const noexcept override { return format_; }
    [[nodiscard]] Status enumerate_outputs(Array<audio::AudioDeviceInfo>& out) noexcept override;
    [[nodiscard]] Status select_output(Name device_id) noexcept override;
    [[nodiscard]] Status start(audio::AudioRenderFn render, void* user) noexcept override;
    void stop() noexcept override;
    [[nodiscard]] bool running() const noexcept override;
    [[nodiscard]] u64 frames_played() const noexcept override;
    [[nodiscard]] u32 output_latency_frames() const noexcept override;
    [[nodiscard]] bool is_null_backend() const noexcept override;

    // --- The game thread -------------------------------------------------------------------------

    /// Start what `start` asked for. Until this, nothing sounds and nothing mixes.
    void release() noexcept;
    /// Once a frame, `seconds` of wall time since the last: a lost device noticed, the null
    /// backend driven while it stands in, a retry when one is due.
    void pump(f64 seconds) noexcept;

    /// Whether a device is sounding now.
    [[nodiscard]] bool on_device() const noexcept { return active_ == device_.get() && device_; }
    [[nodiscard]] PlayAudioReport report() const noexcept;

private:
    static void device_render(f32* frames, u32 frame_count, u32 channels, void* user) noexcept;
    static void null_render(f32* frames, u32 frame_count, u32 channels, void* user) noexcept;

    /// A device opened at `requested`, or null and why not (logged).
    [[nodiscard]] std::unique_ptr<audio::AudioBackend> open_device(
        const audio::AudioBackendConfig& requested) noexcept;
    [[nodiscard]] Status start_active() noexcept;
    void fall_back() noexcept;
    void retry() noexcept;
    void schedule_retry() noexcept;
    void mix_null(f64 seconds) noexcept;

    DeviceFactory factory_;
    std::unique_ptr<audio::AudioBackend> device_;
    audio::NullAudioBackend null_;
    audio::AudioBackend* active_ = &null_;
    audio::AudioBackendConfig config_;
    audio::AudioFormat format_;
    audio::AudioRenderFn render_ = nullptr;
    void* render_user_ = nullptr;
    bool initialized_ = false;
    bool wanted_ = false;
    bool held_ = true;
    bool started_ = false;
    f64 retry_in_ = 0.0;
    f64 retry_wait_ = kFirstRetrySeconds;
    f64 null_owed_ = 0.0;
    std::vector<f32> null_scratch_;
    std::atomic<u64> device_frames_{0};
    std::atomic<f32> device_peak_{0.0F};
    u64 null_frames_ = 0;
    u32 losses_ = 0;
    u32 recoveries_ = 0;
    u32 failed_opens_ = 0;
};

/// The game's sounds through a music bus and an effects bus under the master, and the player's
/// volumes on the three. Cues a game plays with no bus of its own go to the effects bus, streamed
/// tracks — music, ambience beds — to the music bus (`AudioAdapter::set_default_buses`).
class PlayMix {
public:
    /// Find or create the buses `music` and `sfx`, in any case of letters, and route the adapter's
    /// defaults through them. Before a device mixes (see `PlayAudio`'s STARTED HELD).
    [[nodiscard]] Status attach(audio::AudioServer& server,
                                game_backend::AudioAdapter* adapter) noexcept;
    /// The player's volumes, each of the level its bus had when attached.
    void apply(const PlayerSettings& settings) noexcept;

    [[nodiscard]] bool attached() const noexcept { return server_ != nullptr; }
    [[nodiscard]] audio::BusHandle music() const noexcept { return music_; }
    [[nodiscard]] audio::BusHandle sfx() const noexcept { return sfx_; }

private:
    audio::AudioServer* server_ = nullptr;
    audio::BusHandle music_;
    audio::BusHandle sfx_;
    f32 master_level_ = 1.0F;
    f32 music_level_ = 1.0F;
    f32 sfx_level_ = 1.0F;
};

}  // namespace cy::play

#endif  // CY_SAMPLE_PLAY_PLAY_AUDIO_H
