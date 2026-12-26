// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_PRESENCE_COOK_H
#define CY_SAMPLE_AUTHORED_WORLD_PRESENCE_COOK_H
// A world's effects, compiled for the game that will simulate them, and its project's baked rigs,
// played once so that a game is never given one it cannot.

#include <cy/core/base/expected.h>
#include <cy/scene/serialization/worldfile.h>

#include <string>
#include <vector>

namespace sample::authored {

/// What a rig is played from, by path below the project.
struct CookedRigs {
    cy::u32 count = 0;
    std::vector<std::string> files;
};

struct StoredEffect {
    /// Below the project.
    std::string path;
    std::string bytes;
};

/// Every rig of the project when the world has behaviours, which attach them by name. On a refusal
/// `detail` names the rig, or the object that cannot be drawn with one.
[[nodiscard]] cy::Status check_rigs(const std::string& project,
                                    const cy::scene::serialization::World& world, CookedRigs& out,
                                    std::string& detail);

/// Each distinct effect the world's objects play. On a refusal `detail` names the object and the
/// effect.
[[nodiscard]] cy::Status compile_effects(const std::string& project,
                                         const cy::scene::serialization::World& world,
                                         std::vector<StoredEffect>& out, std::string& detail);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_PRESENCE_COOK_H
