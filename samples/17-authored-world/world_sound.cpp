// SPDX-License-Identifier: MIT
#include "world_sound.h"

#include <cstdio>
#include <string_view>
#include <vector>

namespace sample::authored {

using cy::Status;
using cy::game_backend::ProjectSound;

Status WorldSound::open() {
    sound_ = std::make_unique<ProjectSound>(*allocator_, device_);
    Status ready = sound_->initialize();
    if (!ready && device_ != nullptr) {
        std::fprintf(stderr, "world sound: no output (%s); the game is silent\n",
                     ready.error().message);
        sound_ = std::make_unique<ProjectSound>(*allocator_);
        ready = sound_->initialize();
    }
    return ready;
}

Status WorldSound::load(const std::string& directory, cy::scene::SceneTree* tree,
                        std::string& detail) {
    detail = "the world's sound";
    if (!sound_) {
        if (Status opened = open(); !opened) {
            sound_.reset();
            return opened;
        }
    }
    // The package's own list: a file that was not cooked is not one the game plays.
    const std::string within = std::string(kProjectName) + "/";
    std::vector<std::string> cues;
    for (const std::string& file : world_->files) {
        if (file.starts_with(within) && file.ends_with(".cycue")) {
            cues.push_back(file.substr(within.size()));
        }
    }
    sound_->set_project(directory + "/" + kProjectName);
    paused_ = false;
    return sound_->load_play(cues, tree, detail);
}

Status WorldSound::start(std::string& detail) {
    std::string refused;
    Status started = sound_->start_play(world_->world, refused);
    if (!started) {
        detail = "'" + refused + "'";
    }
    return started;
}

void WorldSound::stop() noexcept {
    if (sound_) {
        sound_->stop_play();
    }
}

void WorldSound::frame(cy::f32 seconds, bool paused, cy::Vec3 ear, cy::Vec3 forward) noexcept {
    if (!sound_) {
        return;
    }
    if (paused != paused_) {
        sound_->pause_play(paused);
        paused_ = paused;
    }
    sound_->set_listener(ear, forward);
    sound_->pump(seconds);
}

}  // namespace sample::authored
