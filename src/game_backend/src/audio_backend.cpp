// SPDX-License-Identifier: MIT
// The `audio` adapter: `cy::abi::game::AudioBackend` over `cy::audio::AudioServer`.
// `add-swift-game-api`.
//
// OWNER: implementer C. See openspec/changes/add-swift-game-api/design.md and the adapter's header.
//
// The thunks have already checked the phase, the pointers and that every number is finite and not
// negative, and have dropped the writes of a resimulated tick. What is left here is the domain:
// which names exist, which handles are still alive, and turning the ABI's "zero means as authored"
// into the server's own defaults.
//
// VOICE EXHAUSTION IS NOT AN ERROR (cy_abi.h, `audio_play`). When the server has no free voice slot
// the request is answered OK with a null voice, which `audio_voice_playing` reports as not playing
// — the same answer a voice that lost the mixer's priority contest gets.

#include <cy/game_backend/audio_backend.h>

#include <cy/abi/errors.h>
#include <cy/abi/game/audio.h>
#include <cy/core/math/transform.h>
#include <cy/scene/node.h>
#include <cy/scene/tree.h>

namespace cy::game_backend {
namespace {

[[nodiscard]] audio::ClipHandle clip_of(CyAudioCue cue) noexcept {
    return audio::ClipHandle::from_bits(cue);
}
[[nodiscard]] audio::BusHandle bus_of(CyAudioBus bus) noexcept {
    return audio::BusHandle::from_bits(bus);
}
[[nodiscard]] audio::VoiceHandle voice_of(CyAudioVoice voice) noexcept {
    return audio::VoiceHandle::from_bits(voice);
}

/// The ABI's "zero means as authored" for a gain or a rate.
[[nodiscard]] f32 or_one(f32 value) noexcept {
    return value == 0.0F ? 1.0F : value;
}

}  // namespace

f32 AudioAdapter::Ramp::advance(f32 delta) noexcept {
    elapsed += delta;
    const f32 t = (seconds <= 0.0F || elapsed >= seconds) ? 1.0F : elapsed / seconds;
    return from + ((to - from) * t);
}

AudioAdapter::AudioAdapter(audio::AudioServer& server, Allocator& allocator,
                           scene::SceneTree* tree) noexcept
    : server_(server),
      tree_(tree),
      tracks_(allocator),
      cues_(allocator),
      voices_(allocator),
      started_(allocator),
      bus_fades_(allocator),
      moved_buses_(allocator) {}

Status AudioAdapter::add_cue(Name name, audio::ClipHandle clip,
                             const CueDefaults& authored) noexcept {
    if (name.is_empty() || server_.clip(clip) == nullptr) {
        return fail(ErrorCode::InvalidArgument, "a cue needs a name and a clip the server holds");
    }
    for (Cue& cue : cues_) {
        if (cue.name == name) {
            cue.clip = clip;
            cue.authored = authored;
            return ok();
        }
    }
    return cues_.push_back(Cue{name, clip, authored});
}

// --- Names ---------------------------------------------------------------------------------------

CyResult AudioAdapter::find_cue(const char* name, CyAudioCue& out_cue) noexcept {
    const Name wanted = Name::find(name);
    for (const Cue& cue : cues_) {
        if (!wanted.is_empty() && cue.name == wanted && server_.clip(cue.clip) != nullptr) {
            out_cue = cue.clip.bits();
            return CY_RESULT_OK;
        }
    }
    return abi::report(CY_RESULT_NOT_FOUND, "audio_find_cue: no cue of that name");
}

audio::BusHandle AudioAdapter::find_bus(Name name) const noexcept {
    const audio::BusGraph& buses = server_.buses();
    for (u32 index = 0; !name.is_empty() && index < buses.size(); ++index) {
        const audio::BusHandle handle = buses.handle_at(index);
        const audio::BusDescription* description = buses.description(handle);
        if (description != nullptr && description->name == name) {
            return handle;
        }
    }
    return {};
}

CyResult AudioAdapter::find_bus(const char* name, CyAudioBus& out_bus) noexcept {
    const audio::BusHandle found = find_bus(Name::find(name));
    if (found.is_null()) {
        return abi::report(CY_RESULT_NOT_FOUND, "audio_find_bus: no bus of that name");
    }
    out_bus = found.bits();
    return CY_RESULT_OK;
}

// --- Playing -------------------------------------------------------------------------------------

CyResult AudioAdapter::attachment_position(ecs::Entity entity, Vec3 offset,
                                           Vec3& out_position) const noexcept {
    if (tree_ == nullptr) {
        return abi::report(CY_RESULT_UNAVAILABLE,
                           "audio_play: this audio backend has no scene to attach a voice to");
    }
    const scene::Node node = tree_->node(entity);
    if (!node.valid()) {
        return abi::report(CY_RESULT_NOT_FOUND, "audio_play: the entity to attach to is not alive");
    }
    out_position = node.world_transform().transform_point(offset);
    return CY_RESULT_OK;
}

/// The request's bus, then the cue's own, then the host's; none is the master.
CyResult AudioAdapter::choose_bus(const CyAudioPlay& play, const CueDefaults& authored,
                                  audio::BusHandle& out) const noexcept {
    if (play.bus != 0) {
        out = bus_of(play.bus);
        return server_.buses().alive(out)
                   ? CY_RESULT_OK
                   : abi::report(CY_RESULT_NOT_FOUND, "audio_play: the bus is stale");
    }
    if (!authored.bus.is_empty()) {
        out = find_bus(authored.bus);
        return !out.is_null()
                   ? CY_RESULT_OK
                   : abi::report(CY_RESULT_NOT_FOUND, "audio_play: the cue's bus is not mixed");
    }
    if (server_.buses().alive(cue_bus_)) {
        out = cue_bus_;
    }
    return CY_RESULT_OK;
}

CyResult AudioAdapter::describe(const CyAudioPlay& play,
                                audio::VoiceDescription& out) const noexcept {
    out.clip = clip_of(play.cue);
    if (server_.clip(out.clip) == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "audio_play: the cue is null or stale");
    }
    CueDefaults authored;
    for (const Cue& cue : cues_) {
        if (cue.clip == out.clip) {
            authored = cue.authored;
            break;
        }
    }
    if (const CyResult routed = choose_bus(play, authored, out.bus); routed != CY_RESULT_OK) {
        return routed;
    }
    out.volume = play.volume == 0.0F ? authored.volume : play.volume;
    out.pitch = play.pitch == 0.0F ? authored.pitch : play.pitch;
    out.volume_variation = authored.volume_variation;
    out.pitch_variation = authored.pitch_variation;
    out.looping = authored.looping || (play.flags & CY_AUDIO_PLAY_LOOP) != 0U;
    const Vec3 position{play.position[0], play.position[1], play.position[2]};
    out.position = position;
    out.spatialised = (play.flags & (CY_AUDIO_PLAY_SPATIAL | CY_AUDIO_PLAY_ATTACH)) != 0U;
    if ((play.flags & CY_AUDIO_PLAY_ATTACH) != 0U) {
        return attachment_position(abi::from_abi(play.attach_to), position, out.position);
    }
    return CY_RESULT_OK;
}

