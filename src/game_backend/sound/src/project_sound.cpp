// SPDX-License-Identifier: MIT
#include <cy/core/math/quat.h>
#include <cy/game_backend/project_sound.h>
#include <cy/scene/serialization/worldfile.h>

#include <algorithm>
#include <filesystem>
#include <utility>

namespace cy::game_backend {
namespace {

namespace ser = scene::serialization;

/// Buses a host adds beside the mixer's: a player's music and effects volumes.
constexpr u32 kHostBuses = 2;
/// Longer than any device's buffer.
constexpr f32 kRetiredSeconds = 1.0F;

constexpr const char* kNotInitialized = "the project's audio server is not initialized";

}  // namespace

ProjectSound::ProjectSound(Allocator& allocator, audio::AudioBackend* device) noexcept
    : device_(device), server_(allocator), adapter_(server_, allocator) {}

ProjectSound::~ProjectSound() {
    server_.shutdown();
}

Status ProjectSound::initialize() noexcept {
    if (initialized_) {
        return ok();
    }
    audio::AudioBackendConfig backend;
    backend.requested.sample_rate = kSampleRate;
    backend.requested.layout = audio::ChannelLayout::Stereo;
    backend.requested.buffer_frames = kBlockFrames;
    if (device_ == nullptr) {
        null_device_ = std::make_unique<audio::NullAudioBackend>();
        device_ = null_device_.get();
    }
    if (Status ready = device_->initialize(backend); !ready) {
        return ready;
    }
    audio::AudioServerConfig config;
    config.requested = backend.requested;
    config.block_frames = kBlockFrames;
    config.voice_capacity = 64;
    // Every cue replaced at once: the old clips are held until their voices are done.
    config.clip_capacity = kMaxCues * 2;
    config.bus_capacity = kMaxBuses + kHostBuses;
    if (Status configured = server_.configure(config); !configured) {
        return configured;
    }
    if (Status started = server_.initialize_with(*device_); !started) {
        return started;
    }
    const Expected<audio::ListenerHandle, Error> listener =
        server_.create_listener(audio::Listener{});
    if (!listener) {
        return make_unexpected(listener.error());
    }
    listener_ = *listener;
    // Appended rather than brace-assigned: GCC 13 reports a one-element initializer list copied
    // into a vector as an out-of-bounds memmove (-Warray-bounds) under optimisation plus TSan.
    bus_names_.clear();
    bus_names_.emplace_back("Master");
    bus_handles_.clear();
    bus_handles_.push_back(server_.buses().master());
    initialized_ = true;
    return ok();
}

audio::BusHandle ProjectSound::bus(std::string_view name) const noexcept {
    for (usize index = 0; index < bus_names_.size(); ++index) {
        if (bus_names_[index] == name) {
            return bus_handles_[index];
        }
    }
    return audio::BusHandle{};
}

Status ProjectSound::apply_mixer(std::string_view text) noexcept {
    const Expected<Mixer, Error> mixer = parse_mixer(text);
    if (!mixer) {
        return make_unexpected(mixer.error());
    }
    return apply_mixer(*mixer);
}

Status ProjectSound::apply_project_mixer() noexcept {
    std::error_code error;
    if (project_.empty() ||
        !std::filesystem::is_regular_file(std::filesystem::path(project_) / kProjectMixer, error)) {
        return ok();
    }
    const Expected<std::string, Error> text = read_sound_file(project_, kProjectMixer);
    if (!text) {
        return make_unexpected(text.error());
    }
    return apply_mixer(std::string_view(*text));
}

Status ProjectSound::apply_mixer(const Mixer& mixer) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::Unavailable, kNotInitialized);
    }
    return reconcile(mixer);
}

