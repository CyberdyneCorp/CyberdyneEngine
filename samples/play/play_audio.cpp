// SPDX-License-Identifier: MIT
// play_audio.cpp — see play_audio.h.

#include "play_audio.h"

#include <cy/game_backend/audio_backend.h>
#include <cy/servers/audio/server.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

#if defined(CY_PLAY_DEVICE_AUDIO)
#    include <cy/backends/audio/miniaudio_backend.h>
#endif

namespace cy::play {
namespace {

/// The most wall time one `pump` mixes on the null backend: a frame held for longer (a debugger,
/// a dragged window) is not caught up with a burst.
constexpr f64 kMostNullSeconds = 0.25;

[[nodiscard]] bool same_stream(const audio::AudioFormat& a, const audio::AudioFormat& b) noexcept {
    return a.sample_rate == b.sample_rate && a.channels() == b.channels();
}

/// The loudest sample of a buffer.
[[nodiscard]] f32 peak_of(const f32* frames, usize count) noexcept {
    f32 peak = 0.0F;
    for (usize index = 0; index < count; ++index) {
        peak = std::max(peak, std::fabs(frames[index]));
    }
    return peak;
}

}  // namespace

bool parse_audio_mode(std::string_view text, AudioMode& out) noexcept {
    for (const AudioMode mode : {AudioMode::Device, AudioMode::Simulated, AudioMode::Off}) {
        if (text == audio_mode_name(mode)) {
            out = mode;
            return true;
        }
    }
    return false;
}

const char* audio_mode_name(AudioMode mode) noexcept {
    switch (mode) {
        case AudioMode::Device:
            return "device";
        case AudioMode::Simulated:
            return "simulated";
        case AudioMode::Off:
            return "off";
    }
    return "off";
}

PlayAudio::PlayAudio(DeviceFactory factory) noexcept : factory_(std::move(factory)) {}

PlayAudio::~PlayAudio() {
    shutdown();
}

PlayAudio::DeviceFactory PlayAudio::platform_device(Allocator& allocator, bool simulated) {
#if defined(CY_PLAY_DEVICE_AUDIO)
    return [&allocator, simulated]() -> std::unique_ptr<audio::AudioBackend> {
        return std::make_unique<audio::MiniaudioBackend>(allocator,
                                                         audio::MiniaudioOptions{simulated});
    };
#else
    (void)allocator;
    (void)simulated;
    return {};
#endif
}

const char* PlayAudio::name() const noexcept {
    return active_->name();
}

std::unique_ptr<audio::AudioBackend> PlayAudio::open_device(
    const audio::AudioBackendConfig& requested) noexcept {
    if (!factory_) {
        return nullptr;
    }
    std::unique_ptr<audio::AudioBackend> device = factory_();
    const Status opened = device->initialize(requested);
    if (opened && (!initialized_ || same_stream(device->format(), format_))) {
        return device;
    }
    ++failed_opens_;
    std::fprintf(stderr, "play: audio: %s did not open (%s); the null backend mixes meanwhile\n",
                 device->name(),
                 opened ? "it came back at another rate or layout" : opened.error().message);
    device->shutdown();
    return nullptr;
}

Status PlayAudio::initialize(const audio::AudioBackendConfig& config) noexcept {
    if (initialized_) {
        return fail(ErrorCode::AlreadyExists, "the play audio is already initialized");
    }
    config_ = config;
    device_ = open_device(config);
    format_ = device_ ? device_->format() : config.requested;
    // The null backend stands in at the format the server will mix at, so either can sound it.
    audio::AudioBackendConfig null_config = config;
    null_config.requested = format_;
    if (Status ready = null_.initialize(null_config); !ready) {
        return ready;
    }
    active_ = device_ ? static_cast<audio::AudioBackend*>(device_.get()) : &null_;
    if (!device_) {
        schedule_retry();
    }
    initialized_ = true;
    return ok();
}

void PlayAudio::shutdown() noexcept {
    stop();
    if (device_) {
        device_->shutdown();
        device_.reset();
    }
    null_.shutdown();
    active_ = &null_;
    initialized_ = false;
}

Status PlayAudio::enumerate_outputs(Array<audio::AudioDeviceInfo>& out) noexcept {
    return active_->enumerate_outputs(out);
}

Status PlayAudio::select_output(Name device_id) noexcept {
    return active_->select_output(device_id);
}

Status PlayAudio::start(audio::AudioRenderFn render, void* user) noexcept {
    if (render == nullptr) {
        return fail(ErrorCode::InvalidArgument, "an audio backend needs a render callback");
    }
    render_ = render;
    render_user_ = user;
    wanted_ = true;
    return held_ ? ok() : start_active();
}

void PlayAudio::stop() noexcept {
    wanted_ = false;
    if (started_) {
        active_->stop();
        started_ = false;
    }
}

bool PlayAudio::running() const noexcept {
    return started_;
}

u64 PlayAudio::frames_played() const noexcept {
    return active_->frames_played();
}

u32 PlayAudio::output_latency_frames() const noexcept {
    return active_->output_latency_frames();
}

bool PlayAudio::is_null_backend() const noexcept {
    return active_ == &null_;
}

void PlayAudio::release() noexcept {
    held_ = false;
    if (wanted_ && !started_) {
        (void)start_active();
    }
}

Status PlayAudio::start_active() noexcept {
    if (on_device()) {
        if (Status started = device_->start(&PlayAudio::device_render, this); started) {
            started_ = true;
            return ok();
        }
        ++failed_opens_;
        fall_back();
        return ok();
    }
    if (Status started = null_.start(&PlayAudio::null_render, this); !started) {
        return started;
    }
    started_ = true;
    return ok();
}

void PlayAudio::fall_back() noexcept {
    if (device_) {
        device_->stop();
        device_->shutdown();
        device_.reset();
    }
    active_ = &null_;
    started_ = false;
    null_owed_ = 0.0;
    schedule_retry();
    if (wanted_) {
        (void)start_active();
    }
}

void PlayAudio::schedule_retry() noexcept {
    retry_in_ = retry_wait_;
}

void PlayAudio::retry() noexcept {
    audio::AudioBackendConfig requested = config_;
    requested.requested = format_;
    std::unique_ptr<audio::AudioBackend> device = open_device(requested);
    if (!device) {
        retry_wait_ = std::min(retry_wait_ * 2.0, kLongestRetrySeconds);
        schedule_retry();
        return;
    }
    null_.stop();
    started_ = false;
    device_ = std::move(device);
    active_ = device_.get();
    if (Status started = start_active(); started && on_device()) {
        ++recoveries_;
        retry_wait_ = kFirstRetrySeconds;
        std::fprintf(stderr, "play: audio: %s opened; the game is heard again\n", device_->name());
    }
}

void PlayAudio::mix_null(f64 seconds) noexcept {
    const u32 block = std::max(format_.buffer_frames, 1U);
    null_owed_ = std::min(null_owed_ + (std::max(seconds, 0.0) * format_.sample_rate),
                          kMostNullSeconds * format_.sample_rate);
    const auto frames = static_cast<u32>(std::floor(null_owed_ / block)) * block;
    if (frames == 0U) {
        return;
    }
    null_scratch_.resize(static_cast<usize>(frames) * format_.channels());
    const u32 mixed = null_.advance(null_scratch_.data(), frames);
    null_owed_ -= mixed;
}

void PlayAudio::pump(f64 seconds) noexcept {
    if (!started_) {
        return;
    }
    if (on_device() && !device_->running()) {
        ++losses_;
        std::fprintf(stderr,
                     "play: audio: %s stopped underneath the game; the null backend mixes "
                     "until a device opens\n",
                     device_->name());
        retry_wait_ = kFirstRetrySeconds;
        fall_back();
    }
    if (on_device()) {
        return;
    }
    mix_null(seconds);
    if (!factory_) {
        return;
    }
    retry_in_ -= seconds;
    if (retry_in_ <= 0.0) {
        retry();
    }
}

PlayAudioReport PlayAudio::report() const noexcept {
    PlayAudioReport report;
    report.backend = active_->name();
    report.device_frames = device_frames_.load(std::memory_order_relaxed);
    report.null_frames = null_frames_;
    report.device_peak = device_peak_.load(std::memory_order_relaxed);
    report.losses = losses_;
    report.recoveries = recoveries_;
    report.failed_opens = failed_opens_;
    return report;
}

void PlayAudio::device_render(f32* frames, u32 frame_count, u32 channels, void* user) noexcept {
    // THE DEVICE'S THREAD. The server's render, then two relaxed counters: nothing here allocates,
    // locks or touches a file.
    auto* self = static_cast<PlayAudio*>(user);
    self->render_(frames, frame_count, channels, self->render_user_);
    self->device_frames_.fetch_add(frame_count, std::memory_order_relaxed);
    const f32 peak = peak_of(frames, static_cast<usize>(frame_count) * channels);
    if (peak > self->device_peak_.load(std::memory_order_relaxed)) {
        self->device_peak_.store(peak, std::memory_order_relaxed);
    }
}

void PlayAudio::null_render(f32* frames, u32 frame_count, u32 channels, void* user) noexcept {
    auto* self = static_cast<PlayAudio*>(user);
    self->render_(frames, frame_count, channels, self->render_user_);
    self->null_frames_ += frame_count;
}

// --- PlayMix -------------------------------------------------------------------------------------

namespace {

[[nodiscard]] bool same_letters(std::string_view left, std::string_view right) noexcept {
    const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    return std::ranges::equal(left, right, {}, lower, lower);
}

/// In any case: a project's mixer says "Music" and "SFX".
[[nodiscard]] Expected<audio::BusHandle, Error> bus_named(audio::BusGraph& buses,
                                                          const char* name) noexcept {
    for (u32 index = 0; index < buses.size(); ++index) {
        const audio::BusHandle handle = buses.handle_at(index);
        const audio::BusDescription* description = buses.description(handle);
        if (description != nullptr && same_letters(description->name.text(), name)) {
            return handle;
        }
    }
    audio::BusDescription description;
    description.name = Name::intern(name);
    // A bus with no output is mixed and heard nowhere.
    description.output = buses.master();
    return buses.create(description);
}

}  // namespace

Status PlayMix::attach(audio::AudioServer& server, game_backend::AudioAdapter* adapter) noexcept {
    audio::BusGraph& buses = server.buses();
    const Expected<audio::BusHandle, Error> music = bus_named(buses, "music");
    if (!music) {
        return make_unexpected(music.error());
    }
    const Expected<audio::BusHandle, Error> sfx = bus_named(buses, "sfx");
    if (!sfx) {
        return make_unexpected(sfx.error());
    }
    if (Status compiled = buses.compile(); !compiled) {
        return compiled;
    }
    server_ = &server;
    music_ = *music;
    sfx_ = *sfx;
    master_level_ = buses.description(buses.master())->volume;
    music_level_ = buses.description(music_)->volume;
    sfx_level_ = buses.description(sfx_)->volume;
    if (adapter != nullptr) {
        adapter->set_default_buses(sfx_, music_);
    }
    return ok();
}

void PlayMix::apply(const PlayerSettings& settings) noexcept {
    if (server_ == nullptr) {
        return;
    }
    // Through the queue: a device's thread is reading these while it mixes.
    (void)server_->set_bus_volume(server_->buses().master(),
                                  master_level_ * settings.master_volume);
    (void)server_->set_bus_volume(music_, music_level_ * settings.music_volume);
    (void)server_->set_bus_volume(sfx_, sfx_level_ * settings.sfx_volume);
}

}  // namespace cy::play