CyResult AudioAdapter::play(const CyAudioPlay& play, CyAudioVoice& out_voice) noexcept {
    audio::VoiceDescription description;
    if (const CyResult described = describe(play, description); described != CY_RESULT_OK) {
        return described;
    }
    const f32 volume = description.volume;
    if (play.fade_in_seconds > 0.0F) {
        description.volume = 0.0F;
    }
    const Expected<audio::VoiceHandle, Error> started = server_.play(description);
    if (!started) {
        if (started.error().code == ErrorCode::OutOfRange) {
            out_voice = 0;  // exhausted: not an error, see the file comment
            return CY_RESULT_OK;
        }
        return abi::report(started.error());
    }
    CyResult tracked_ok = track(play, *started, volume);
    if (const Status kept = started_.push_back(*started); !kept) {
        tracked_ok = abi::report(kept.error());
    }
    if (tracked_ok != CY_RESULT_OK) {
        (void)server_.stop(*started);
        return tracked_ok;
    }
    out_voice = started->bits();
    return CY_RESULT_OK;
}

CyResult AudioAdapter::track(const CyAudioPlay& play, audio::VoiceHandle handle,
                             f32 volume) noexcept {
    const bool attached = (play.flags & CY_AUDIO_PLAY_ATTACH) != 0U;
    if (!attached && play.fade_in_seconds <= 0.0F) {
        return CY_RESULT_OK;
    }
    Voice voice;
    voice.handle = handle;
    voice.volume = volume;
    if (attached) {
        voice.attached = abi::from_abi(play.attach_to);
        voice.offset = Vec3{play.position[0], play.position[1], play.position[2]};
    }
    if (play.fade_in_seconds > 0.0F) {
        voice.volume = 0.0F;
        voice.fade = Ramp{0.0F, volume, play.fade_in_seconds, 0.0F};
    }
    if (const Status pushed = voices_.push_back(voice); !pushed) {
        return abi::report(pushed.error());
    }
    return CY_RESULT_OK;
}