/// Every existing bus is first routed straight to Master with no sends, which is acyclic, so the
/// final routes can be set one at a time without an intermediate cycle the graph would refuse: any
/// cycle among a subset of the final edges would be a cycle in the final graph, which the parser
/// already refused.
Status ProjectSound::reconcile(const Mixer& mixer) noexcept {
    audio::BusGraph& graph = server_.buses();
    for (usize index = 1; index < bus_handles_.size(); ++index) {
        const audio::BusHandle handle = bus_handles_[index];
        (void)graph.set_output(handle, graph.master());
        while (!graph.sends(handle).empty()) {
            (void)graph.remove_send(handle, graph.sends(handle)[0].target);
        }
    }
    std::vector<std::string> names;
    names.emplace_back("Master");
    std::vector<audio::BusHandle> handles;
    handles.push_back(graph.master());
    for (usize index = 1; index < bus_names_.size(); ++index) {
        if (std::ranges::find(mixer.buses, bus_names_[index], &MixerBus::name) ==
            mixer.buses.end()) {
            (void)graph.destroy(bus_handles_[index]);
            continue;
        }
        names.push_back(bus_names_[index]);
        handles.push_back(bus_handles_[index]);
    }
    for (const MixerBus& bus : mixer.buses) {
        if (std::ranges::find(names, bus.name) != names.end()) {
            continue;
        }
        audio::BusDescription description;
        description.name = Name::intern(bus.name);
        description.output = graph.master();
        const Expected<audio::BusHandle, Error> created = graph.create(description);
        if (!created) {
            return make_unexpected(created.error());
        }
        names.push_back(bus.name);
        handles.push_back(*created);
    }
    bus_names_ = std::move(names);
    bus_handles_ = std::move(handles);
    for (const MixerBus& bus : mixer.buses) {
        if (Status configured = configure_bus(bus); !configured) {
            return configured;
        }
    }
    settle(play_voices_);
    settle_others();
    adapter_.forget_bus_volumes();
    return graph.compile();
}

Status ProjectSound::configure_bus(const MixerBus& bus) noexcept {
    audio::BusGraph& graph = server_.buses();
    const audio::BusHandle handle = this->bus(bus.name);
    if (Status set = graph.set_volume(handle, bus.volume); !set) {
        return set;
    }
    if (Status set = graph.set_mute(handle, bus.mute); !set) {
        return set;
    }
    if (Status set = graph.set_solo(handle, bus.solo); !set) {
        return set;
    }
    if (Status set = graph.set_bypass(handle, bus.bypass); !set) {
        return set;
    }
    if (!bus.output.empty()) {
        if (Status routed = graph.set_output(handle, this->bus(bus.output)); !routed) {
            return routed;
        }
    }
    for (const MixerSend& send : bus.sends) {
        if (Status sent = graph.add_send(handle, this->bus(send.target), send.level); !sent) {
            return sent;
        }
    }
    return add_effects(handle, bus);
}

Status ProjectSound::add_effects(audio::BusHandle handle, const MixerBus& bus) noexcept {
    audio::BusGraph& graph = server_.buses();
    if (Status cleared = graph.clear_effects(handle); !cleared) {
        return cleared;
    }
    for (const MixerEffect& effect : bus.effects) {
        audio::BusEffect engine;
        engine.kind = effect.kind;
        engine.parameter_a = effect.parameter_a;
        engine.parameter_b = effect.parameter_b;
        engine.bypass = effect.bypass;
        if (Status added = graph.add_effect(handle, engine); !added) {
            return added;
        }
    }
    return ok();
}

void ProjectSound::settle(std::vector<ActiveVoice>& voices) noexcept {
    std::erase_if(voices, [this](const ActiveVoice& active) {
        if (!server_.playing(active.voice)) {
            return true;
        }
        if (server_.buses().alive(active.bus)) {
            return false;
        }
        (void)server_.stop(active.voice);
        return true;
    });
}

// --- Cues ----------------------------------------------------------------------------------------

Status ProjectSound::name_cue(const LoadedCue& cue) noexcept {
    CueDefaults authored;
    authored.bus = Name::intern(cue.cue.bus);
    authored.volume = cue.cue.volume;
    authored.pitch = cue.cue.pitch;
    authored.volume_variation = cue.cue.volume_variation;
    authored.pitch_variation = cue.cue.pitch_variation;
    authored.looping = cue.cue.looping;
    return adapter_.add_cue(Name::intern(sound_stem(cue.name)), cue.clip, authored);
}

