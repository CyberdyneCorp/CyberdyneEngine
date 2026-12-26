// SPDX-License-Identifier: MIT
#pragma once

#include <cy/abi/game/animation.h>
#include <cy/abi/game/audio.h>
#include <cy/abi/game/illumination.h>
#include <cy/abi/host.h>
#include <cy/abi/module.h>
#include <cy/core/memory/ownership.h>
#include <cy/editor/behaviour_service.h>
#include <cy/game_backend/authored_play.h>
#include <cy/game_backend/remote_input.h>
#include <cy/gameplay/play/session.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/servers/input/server.h>
#include <cy/terrain/region.h>

#include <string>

namespace cy::sample::editor_window {

#if defined(CY_EDITOR_WINDOW_HAS_VFX)
class SceneVfxRuntime;
#endif

/// Runs the project's Swift behaviours while the hosted Play session is active, through the runtime
/// a packaged world runs them with (`cy::game_backend::AuthoredPlay`), and describes their exports
/// to the inspector (`script.behaviour.exports`) whether or not it is. What is the editor's alone
/// is here: finding the project's newest build, reloading it, and the services the viewport lends.
class ScriptRuntime : private abi::VfxEffectBackend, public editor::BehaviourCatalogue {
public:
    ScriptRuntime(Allocator& allocator, const char* project,
                  const char* module_path = nullptr) noexcept;

    /// `ground` is the terrain as sculpted now and `trunks` the trees painted on it, solid until
    /// `stop`; null for a world without them.
    [[nodiscard]] Status start(gameplay::PlaySession& play,
                               const scene::serialization::World& authored,
                               const terrain::RegionSnapshot* ground = nullptr,
                               const game_backend::TrunkStand* trunks = nullptr) noexcept;
    void stop() noexcept;
    /// One fixed step: the input since the last, then the game's.
    [[nodiscard]] Status tick(gameplay::PlaySession& play, f32 dt) noexcept;
    /// One frame. Play runs one per fixed tick, after the tick's animation, so a behaviour reads
    /// the tick's animation events (`Animation.events(for:)`) where a game reads them.
    void frame(f32 dt) noexcept;
    /// What the last refused `start` refused, for a person.
    [[nodiscard]] const std::string& problem() const noexcept {
        return input_refused_.empty() ? running_.problem() : input_refused_;
    }
    /// The game Play is running: its step, frame, input, camera and state.
    [[nodiscard]] game_backend::AuthoredPlay& game() noexcept { return running_; }
    /// What a person presses, in Play. A host sends it events.
    [[nodiscard]] input::InputServer& input() noexcept { return input_; }
    /// What a person pressed in the editor's Game view, for the next tick; `RemoteInput::accept`.
    [[nodiscard]] Status receive_input(u32 schema_version, Span<const u8> batch) noexcept;
    /// Let go of every key and button: the editor went away, or Play paused.
    void release_input() noexcept { remote_.release(now_); }
    /// What the last refused `receive_input` was refused for.
    [[nodiscard]] const std::string& input_problem() const noexcept { return remote_.problem(); }
    [[nodiscard]] Expected<abi::ReloadReport, Error> reload(const char* library) noexcept;
    [[nodiscard]] bool active() const noexcept { return running_.scripted(); }
    [[nodiscard]] u32 count() const noexcept { return running_.count(); }
    /// ABI 1.22: the exports of `name`. During Play, from the running generation; otherwise from
    /// the project's latest built module, loaded on its own host for describing only and
    /// replaced when a newer build appears. Unavailable when nothing is built.
    [[nodiscard]] Expected<Span<const CyExportDesc>, Error> exports(
        std::string_view name) noexcept override;
    /// The ScriptBehaviour field the last refused `start` could not apply, or empty.
    [[nodiscard]] const std::string& refused_override() const noexcept {
        return running_.refused_override();
    }
    /// The live instance on the authored node `identity`, for reading an export during Play.
    [[nodiscard]] Expected<CyVar, Error> read_export(u64 identity,
                                                     const char* name) const noexcept {
        return running_.read_export(identity, name);
    }
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    void bind_scene_vfx(SceneVfxRuntime* runtime) noexcept { scene_vfx_ = runtime; }
#endif
    /// What ABI 1.3's `audio_*` entries reach during Play: the editor's own audio server's
    /// adapter, so a Swift behaviour plays the cues and buses the author sees in the mixer — and
    /// the same adapter the gameplay graphs play through. Null: unavailable.
    void bind_audio(abi::game::AudioBackend* audio) noexcept { audio_ = audio; }
    /// What ABI 1.7's `animation_*` entries reach during Play: the adapter over Play's own
    /// animation system and the project's baked rigs (`play_animation.h`). Bound before `start`, so
    /// a behaviour's `onCreate` can attach an animator. Null: unavailable.
    void bind_animation(abi::game::AnimationBackend* animation) noexcept { animation_ = animation; }
    /// What ABI 1.9's `gi_*` entries reach during Play: the adapter over the editor's own GI — the
    /// system the viewport is lit by on the device — so a project's Swift game tunes the GI the
    /// author sees. Bound before `start` so `onCreate` can place a volume; rebound when the GI is
    /// rebuilt. Null: unavailable.
    void bind_illumination(abi::game::IlluminationBackend* illumination) noexcept;

private:
    [[nodiscard]] CyResult set(CyEntity entity, const char* emitter, const char* parameter,
                               const CyVar& value) noexcept override;
    [[nodiscard]] CyResult get(CyEntity entity, const char* emitter, const char* parameter,
                               CyVar& out_value) noexcept override;
    [[nodiscard]] u64 scene_node(CyEntity entity) const noexcept;
    [[nodiscard]] std::string module_library() const;
    /// A server with the actions the project declares now, so an edit counts from the next Play.
    [[nodiscard]] Status start_input() noexcept;
    Allocator* allocator_;
    std::string project_;
    std::string module_path_;
    std::string active_library_;
    input::InputServer input_;
    bool input_ready_ = false;
    /// The project's input file and what is wrong with it, when that is what `start` refused.
    std::string input_refused_;
    game_backend::RemoteInput remote_{input_};
    Nanoseconds now_ = 0;
    game_backend::AuthoredPlay running_;
    // The describing-only runtime `exports` loads outside Play. Dropped before Play loads the
    // module, so the image is never initialised by two hosts at once.
    abi::Host catalogue_host_;
    UniquePtr<abi::BehaviourRuntime> catalogue_;
    std::string catalogue_library_;
    gameplay::PlaySession* play_ = nullptr;
    const scene::serialization::World* authored_ = nullptr;
    abi::game::AudioBackend* audio_ = nullptr;
    abi::game::AnimationBackend* animation_ = nullptr;
    abi::game::IlluminationBackend* illumination_ = nullptr;
#if defined(CY_EDITOR_WINDOW_HAS_VFX)
    SceneVfxRuntime* scene_vfx_ = nullptr;
#endif
};

}  // namespace cy::sample::editor_window
