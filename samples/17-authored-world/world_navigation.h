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

/// What a bake of one navigation world leaves in its `NavigationWorld`.
struct NavigationBake {
    cy::u32 world = 0;
    cy::u64 identity = 0;
    cy::u64 fingerprint = 0;
    cy::u32 tiles = 0;
    /// The mesh, below the project.
    std::string sidecar;
};

/// Bakes every navigation world as the editor's `navigation.bake` does, and writes the meshes into
/// the project. The world's file is left as it is: whoever asked records what is in `out`.
[[nodiscard]] cy::Status bake_navigation(const std::string& project,
                                         const cy::scene::serialization::World& world,
                                         const cy::editor::TerrainPreview& terrain,
                                         const cy::editor::FoliagePreview& foliage,
                                         const cy::game_backend::TrunkStand& trunks,
                                         std::vector<NavigationBake>& out, std::string& detail);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_NAVIGATION_H