Status ProjectSound::load_cue(std::string_view name, std::string_view text) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::Unavailable, kNotInitialized);
    }
    if (!inside_project(name)) {
        return fail(ErrorCode::InvalidArgument, "audio cue: the name is a project path");
    }
    const Expected<Cue, Error> cue = parse_cue(text);
    if (!cue) {
        return make_unexpected(cue.error());
    }
    const auto existing = std::ranges::find_if(
        cues_, [name](const std::unique_ptr<LoadedCue>& each) { return each->name == name; });
    if (existing == cues_.end() && cues_.size() >= kMaxCues) {
        return fail(ErrorCode::OutOfRange, "audio cue: at most 256 cues are loaded");
    }
    auto loaded = std::make_unique<LoadedCue>();
    loaded->name = std::string(name);
    loaded->cue = *cue;
    u32 channels = 1;
    if (Status rendered = render_clip(project_, loaded->cue, loaded->samples, channels);
        !rendered) {
        return rendered;
    }
    audio::ClipDescription clip;
    clip.name = Name::intern(name);
    clip.samples = loaded->samples.data();
    clip.channels = channels;
    clip.frame_count = static_cast<u32>(loaded->samples.size() / channels);
    clip.sample_rate = kSampleRate;
    const Expected<audio::ClipHandle, Error> created = server_.create_clip(clip);
    if (!created) {
        return make_unexpected(created.error());
    }
    loaded->clip = *created;
    if (Status named = name_cue(*loaded); !named) {
        server_.destroy_clip(*created);
        return named;
    }
    if (existing == cues_.end()) {
        cues_.push_back(std::move(loaded));
        return ok();
    }
    stop_others();
    server_.destroy_clip((*existing)->clip);
    retired_.push_back({std::exchange(*existing, std::move(loaded))});
    return ok();
}

void ProjectSound::drop_retired(f32 delta_seconds) noexcept {
    for (Retired& each : retired_) {
        each.seconds += delta_seconds;
    }
    std::erase_if(retired_, [](const Retired& each) { return each.seconds > kRetiredSeconds; });
}

const ProjectSound::LoadedCue* ProjectSound::find_cue(std::string_view name) const noexcept {
    for (const std::unique_ptr<LoadedCue>& cue : cues_) {
        if (cue->name == name) {
            return cue.get();
        }
    }
    return nullptr;
}

Status ProjectSound::load_cue_file(std::string_view reference) noexcept {
    const Expected<std::string, Error> text = read_sound_file(project_, reference);
    if (!text) {
        return make_unexpected(text.error());
    }
    if (Status loaded = load_cue(reference, *text); !loaded) {
        return loaded;
    }
    return bus(find_cue(reference)->cue.bus).is_null()
               ? fail(ErrorCode::InvalidArgument, "audio cue: its bus is not in the mixer")
               : ok();
}

// --- Voices --------------------------------------------------------------------------------------

Expected<ProjectSound::ActiveVoice, Error> ProjectSound::start_voice(
    const LoadedCue& cue, const SoundPlacement& placement, bool looping) noexcept {
    audio::VoiceDescription voice;
    voice.clip = cue.clip;
    voice.bus = bus(cue.cue.bus);
    if (voice.bus.is_null()) {
        return fail(ErrorCode::InvalidArgument, "audio cue: its bus is not in the mixer");
    }
    voice.volume = cue.cue.volume;
    voice.pitch = cue.cue.pitch;
    voice.volume_variation = cue.cue.volume_variation;
    voice.pitch_variation = cue.cue.pitch_variation;
    voice.looping = looping;
    voice.spatialised = placement.spatial;
    voice.position = placement.position;
    voice.attenuation.model = placement.model;
    voice.attenuation.reference_distance = placement.min_distance;
    voice.attenuation.max_distance = placement.max_distance;
    voice.minimum_tier = audio::SimulationTier::Spatialised;
    const Expected<audio::VoiceHandle, Error> started = server_.play(voice);
    if (!started) {
        return make_unexpected(started.error());
    }
    return ActiveVoice{*started, voice.bus};
}

void ProjectSound::set_listener(Vec3 position, Vec3 forward) noexcept {
    if (!initialized_) {
        return;
    }
    audio::Listener listener;
    listener.transform.translation = position;
    if (length(forward) > 1e-6F) {
        listener.transform.rotation = Quat::look_rotation(normalize(forward));
    }
    (void)server_.set_listener(listener_, listener);
}

