// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_SOUND_H
#define CY_SAMPLE_AUTHORED_WORLD_SOUND_H
// A packaged world's sound: the files its package lists, played by what the editor's Play mode
// plays them with (`cy::game_backend::ProjectSound`).

#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/game_backend/project_sound.h>
#include <cy/scene/tree.h>

#include <memory>
#include <string>

#include "world_package.h"

namespace sample::authored {

class WorldSound {
public:
    /// `device` is borrowed; null mixes silently, in step with `frame`.
    WorldSound(cy::Allocator& allocator, const AuthoredWorld& world,
               cy::audio::AudioBackend* device) noexcept
        : allocator_(&allocator), world_(&world), device_(device) {}

    /// Before the world's behaviours start: the mixer and every cue, and `tree` for the sounds that
    /// follow an entity. On a refusal `detail` names the file. A device that does not open is said
    /// and gone without.
    [[nodiscard]] cy::Status load(const std::string& directory, cy::scene::SceneTree* tree,
                                  std::string& detail);
    /// After they started: the world's own sources.
    [[nodiscard]] cy::Status start(std::string& detail);
    void stop() noexcept;

    /// Once a frame, heard from `ear`.
    void frame(cy::f32 seconds, bool paused, cy::Vec3 ear, cy::Vec3 forward) noexcept;

    /// Null until `load`.
    [[nodiscard]] cy::game_backend::ProjectSound* playing() noexcept { return sound_.get(); }

private:
    [[nodiscard]] cy::Status open();

    cy::Allocator* allocator_;
    const AuthoredWorld* world_;
    cy::audio::AudioBackend* device_;
    std::unique_ptr<cy::game_backend::ProjectSound> sound_;
    bool paused_ = false;
};

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_SOUND_H
