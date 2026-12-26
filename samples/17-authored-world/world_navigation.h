// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_NAVIGATION_H
#define CY_SAMPLE_AUTHORED_WORLD_NAVIGATION_H
// The navigation meshes the editor baked for a world, checked before a package carries them.

#include <cy/core/base/expected.h>
#include <cy/editor/foliage_service.h>
#include <cy/editor/terrain_service.h>
#include <cy/game_backend/trunk_colliders.h>
#include <cy/scene/serialization/worldfile.h>

#include <string>
#include <vector>

namespace sample::authored {

/// The baked meshes `world` records, by their paths below `project`. Each is read and checked, and
/// what it was baked from is gathered again from the project, its terrain and the `trunks` on it: a
/// mesh that is missing, damaged or older than the world is refused, and `detail` says which
/// navigation world's.
[[nodiscard]] cy::Status baked_navigation(const std::string& project,
                                          const cy::scene::serialization::World& world,
                                          const cy::editor::TerrainPreview& terrain,
                                          const cy::editor::FoliagePreview& foliage,
                                          const cy::game_backend::TrunkStand& trunks,
                                          std::vector<std::string>& out, std::string& detail);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_NAVIGATION_H
