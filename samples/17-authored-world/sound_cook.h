// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_SOUND_COOK_H
#define CY_SAMPLE_AUTHORED_SOUND_COOK_H
// Which of a project's sound files a packaged world needs, each checked by the code that plays it.

#include <cy/core/base/expected.h>

#include <string>
#include <vector>

namespace cy::scene::serialization {
class World;
}  // namespace cy::scene::serialization

namespace sample::authored {

/// The mixer, the cues and the clips `world` can play, by path below `project`, in order: what its
/// sources name, and every cue of the project when the world runs behaviours, which play them by
/// name. Empty for a world with neither. A file that is missing or that a game cannot play is
/// refused, and `detail` names the object that plays it, or the file where only a behaviour could.
[[nodiscard]] cy::Status sounds_of(const cy::scene::serialization::World& world,
                                   const std::string& project, std::vector<std::string>& out,
                                   std::string& detail);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_SOUND_COOK_H
