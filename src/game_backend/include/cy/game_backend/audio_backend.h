// SPDX-License-Identifier: MIT
// cy/game_backend/audio_backend.h — the `audio` adapter behind ABI 1.3. `add-swift-game-api`.
//
// OWNER: implementer C. Implements cy/abi/game/audio.h over `cy::audio::AudioServer` and its
// `BusGraph`, to the contract in design.md.
//
// WHAT THE ADAPTER ADDS TO THE SERVER. The server plays clips by handle, stops with its own short
// click guard, and sets bus gains at once. The ABI names cues and buses, fades a stop, a start and
// a bus over a caller's duration, and lets a voice follow an entity. So the adapter keeps three
// small tables — the cue names, the voices it is fading or moving, the buses it is ramping — and
// advances them in `update()`, which the embedder calls once per frame on the game thread, before
// `AudioServer::update`.
//
// HANDLES. `CyAudioCue` carries a `ClipHandle`'s bits, `CyAudioBus` a `BusHandle`'s and
// `CyAudioVoice` a `VoiceHandle`'s, generation included. Nothing is looked up by address, so a
// voice whose slot was reused answers "not playing", and stopping it touches nobody else's sound.
//
// STREAMS (ABI 1.18, issue #87). With a `cy::audio::StreamPlayer` bound (`bind_streams`), the
// adapter answers the streamed-track entries: tracks are named with `add_track`, a `CyAudioTrack`
// is the track's place in that table plus one, and a `CyAudioStream` is the player's `StreamId`,
// which is never reused — so an ended stream never names a later one. `update()` pumps the player.

#pragma once

#include <cy/abi/game/audio.h>
#include <cy/abi/host.h>
#include <cy/audio/streaming.h>
#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/core/values/name.h>
#include <cy/ecs/entity.h>
#include <cy/servers/audio/server.h>

namespace cy::scene {
class SceneTree;
}  // namespace cy::scene

namespace cy::game_backend {

/// How a cue is authored: what a request plays it with where it asks for nothing of its own.
struct CueDefaults {
    Name bus;  ///< by name, as a mixer edit replaces buses; empty is the host's default bus
    f32 volume = 1.0F;
    f32 pitch = 1.0F;
    f32 volume_variation = 0.0F;
    f32 pitch_variation = 0.0F;
    bool looping = false;
};

/// Implements `cy::abi::game::AudioBackend`.
class AudioAdapter final : public abi::game::AudioBackend {
public:
    /// `server` is borrowed and outlives the adapter. `tree`, when given, is where an attached
    /// voice reads its entity's world position; with none, CY_AUDIO_PLAY_ATTACH is UNAVAILABLE.
    AudioAdapter(audio::AudioServer& server, Allocator& allocator,
                 scene::SceneTree* tree = nullptr) noexcept;

    AudioAdapter(const AudioAdapter&) = delete;
    AudioAdapter& operator=(const AudioAdapter&) = delete;
    AudioAdapter(AudioAdapter&&) = delete;
    AudioAdapter& operator=(AudioAdapter&&) = delete;
    ~AudioAdapter() override = default;

    /// Name a clip the server holds as a cue. Naming it again points the name at the new clip.
    [[nodiscard]] Status add_cue(Name name, audio::ClipHandle clip,
                                 const CueDefaults& authored = {}) noexcept;

    /// The tree attached voices follow from here on; null is none.
    void bind_tree(scene::SceneTree* tree) noexcept { tree_ = tree; }

    /// The game is over: stop every voice `play` started that still sounds, forget the fades, and
    /// put each bus `set_bus_volume` moved back to the volume it had.
    void stop_all() noexcept;
    /// Hold or resume every voice `play` started.
    void pause_all(bool paused) noexcept;
    /// The mixer was applied anew: the volumes buses have now are the authored ones.
    void forget_bus_volumes() noexcept;

    /// Once per frame, game thread: advance fades, move attached voices to their entities, and
    /// forget voices the mixer finished. Pumps the bound stream player.
    void update(f32 delta_seconds) noexcept;

    /// Answer the streamed-track entries with `player`, borrowed; null unbinds, and the entries
    /// answer UNAVAILABLE again.
    void bind_streams(audio::StreamPlayer* player) noexcept { streams_ = player; }
    /// Name a cooked track for `audio_find_track`, and register it with the bound player.
    [[nodiscard]] Status add_track(Name name, const audio::TrackSource& track) noexcept;

    /// Where a cue and a track a game plays with no bus of its own (`bus` zero) are routed: a
    /// host's effects and music buses, which a player's volume settings scale. Null, or a bus that
    /// is no longer alive, is the master bus, as it is without this call.
    void set_default_buses(audio::BusHandle cues, audio::BusHandle tracks) noexcept {
        cue_bus_ = cues;
        track_bus_ = tracks;
    }
    /// Voices the adapter is still fading or moving. For a test and for diagnostics.
    [[nodiscard]] usize tracked_voices() const noexcept { return voices_.size(); }