AudioAdapter::Voice* AudioAdapter::tracked(audio::VoiceHandle handle) noexcept {
    for (Voice& voice : voices_) {
        if (voice.handle == handle) {
            return &voice;
        }
    }
    return nullptr;
}

CyResult AudioAdapter::stop(CyAudioVoice voice, f32 fade_out_seconds) noexcept {
    const audio::VoiceHandle handle = voice_of(voice);
    if (!server_.playing(handle)) {
        return CY_RESULT_OK;  // ended, stale or null: stopping is idempotent
    }
    if (fade_out_seconds <= 0.0F) {
        (void)server_.stop(handle);
        return CY_RESULT_OK;
    }
    Voice* existing = tracked(handle);
    if (existing == nullptr) {
        Voice fresh;
        fresh.handle = handle;
        if (const Status pushed = voices_.push_back(fresh); !pushed) {
            return abi::report(pushed.error());
        }
        existing = &voices_.back();
    }
    existing->stopping = true;
    existing->fade = Ramp{existing->volume, 0.0F, fade_out_seconds, 0.0F};
    return CY_RESULT_OK;
}

void AudioAdapter::stop_all() noexcept {
    for (const audio::VoiceHandle voice : started_) {
        if (server_.playing(voice)) {
            (void)server_.stop(voice);
        }
    }
    started_.clear();
    voices_.clear();
    bus_fades_.clear();
    for (const MovedBus& moved : moved_buses_) {
        (void)server_.buses().set_volume(moved.bus, moved.volume);
    }
    moved_buses_.clear();
}

void AudioAdapter::pause_all(bool paused) noexcept {
    for (const audio::VoiceHandle voice : started_) {
        if (server_.playing(voice)) {
            (void)(paused ? server_.pause(voice) : server_.resume(voice));
        }
    }
}

void AudioAdapter::forget_bus_volumes() noexcept {
    bus_fades_.clear();
    moved_buses_.clear();
}

void AudioAdapter::forget_finished() noexcept {
    usize kept = 0;
    for (const audio::VoiceHandle voice : started_) {
        if (server_.playing(voice)) {
            started_[kept++] = voice;
        }
    }
    while (started_.size() > kept) {
        started_.pop_back();
    }
}

CyResult AudioAdapter::remember(audio::BusHandle bus, f32 volume) noexcept {
    for (const MovedBus& moved : moved_buses_) {
        if (moved.bus == bus) {
            return CY_RESULT_OK;
        }
    }
    const Status kept = moved_buses_.push_back(MovedBus{bus, volume});
    return kept ? CY_RESULT_OK : abi::report(kept.error());
}

bool AudioAdapter::playing(CyAudioVoice voice) const noexcept {
    return server_.playing(voice_of(voice));
}

