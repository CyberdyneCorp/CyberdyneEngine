// SPDX-License-Identifier: MIT
#pragma once
// The hosted runtime's audio: one engine `AudioServer` for the mixer editor, cue preview and Play.
// Issue #29, and the open task #14 left in `editor-scene-lights-and-game-view` ("audio remains an
// open task").
//
// A DEVICE WHEN THERE IS ONE, AND IT SAYS WHICH. With `CY_AUDIO` the runtime opens the miniaudio
// output device, so a previewed cue is heard. Where no device opens — a CI runner, a machine with
// no sound server — it mixes on the null backend and prints that it did; the editor's audio panel
// shows the backend by name from every state reply, so the difference is never silent.

#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/editor/audio_authoring.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "scene.h"

namespace cy::sample::editor_window {

class SceneAudio {
public:
    /// `output` is `off` for the null backend, `simulated` for a device's thread with no sound card
    /// behind it, or anything else for the machine's output device.
    SceneAudio(Allocator& allocator, std::string project, std::string_view output = {}) noexcept;
    ~SceneAudio();
    SceneAudio(const SceneAudio&) = delete;
    SceneAudio& operator=(const SceneAudio&) = delete;
    SceneAudio(SceneAudio&&) = delete;
    SceneAudio& operator=(SceneAudio&&) = delete;

    /// Open a device where this build has one, else the null backend. Fails only when neither
    /// initialises, and then `authoring()` is null.
    [[nodiscard]] Status initialize() noexcept;

    /// The server the backend service answers `audio.*` from, or null when there is none.
    [[nodiscard]] editor::AudioAuthoring* authoring() noexcept;
    [[nodiscard]] const char* backend() const noexcept;

    /// Once per published frame: the listener follows the camera the frame was rendered from.
    void frame(f32 delta_seconds, const cy::sample::first_light::Camera& camera) noexcept;

    /// Play, before its behaviours start: the project's mixer and every cue it holds, for them to
    /// play. A cue that does not load is printed and left out. `tree` is where a sound attached to
    /// an entity follows it.
    void prepare_play(scene::SceneTree* tree) noexcept;
    /// Play: start the world's autoplay sources, hold every sound for Pause, stop it for Stop. On a
    /// refusal `problem` says which source and why.
    [[nodiscard]] Status start_play(const scene::serialization::World& world) noexcept;
    [[nodiscard]] const std::string& problem() const noexcept { return problem_; }
    void pause_play(bool paused) noexcept;
    void stop_play() noexcept;
    [[nodiscard]] u32 play_voices() const noexcept;

    /// The world's audio sources, for the emitter gizmos and for picking. Empty for a world whose
    /// sources do not read; the reason is printed once.
    [[nodiscard]] const std::vector<editor::EmitterMarker>& markers(
        const scene::serialization::World& world) noexcept;

private:
    [[nodiscard]] bool open_device() noexcept;

    Allocator* allocator_;
    std::string project_;
    std::string output_;
    std::unique_ptr<audio::AudioBackend> device_;
    std::unique_ptr<editor::AudioAuthoring> authoring_;
    std::vector<editor::EmitterMarker> markers_;
    std::string problem_;
    bool warned_ = false;
};

}  // namespace cy::sample::editor_window
