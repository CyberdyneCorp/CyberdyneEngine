// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_COOK_H
#define CY_SAMPLE_AUTHORED_WORLD_COOK_H
// The cook: what the editor's `world.ground.export` wrote, evaluated once by the services the
// editor evaluates it with, and stored with every file the world is drawn from (world_package.h).

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/editor/terrain_service.h>

#include <string>
#include <string_view>
#include <vector>

#include "world_navigation.h"

namespace sample::authored {

/// What `world.ground.export` wrote: the world's text and path, and the requests that evaluate its
/// ground and its plants. The views are into `bytes`.
struct ExportedWorld {
    cy::Array<cy::u8> bytes;
    std::string_view world;
    std::string_view ground;
    std::string_view foliage;
    std::string_view heightmap;
    std::string_view path;

    explicit ExportedWorld(cy::Allocator& allocator) noexcept : bytes(allocator) {}
};

[[nodiscard]] cy::Status read_export(const std::string& path, ExportedWorld& out) noexcept;

/// The ground as the editor evaluates it.
[[nodiscard]] cy::Status evaluate_ground(const ExportedWorld& source,
                                         cy::editor::TerrainPreview& out) noexcept;

struct CookRequest {
    /// The export, `<project>/.cy/cooked/worlds/<world>.cyground`.
    std::string source;
    /// The project the world was authored in.
    std::string project;
    /// The directory `content/` is in.
    std::string engine;
    /// The cooked plants, `vegetation.cyplants`.
    std::string plants;
    /// The directory to write, which must not hold anything.
    std::string out;
    /// Store the ground's images as the blocks a device samples. Without it they are stored small
    /// and uncompressed, which any device draws: quick to cook, and only good for a look.
    bool compress_ground = true;
    /// Where the ground's records are kept from one cook to the next; empty keeps none. See
    /// ground_cook.h.
    std::string kept_ground;
};

struct CookReport {
    cy::u32 plants = 0;
    cy::u32 grass_patches = 0;
    cy::u32 species = 0;
    cy::u32 files = 0;
    cy::u64 package_bytes = 0;
    cy::f64 place_ms = 0.0;
    /// Distinct material graphs whose shaders were stored.
    cy::u32 graphs_compiled = 0;
    /// Baked rigs carried, and distinct effects compiled.
    cy::u32 rigs = 0;
    cy::u32 effects = 0;
    /// Cooked materials and textures read, each once however many objects show it.
    cy::u32 surfaces_read = 0;
    /// The cook was refused because the world needs a shader compiler and this build has none.
    /// Nothing was written.
    bool needs_compiler = false;
    /// `describe_placements` of what the editor's evaluation placed, before it was stored.
    std::string placements;
};

/// On a refusal `detail` names the object or the file.
[[nodiscard]] cy::Status cook_world(const CookRequest& request, CookReport& report,
                                    std::string& detail);

/// `bake_navigation` of an exported world. It is exported before it is baked, and again once the
/// bake is recorded in it.
[[nodiscard]] cy::Status bake_world_navigation(const std::string& export_file,
                                               const std::string& project,
                                               std::vector<NavigationBake>& out,
                                               std::string& detail);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_COOK_H