    // --- AudioBackend ---------------------------------------------------------------------------
    [[nodiscard]] CyResult find_cue(const char* name, CyAudioCue& out_cue) noexcept override;
    [[nodiscard]] CyResult play(const CyAudioPlay& play, CyAudioVoice& out_voice) noexcept override;
    [[nodiscard]] CyResult stop(CyAudioVoice voice, f32 fade_out_seconds) noexcept override;
    [[nodiscard]] bool playing(CyAudioVoice voice) const noexcept override;
    [[nodiscard]] CyResult find_bus(const char* name, CyAudioBus& out_bus) noexcept override;
    [[nodiscard]] CyResult set_bus_volume(CyAudioBus bus, f32 volume,
                                          f32 fade_seconds) noexcept override;
    [[nodiscard]] CyResult find_track(const char* name, CyAudioTrack& out_track) noexcept override;
    [[nodiscard]] CyResult stream_play(const CyAudioStreamPlay& play,
                                       CyAudioStream& out_stream) noexcept override;
    [[nodiscard]] CyResult stream_stop(CyAudioStream stream,
                                       f32 fade_out_seconds) noexcept override;
    [[nodiscard]] CyResult stream_seek(CyAudioStream stream, f64 seconds) noexcept override;
    [[nodiscard]] CyResult stream_set_volume(CyAudioStream stream, f32 volume,
                                             f32 fade_seconds) noexcept override;
    [[nodiscard]] CyResult stream_state(CyAudioStream stream,
                                        CyAudioStreamState& out_state) noexcept override;

private:
    struct Cue {
        Name name;
        audio::ClipHandle clip;
        CueDefaults authored;
    };

    /// A linear ramp from `from` to `to` over `seconds`.
    struct Ramp {
        f32 from = 0.0F;
        f32 to = 0.0F;
        f32 seconds = 0.0F;
        f32 elapsed = 0.0F;

        [[nodiscard]] bool active() const noexcept { return seconds > 0.0F; }
        [[nodiscard]] bool done() const noexcept { return elapsed >= seconds; }
        /// Advance by `delta` and return the value now.
        f32 advance(f32 delta) noexcept;
    };

    /// A voice with something left to do each frame: a fade in or out, or an entity to follow.
    struct Voice {
        audio::VoiceHandle handle;
        ecs::Entity attached;
        Vec3 offset{0.0F, 0.0F, 0.0F};
        f32 volume = 1.0F;  ///< the gain it is at now, which a fade-out starts from
        Ramp fade;
        bool stopping = false;
    };

    struct BusFade {
        audio::BusHandle bus;
        Ramp ramp;
    };

    /// A bus `set_bus_volume` moved, and where it was.
    struct MovedBus {
        audio::BusHandle bus;
        f32 volume = 1.0F;
    };

    [[nodiscard]] audio::BusHandle find_bus(Name name) const noexcept;
    [[nodiscard]] CyResult choose_bus(const CyAudioPlay& play, const CueDefaults& authored,
                                      audio::BusHandle& out) const noexcept;
    [[nodiscard]] CyResult remember(audio::BusHandle bus, f32 volume) noexcept;
    void forget_finished() noexcept;
    [[nodiscard]] Voice* tracked(audio::VoiceHandle handle) noexcept;
    [[nodiscard]] CyResult describe(const CyAudioPlay& play,
                                    audio::VoiceDescription& out) const noexcept;
    [[nodiscard]] CyResult attachment_position(ecs::Entity entity, Vec3 offset,
                                               Vec3& out_position) const noexcept;
    [[nodiscard]] CyResult track(const CyAudioPlay& play, audio::VoiceHandle handle,
                                 f32 volume) noexcept;
    /// One tracked voice's frame. False when the voice is finished and should be forgotten.
    [[nodiscard]] bool advance_voice(Voice& voice, f32 delta_seconds) noexcept;
    void advance_buses(f32 delta_seconds) noexcept;

    [[nodiscard]] Name track_name(CyAudioTrack track) const noexcept;

    audio::AudioServer& server_;
    scene::SceneTree* tree_;
    audio::StreamPlayer* streams_ = nullptr;
    audio::BusHandle cue_bus_;
    audio::BusHandle track_bus_;
    Array<Name> tracks_;
    Array<Cue> cues_;
    Array<Voice> voices_;
    /// Every voice `play` started, until `update` finds it finished.
    Array<audio::VoiceHandle> started_;
    Array<BusFade> bus_fades_;
    Array<MovedBus> moved_buses_;
};

/// Bind `adapter` as `host`'s audio backend (`host.game.audio`), or unbind with null. The one place
/// an embedder wires the audio service; the adapter must outlive the binding.
void bind(cy::abi::Host& host, AudioAdapter* adapter) noexcept;

}  // namespace cy::game_backend
