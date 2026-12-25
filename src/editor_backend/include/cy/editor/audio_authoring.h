// SPDX-License-Identifier: MIT
// cy/editor/audio_authoring.h — the engine half of the editor's audio tools. Issue #29.
//
// The editor authors two project assets and one scene component, and never mixes a sample:
//
//   *.cymixer                 the bus graph: buses, routing, sends, the effect chain
//   *.cycue                   one playable sound: a clip, its bus, gain, pitch and variation
//   cy::audio::AudioSource    a scene entity that plays a cue at its transform
//
// This file turns each of them into `cy::audio::AudioServer` state. The editor sends the asset's
// text over the backend service (`audio.*` operations, see audio_service.h) and reads back what the
// server now holds, so an author sees the gain the mixer applied rather than the one they typed.
//
// PLAYING IS SHARED. What reads the assets and plays them is `cy::game_backend::ProjectSound`,
// which a packaged world plays through too; what is here is the editor's alone.
//
// ONE SERVER, THREE USERS. The window runtime owns one `AudioAuthoring`; the mixer editor, cue
// preview and editor Play all go through it, and the Swift adapter it exposes is the one ABI 1.3's
// `audio_*` entries reach during Play. A bus renamed in the mixer is the bus `Audio.bus("Music")`
// finds on the next press of Play.
//
// DRIVEN WHEN THERE IS NO DEVICE. With the null backend nothing pulls the mix, so `pump` advances
// it by the frame's worth of samples; with a device the device thread renders and `pump` only runs
// the game-thread half. Either way the per-bus levels the editor reads are the mixer's own.

#pragma once

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/game_backend/project_sound.h>
#include <cy/game_backend/sound_assets.h>

#include <string>
#include <string_view>
#include <vector>

namespace cy::editor {

using game_backend::attenuation_model_named;
using game_backend::Cue;
using game_backend::effect_kind_named;
using game_backend::EmitterMarker;
using game_backend::kAudioSourceComponent;
using game_backend::kProjectMixer;
using game_backend::Mixer;
using game_backend::MixerBus;
using game_backend::MixerEffect;
using game_backend::MixerSend;
using game_backend::parse_cue;
using game_backend::parse_mixer;
using game_backend::read_emitters;

/// Where a preview voice is heard from. Non-spatial previews ignore everything but `spatial`.
struct PreviewPlacement {
    bool spatial = false;
    Vec3 position{0.0F, 0.0F, 0.0F};
    Vec3 listener{0.0F, 0.0F, 0.0F};
    Vec3 listener_forward{0.0F, 0.0F, -1.0F};
    f32 min_distance = 1.0F;
    f32 max_distance = 100.0F;
    audio::AttenuationModel model = audio::AttenuationModel::Inverse;
};

/// What the last preview started, measured by the engine.
struct PreviewReport {
    bool present = false;
    std::string cue;
    bool playing = false;
    f32 distance = 0.0F;
    f32 gain = 1.0F;  ///< the attenuation the server's own curve gives at `distance`
    f32 left = 1.0F;  ///< constant-power pan, in the listener's frame
    f32 right = 1.0F;
};

/// The project's sound as Play and a packaged game have it, with cue previews and the replies the
/// editor's audio panels read.
class AudioAuthoring final : public game_backend::ProjectSound {
public:
    using ProjectSound::ProjectSound;
    ~AudioAuthoring() override;
    AudioAuthoring(const AudioAuthoring&) = delete;
    AudioAuthoring& operator=(const AudioAuthoring&) = delete;
    AudioAuthoring(AudioAuthoring&&) = delete;
    AudioAuthoring& operator=(AudioAuthoring&&) = delete;

    /// Play a loaded cue once as a preview. The previous preview voice is stopped first.
    [[nodiscard]] Status preview(std::string_view name, const PreviewPlacement& placement) noexcept;

    /// Stop every preview voice.
    void stop_preview() noexcept;

    /// Encode the state reply every `audio.*` operation answers with (schema 1).
    [[nodiscard]] Status encode_state(Array<u8>& out) const noexcept;

    /// Encode `audio.capabilities.get`'s reply: the vocabulary the mixer editor offers.
    [[nodiscard]] Status encode_capabilities(Array<u8>& out) const noexcept;

    [[nodiscard]] const PreviewReport& last_preview() const noexcept { return preview_report_; }

private:
    void stop_others() noexcept override { stop_preview(); }
    void settle_others() noexcept override;

    std::vector<ActiveVoice> preview_voices_;
    PreviewReport preview_report_;
};

}  // namespace cy::editor