CyResult AudioAdapter::set_bus_volume(CyAudioBus bus, f32 volume, f32 fade_seconds) noexcept {
    const audio::BusHandle handle = bus_of(bus);
    const audio::BusDescription* description = server_.buses().description(handle);
    if (description == nullptr) {
        return abi::report(CY_RESULT_NOT_FOUND, "audio_set_bus_volume: the bus is null or stale");
    }
    if (const CyResult kept = remember(handle, description->volume); kept != CY_RESULT_OK) {
        return kept;
    }
    // A new request replaces any ramp already running on the bus.
    for (usize index = 0; index < bus_fades_.size(); ++index) {
        if (bus_fades_[index].bus == handle) {
            bus_fades_.erase(index);
            break;
        }
    }
    if (fade_seconds <= 0.0F) {
        const Status set = server_.buses().set_volume(handle, volume);
        return set ? CY_RESULT_OK : abi::report(set.error());
    }
    const Status pushed = bus_fades_.push_back(
        BusFade{handle, Ramp{description->volume, volume, fade_seconds, 0.0F}});
    return pushed ? CY_RESULT_OK : abi::report(pushed.error());
}

// --- The frame -----------------------------------------------------------------------------------

bool AudioAdapter::advance_voice(Voice& voice, f32 delta_seconds) noexcept {
    if (!server_.playing(voice.handle)) {
        return false;
    }
    if (voice.attached.valid() && tree_ != nullptr) {
        const scene::Node node = tree_->node(voice.attached);
        if (node.valid()) {
            const Vec3 position = node.world_transform().transform_point(voice.offset);
            (void)server_.set_position(voice.handle, position, Vec3{0.0F, 0.0F, 0.0F});
        } else {
            voice.attached = ecs::Entity();  // the entity died: the voice stays where it was
        }
    }
    if (voice.fade.active()) {
        voice.volume = voice.fade.advance(delta_seconds);
        (void)server_.set_volume(voice.handle, voice.volume);
        if (voice.fade.done()) {
            voice.fade = Ramp{};
            if (voice.stopping) {
                (void)server_.stop(voice.handle);
                return false;
            }
        }
    }
    return voice.attached.valid() || voice.fade.active();
}

void AudioAdapter::advance_buses(f32 delta_seconds) noexcept {
    usize kept = 0;
    for (const BusFade& current : bus_fades_) {
        BusFade fade = current;
        const f32 volume = fade.ramp.advance(delta_seconds);
        const bool alive = static_cast<bool>(server_.buses().set_volume(fade.bus, volume));
        if (alive && !fade.ramp.done()) {
            bus_fades_[kept++] = fade;
        }
    }
    while (bus_fades_.size() > kept) {
        bus_fades_.pop_back();
    }
}

void AudioAdapter::update(f32 delta_seconds) noexcept {
    forget_finished();
    advance_buses(delta_seconds);
    if (streams_ != nullptr) {
        streams_->pump();
    }
    // Compacted in place, in order, so the voices are always visited in the order they started.
    usize kept = 0;
    for (const Voice& current : voices_) {
        Voice voice = current;
        if (advance_voice(voice, delta_seconds)) {
            voices_[kept++] = voice;
        }
    }
    while (voices_.size() > kept) {
        voices_.pop_back();
    }
}

// --- Streams (ABI 1.18) --------------------------------------------------------------------------

namespace {

[[nodiscard]] audio::StreamId stream_of(CyAudioStream stream) noexcept {
    return audio::StreamId{stream};
}

[[nodiscard]] CyResult no_player() noexcept {
    return abi::report(CY_RESULT_UNAVAILABLE, "no stream player is bound to the audio adapter");
}

}  // namespace

Status AudioAdapter::add_track(Name name, const audio::TrackSource& track) noexcept {
    if (name.is_empty() || streams_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "a track needs a name and a bound stream player");
    }
    if (Status added = streams_->add_track(name, track); !added) {
        return added;
    }
    for (const Name& known : tracks_) {
        if (known == name) {
            return ok();
        }
    }
    return tracks_.push_back(name);
}