// --- Play ----------------------------------------------------------------------------------------

Status ProjectSound::load_play(const std::vector<std::string>& cues, scene::SceneTree* tree,
                               std::string& refused) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::Unavailable, kNotInitialized);
    }
    stop_play();
    stop_others();
    refused = kProjectMixer;
    if (Status mixed = apply_project_mixer(); !mixed) {
        return mixed;
    }
    // A cue whose file is gone is no longer a name a behaviour can play.
    std::erase_if(cues_, [&](std::unique_ptr<LoadedCue>& each) {
        if (std::ranges::find(cues, each->name) != cues.end()) {
            return false;
        }
        server_.destroy_clip(each->clip);
        retired_.push_back({std::move(each)});
        return true;
    });
    Status result = ok();
    for (const std::string& cue : cues) {
        if (Status loaded = load_cue_file(cue); !loaded && result) {
            refused = cue;
            result = loaded;
        }
    }
    adapter_.bind_tree(tree);
    if (result) {
        refused.clear();
    }
    return result;
}

Status ProjectSound::start_source(const EmitterMarker& source) noexcept {
    if (find_cue(source.cue) == nullptr) {
        if (Status loaded = load_cue_file(source.cue); !loaded) {
            return loaded;
        }
    }
    const LoadedCue& cue = *find_cue(source.cue);
    const Expected<ActiveVoice, Error> voice = start_voice(cue,
                                                           {.spatial = true,
                                                            .position = source.position,
                                                            .min_distance = source.min_distance,
                                                            .max_distance = source.max_distance,
                                                            .model = source.model},
                                                           cue.cue.looping);
    if (!voice) {
        return make_unexpected(voice.error());
    }
    play_voices_.push_back(*voice);
    return ok();
}

Status ProjectSound::start_play(const ser::World& world, std::string& refused) noexcept {
    if (!initialized_) {
        return fail(ErrorCode::Unavailable, kNotInitialized);
    }
    const Expected<std::vector<EmitterMarker>, Error> sources = read_emitters(world, &refused);
    if (!sources) {
        return make_unexpected(sources.error());
    }
    for (const EmitterMarker& source : *sources) {
        if (!source.enabled || !source.autoplay) {
            continue;
        }
        if (Status started = start_source(source); !started) {
            refused = source.name;
            stop_play();
            return started;
        }
    }
    play_active_ = true;
    return ok();
}

void ProjectSound::stop_play() noexcept {
    for (const ActiveVoice& active : play_voices_) {
        (void)server_.stop(active.voice);
    }
    play_voices_.clear();
    adapter_.stop_all();
    adapter_.bind_tree(nullptr);
    play_active_ = false;
}

void ProjectSound::pause_play(bool paused) noexcept {
    for (const ActiveVoice& active : play_voices_) {
        (void)(paused ? server_.pause(active.voice) : server_.resume(active.voice));
    }
    adapter_.pause_all(paused);
}

void ProjectSound::pump(f32 delta_seconds) noexcept {
    if (!initialized_ || !(delta_seconds >= 0.0F)) {
        return;
    }
    drop_retired(delta_seconds);
    adapter_.update(delta_seconds);
    server_.update(delta_seconds);
    settle(play_voices_);
    settle_others();
    if (null_device_ == nullptr) {
        return;
    }
    // Driven: pull the frame's worth of samples, carrying the remainder so a 60 Hz frame does not
    // round 800 frames down to three blocks forever.
    pending_seconds_ += delta_seconds;
    auto frames = static_cast<u32>(pending_seconds_ * static_cast<f32>(kSampleRate));
    frames -= frames % kBlockFrames;
    pending_seconds_ -= static_cast<f32>(frames) / static_cast<f32>(kSampleRate);
    if (frames == 0) {
        return;
    }
    mix_scratch_.resize(static_cast<usize>(frames) * 2U);
    (void)null_device_->advance(mix_scratch_.data(), frames);
    server_.update(0.0F);
    settle(play_voices_);
    settle_others();
}

}  // namespace cy::game_backend
