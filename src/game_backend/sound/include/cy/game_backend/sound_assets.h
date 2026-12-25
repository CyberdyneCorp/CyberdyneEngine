// SPDX-License-Identifier: MIT
// cy/game_backend/sound_assets.h — the files a project's sound is authored in: the mixer
// (`cymixer 1`), the cues (`cycue 1`) and the world's `cy::audio::AudioSource`s.
//
// The editor, its Play mode, the packager and a packaged game all read them here, so what one takes
// the others take, and what one refuses is refused with the same words.

#pragma once

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/servers/audio/bus.h>
#include <cy/servers/audio/server.h>

#include <string>
#include <string_view>
#include <vector>

namespace cy::scene::serialization {
class World;
}  // namespace cy::scene::serialization

namespace cy::game_backend {

/// The rate a project's clips are in.
inline constexpr u32 kSoundRate = 48000;

/// The most buses a mixer has.
inline constexpr usize kMaxBuses = 32;

/// The scene component a sound-emitting entity carries. Matched by name, like `cy::vfx::Effect`.
inline constexpr std::string_view kAudioSourceComponent = "cy::audio::AudioSource";

/// Where a project keeps its mixer, as `cy_editor_services::audio::DEFAULT_MIXER` says.
inline constexpr std::string_view kProjectMixer = "game/audio/mixer.cymixer";

/// One send of a mixer bus.
struct MixerSend {
    std::string target;
    f32 level = 0.0F;
};

/// One effect in a mixer bus's chain, in the server's own terms.
struct MixerEffect {
    audio::EffectKind kind = audio::EffectKind::Gain;
    f32 parameter_a = 1.0F;
    f32 parameter_b = 0.0F;
    bool bypass = false;
};

/// One bus of a `.cymixer` asset.
struct MixerBus {
    std::string name;
    std::string output;  ///< empty for Master
    f32 volume = 1.0F;
    bool mute = false;
    bool solo = false;
    bool bypass = false;
    std::vector<MixerSend> sends;
    std::vector<MixerEffect> effects;
};

/// A whole `.cymixer` asset, validated: Master first, every name unique, every route known, and
/// the graph acyclic through outputs and sends together.
struct Mixer {
    std::vector<MixerBus> buses;
};

/// Parse and validate `cymixer 1` text. Refuses, naming the line, anything the server would refuse.
[[nodiscard]] Expected<Mixer, Error> parse_mixer(std::string_view text) noexcept;

/// The effect kind a mixer names, or `EffectKind::Count` for a name the server does not have.
[[nodiscard]] audio::EffectKind effect_kind_named(std::string_view name) noexcept;

/// The attenuation model a source names, or `AttenuationModel::Count`.
[[nodiscard]] audio::AttenuationModel attenuation_model_named(std::string_view name) noexcept;

/// A `.cycue` asset.
struct Cue {
    std::string clip;  ///< `tone:<hertz>:<seconds>` or a project-relative `.wav`
    std::string bus = "Master";
    f32 volume = 1.0F;
    f32 pitch = 1.0F;
    f32 volume_variation = 0.0F;
    f32 pitch_variation = 0.0F;
    bool looping = false;
    /// `clip` is a tone, and no file.
    bool synthesised = false;
};

/// Parse and validate `cycue 1` text.
[[nodiscard]] Expected<Cue, Error> parse_cue(std::string_view text) noexcept;

/// An authored audio source in the open world.
struct EmitterMarker {
    u64 identity = 0;
    std::string name;  ///< the entity's, for a person
    Vec3 position{0.0F, 0.0F, 0.0F};
    f32 min_distance = 1.0F;
    f32 max_distance = 100.0F;
    audio::AttenuationModel model = audio::AttenuationModel::Inverse;
    std::string cue;
    bool autoplay = true;
    bool enabled = true;
};

/// Read every `cy::audio::AudioSource` in a world. A malformed source is refused rather than
/// skipped, because a silent emitter is indistinguishable from a quiet one; `refused`, when given,
/// is then its entity's name.
[[nodiscard]] Expected<std::vector<EmitterMarker>, Error> read_emitters(
    const scene::serialization::World& world, std::string* refused = nullptr) noexcept;

/// Every `.cycue` below `project`, by its path from there, in order. Hidden and `build`
/// directories are left out.
[[nodiscard]] std::vector<std::string> project_cues(const std::string& project) noexcept;

/// The name a behaviour plays a cue by: its file's, without the directory and the extension.
[[nodiscard]] std::string_view sound_stem(std::string_view reference) noexcept;

/// Whether `reference` stays below the directory it is joined to.
[[nodiscard]] bool inside_project(std::string_view reference) noexcept;

/// A whole file of the project, by its path from there.
[[nodiscard]] Expected<std::string, Error> read_sound_file(const std::string& project,
                                                           std::string_view reference) noexcept;

/// The samples of a cue's clip, interleaved at `kSoundRate`: the tone, or the file decoded.
[[nodiscard]] Status render_clip(const std::string& project, const Cue& cue,
                                 std::vector<f32>& samples, u32& channels) noexcept;

}  // namespace cy::game_backend
