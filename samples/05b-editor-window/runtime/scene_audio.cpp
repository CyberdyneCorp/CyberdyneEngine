// SPDX-License-Identifier: MIT
#include "scene_audio.h"

#include <cstdio>
#include <utility>

#if defined(CY_EDITOR_WINDOW_HAS_DEVICE_AUDIO)
#    include <cy/backends/audio/miniaudio_backend.h>
#endif

namespace cy::sample::editor_window {

SceneAudio::SceneAudio(Allocator& allocator, std::string project, std::string_view output) noexcept
    : allocator_(&allocator), project_(std::move(project)), output_(output) {}

SceneAudio::~SceneAudio() {
    // The server stops the device's callback before the device goes.
    authoring_.reset();
    device_.reset();
}

bool SceneAudio::open_device() noexcept {
#if defined(CY_EDITOR_WINDOW_HAS_DEVICE_AUDIO)
    if (output_ == "off") {
        return false;
    }
    device_ = std::make_unique<audio::MiniaudioBackend>(
        *allocator_, audio::MiniaudioOptions{output_ == "simulated"});
    authoring_ = std::make_unique<editor::AudioAuthoring>(*allocator_, device_.get());
    const Status opened = authoring_->initialize();
    if (opened) {
        return true;
    }
    std::fprintf(stderr,
                 "cy_editor_window_runtime: audio: the output device did not open (%s); "
                 "mixing on the null backend, silently\n",
                 opened.error().message);
    authoring_.reset();
    device_.reset();
#endif
    return false;
}

Status SceneAudio::initialize() noexcept {
    if (open_device()) {
        authoring_->set_project(project_);
        return authoring_->apply_project_mixer();
    }
    authoring_ = std::make_unique<editor::AudioAuthoring>(*allocator_);
    if (Status opened = authoring_->initialize(); !opened) {
        authoring_.reset();
        return opened;
    }
    authoring_->set_project(project_);
    return authoring_->apply_project_mixer();
}

editor::AudioAuthoring* SceneAudio::authoring() noexcept {
    return authoring_.get();
}

const char* SceneAudio::backend() const noexcept {
    return authoring_ ? authoring_->server().backend_name() : "none";
}

void SceneAudio::frame(f32 delta_seconds, const first_light::Camera& camera) noexcept {
    if (!authoring_) {
        return;
    }
    const Vec3 position{static_cast<f32>(camera.position[0]), static_cast<f32>(camera.position[1]),
                        static_cast<f32>(camera.position[2])};
    // A preview places its own listener at the editor camera; Play follows the frame's camera.
    if (authoring_->playing()) {
        authoring_->set_listener(position, camera.forward);
    }
    authoring_->pump(delta_seconds);
}

void SceneAudio::prepare_play(scene::SceneTree* tree) noexcept {
    if (!authoring_) {
        return;
    }
    std::string refused;
    if (Status loaded = authoring_->load_play(game_backend::project_cues(project_), tree, refused);
        !loaded) {
        std::fprintf(stderr, "cy_editor_window_runtime: audio: %s: %s\n", refused.c_str(),
                     loaded.error().message);
    }
}

Status SceneAudio::start_play(const scene::serialization::World& world) noexcept {
    if (!authoring_) {
        problem_ = "audio: this host has no audio server";
        return fail(ErrorCode::Unavailable, "audio: this host has no audio server");
    }
    std::string refused;
    Status started = authoring_->start_play(world, refused);
    problem_.clear();
    if (!started) {
        problem_.append("'").append(refused).append("': ").append(started.error().message);
    }
    return started;
}

void SceneAudio::pause_play(bool paused) noexcept {
    if (authoring_) {
        authoring_->pause_play(paused);
    }
}

void SceneAudio::stop_play() noexcept {
    if (authoring_) {
        authoring_->stop_play();
    }
}

u32 SceneAudio::play_voices() const noexcept {
    return authoring_ ? static_cast<u32>(authoring_->play_voices()) : 0U;
}

const std::vector<editor::EmitterMarker>& SceneAudio::markers(
    const scene::serialization::World& world) noexcept {
    Expected<std::vector<editor::EmitterMarker>, Error> read = editor::read_emitters(world);
    if (read) {
        markers_ = std::move(*read);
        warned_ = false;
    } else {
        markers_.clear();
        if (!warned_) {
            std::fprintf(stderr, "cy_editor_window_runtime: audio source: %s\n",
                         read.error().message);
            warned_ = true;
        }
    }
    return markers_;
}

}  // namespace cy::sample::editor_window
