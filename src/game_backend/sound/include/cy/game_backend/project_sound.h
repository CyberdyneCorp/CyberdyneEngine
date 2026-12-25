// SPDX-License-Identifier: MIT
// cy/game_backend/project_sound.h — a project's sound, playing: its mixer, its cues, the sources of
// its world and what its behaviours start, over one `AudioServer`.
//
// The editor's Play mode and a packaged world are both this class, so they sound the same. The
// editor's adds previews and the state its panels show (cy/editor/audio_authoring.h).

#pragma once

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/game_backend/audio_backend.h>
#include <cy/game_backend/sound_assets.h>
#include <cy/servers/audio/backend.h>
#include <cy/servers/audio/server.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace cy::game_backend {

/// Where a voice stands. A voice that is not spatial ignores the rest.
struct SoundPlacement {
    bool spatial = false;
    Vec3 position{0.0F, 0.0F, 0.0F};
    f32 min_distance = 1.0F;
    f32 max_distance = 100.0F;
    audio::AttenuationModel model = audio::AttenuationModel::Inverse;
};

class ProjectSound {
public:
    static constexpr u32 kSampleRate = kSoundRate;
    static constexpr u32 kBlockFrames = 240;
    static constexpr usize kMaxCues = 256;

    /// `device`, when given, is borrowed and must outlive this; without one the null backend is
    /// used and `pump` drives it.
    explicit ProjectSound(Allocator& allocator, audio::AudioBackend* device = nullptr) noexcept;
    virtual ~ProjectSound();
    ProjectSound(const ProjectSound&) = delete;
    ProjectSound& operator=(const ProjectSound&) = delete;
    ProjectSound(ProjectSound&&) = delete;
    ProjectSound& operator=(ProjectSound&&) = delete;

    [[nodiscard]] Status initialize() noexcept;
    [[nodiscard]] bool initialized() const noexcept { return initialized_; }

    /// The directory every sound file is read from.
    void set_project(std::string root) noexcept { project_ = std::move(root); }

    /// Reconcile the server's bus graph with `cymixer 1` text. Nothing changes when it is refused.
    [[nodiscard]] Status apply_mixer(std::string_view text) noexcept;

    /// Make `cymixer 1` text the graph, keeping each bus that keeps its name.
    [[nodiscard]] Status apply_mixer(const Mixer& mixer) noexcept;

    /// Apply the project's `game/audio/mixer.cymixer`, when it has one. What the runtime does when
    /// it starts and when Play starts, so the graph Play mixes through is the one on disk whether
    /// or not an editor sent it.
    [[nodiscard]] Status apply_project_mixer() noexcept;

    /// Load or replace a cue under `name`, and name it for Swift.
    [[nodiscard]] Status load_cue(std::string_view name, std::string_view text) noexcept;

    /// Make ready for Play before its behaviours start: the project's mixer, and `cues` as the
    /// files are now, each named for Swift, so the first thing a behaviour does can be a sound.
    /// `tree` is where a sound attached to an entity follows it, until `stop_play`. A cue that does
    /// not load is refused with its path in `refused`; every other one is loaded all the same.
    [[nodiscard]] Status load_play(const std::vector<std::string>& cues, scene::SceneTree* tree,
                                   std::string& refused) noexcept;

    /// Start every enabled, autoplaying source in `world`, spatialised at its transform. On a
    /// refusal nothing plays and `refused` is the source's entity.
    [[nodiscard]] Status start_play(const scene::serialization::World& world,
                                    std::string& refused) noexcept;

    /// Stop every sound of the game: its sources, and what its behaviours and graphs started. A
    /// bus a behaviour turned up or down goes back to where it was.
    void stop_play() noexcept;

    /// Hold or resume every sound of the game, for Play's Pause.
    void pause_play(bool paused) noexcept;

    /// Where the listener is: the camera the frame is seen through.
    void set_listener(Vec3 position, Vec3 forward) noexcept;

    /// One frame: the adapter's fades, the server's update, and the mix when nothing else pulls it.
    void pump(f32 delta_seconds) noexcept;

    [[nodiscard]] audio::AudioServer& server() noexcept { return server_; }
    [[nodiscard]] const audio::AudioServer& server() const noexcept { return server_; }
    /// What ABI 1.3's `audio_*` entries reach during Play.
    [[nodiscard]] AudioAdapter& adapter() noexcept { return adapter_; }
    [[nodiscard]] audio::BusHandle bus(std::string_view name) const noexcept;
    /// The world's sources that are sounding.
    [[nodiscard]] usize play_voices() const noexcept { return play_voices_.size(); }
    [[nodiscard]] bool playing() const noexcept { return play_active_; }
    [[nodiscard]] usize cues() const noexcept { return cues_.size(); }

protected:
    /// A voice this object started, and the bus it was started on, which a mixer edit can remove.
    struct ActiveVoice {
        audio::VoiceHandle voice;
        audio::BusHandle bus;
    };

    struct LoadedCue {
        std::string name;
        Cue cue;
        std::vector<f32> samples;
        audio::ClipHandle clip;
    };

    /// Stop what is not the game's, a preview: Play is about to start, or a cue to be replaced.
    virtual void stop_others() noexcept {}
    /// `settle` what is not the game's.
    virtual void settle_others() noexcept {}

    /// Forget the voices that finished, and stop those whose bus is gone. Stopped rather than
    /// rerouted: which bus a voice belongs on is the author's.
    void settle(std::vector<ActiveVoice>& voices) noexcept;
    [[nodiscard]] const LoadedCue* find_cue(std::string_view name) const noexcept;
    [[nodiscard]] Expected<ActiveVoice, Error> start_voice(const LoadedCue& cue,
                                                           const SoundPlacement& placement,
                                                           bool looping) noexcept;
    [[nodiscard]] const std::vector<std::string>& bus_names() const noexcept { return bus_names_; }
    [[nodiscard]] const std::vector<audio::BusHandle>& bus_handles() const noexcept {
        return bus_handles_;
    }
    [[nodiscard]] const std::vector<std::unique_ptr<LoadedCue>>& loaded_cues() const noexcept {
        return cues_;
    }

private:
    /// A replaced cue's samples, kept until no device thread can be reading them.
    struct Retired {
        std::unique_ptr<LoadedCue> cue;
        f32 seconds = 0.0F;
    };

    [[nodiscard]] Status reconcile(const Mixer& mixer) noexcept;
    [[nodiscard]] Status configure_bus(const MixerBus& bus) noexcept;
    [[nodiscard]] Status add_effects(audio::BusHandle handle, const MixerBus& bus) noexcept;
    [[nodiscard]] Status load_cue_file(std::string_view reference) noexcept;
    [[nodiscard]] Status name_cue(const LoadedCue& cue) noexcept;
    [[nodiscard]] Status start_source(const EmitterMarker& source) noexcept;
    void drop_retired(f32 delta_seconds) noexcept;

    audio::AudioBackend* device_;
    std::unique_ptr<audio::NullAudioBackend> null_device_;
    audio::AudioServer server_;
    AudioAdapter adapter_;
    std::string project_;
    std::vector<std::string> bus_names_;
    std::vector<audio::BusHandle> bus_handles_;
    std::vector<std::unique_ptr<LoadedCue>> cues_;
    std::vector<Retired> retired_;
    std::vector<ActiveVoice> play_voices_;
    std::vector<f32> mix_scratch_;
    audio::ListenerHandle listener_;
    f32 pending_seconds_ = 0.0F;
    bool play_active_ = false;
    bool initialized_ = false;
};

}  // namespace cy::game_backend