Name AudioAdapter::track_name(CyAudioTrack track) const noexcept {
    return (track == 0 || track > tracks_.size()) ? Name() : tracks_[track - 1];
}

CyResult AudioAdapter::find_track(const char* name, CyAudioTrack& out_track) noexcept {
    if (streams_ == nullptr) {
        return no_player();
    }
    const Name wanted = Name::find(name);
    for (usize index = 0; index < tracks_.size(); ++index) {
        if (!wanted.is_empty() && tracks_[index] == wanted) {
            out_track = index + 1;
            return CY_RESULT_OK;
        }
    }
    return abi::report(CY_RESULT_NOT_FOUND, "audio_find_track: no track of that name");
}

CyResult AudioAdapter::stream_play(const CyAudioStreamPlay& play,
                                   CyAudioStream& out_stream) noexcept {
    if (streams_ == nullptr) {
        return no_player();
    }
    const Name name = track_name(play.track);
    if (name.is_empty()) {
        return abi::report(CY_RESULT_NOT_FOUND, "audio_stream_play: no such track");
    }
    audio::StreamPlayOptions options;
    options.bus = bus_of(play.bus);
    if (play.bus == 0 && server_.buses().alive(track_bus_)) {
        options.bus = track_bus_;
    }
    options.volume = or_one(play.volume);
    options.fade_in_seconds = play.fade_seconds;
    options.start_seconds = play.start_seconds;
    options.normalise = (play.flags & CY_AUDIO_STREAM_RAW_LEVEL) == 0U;
    const Expected<audio::StreamId, Error> started =
        (play.crossfade_from != 0)
            ? streams_->crossfade(stream_of(play.crossfade_from), name, play.fade_seconds, options)
            : streams_->play(name, options);
    if (!started) {
        return abi::report(started.error());
    }
    out_stream = started->value;
    return CY_RESULT_OK;
}

CyResult AudioAdapter::stream_stop(CyAudioStream stream, f32 fade_out_seconds) noexcept {
    if (streams_ == nullptr) {
        return no_player();
    }
    const Status stopped = streams_->stop(stream_of(stream), fade_out_seconds);
    return stopped ? CY_RESULT_OK : abi::report(stopped.error());
}

CyResult AudioAdapter::stream_seek(CyAudioStream stream, f64 seconds) noexcept {
    if (streams_ == nullptr) {
        return no_player();
    }
    const Status sought = streams_->seek(stream_of(stream), seconds);
    return sought ? CY_RESULT_OK : abi::report(sought.error());
}

CyResult AudioAdapter::stream_set_volume(CyAudioStream stream, f32 volume,
                                         f32 fade_seconds) noexcept {
    if (streams_ == nullptr) {
        return no_player();
    }
    const Status set = streams_->set_volume(stream_of(stream), volume, fade_seconds);
    return set ? CY_RESULT_OK : abi::report(set.error());
}

CyResult AudioAdapter::stream_state(CyAudioStream stream, CyAudioStreamState& out_state) noexcept {
    if (streams_ == nullptr) {
        return no_player();
    }
    const audio::StreamReport report = streams_->report(stream_of(stream));
    if (!report.live) {
        return abi::report(CY_RESULT_NOT_FOUND, "audio_stream_state: the stream has ended");
    }
    const audio::TrackSource* track = streams_->track(report.track);
    out_state.flags = streams_->playing(stream_of(stream)) ? CY_AUDIO_STREAM_PLAYING : 0U;
    if (track != nullptr && track->header.looping) {
        out_state.flags |= CY_AUDIO_STREAM_LOOPING;
    }
    out_state.position_seconds = report.position_seconds;
    out_state.duration_seconds = (track != nullptr) ? track->header.seconds() : 0.0;
    out_state.gain = report.gain;
    out_state.underruns = report.underruns;
    return CY_RESULT_OK;
}

void bind(cy::abi::Host& host, AudioAdapter* adapter) noexcept {
    host.game.audio = adapter;
}

}  // namespace cy::game_backend
