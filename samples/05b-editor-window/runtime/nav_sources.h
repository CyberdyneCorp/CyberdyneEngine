// SPDX-License-Identifier: MIT
#pragma once
// What a navigation bake of an authored world is made from: its surfaces and areas, the triangles
// of the meshes a surface overlaps, the terrain as sculpted and the trunks of the trees painted on
// it. The editor bakes from it, and the
// cook that packages the world gathers it again, so a bake made from anything else is known to be
// stale. The components are read by `cy/game_backend/authored_navigation.h`.

#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/shapes.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/editor/foliage_service.h>
#include <cy/editor/navigation_service.h>
#include <cy/editor/terrain_service.h>
#include <cy/game_backend/trunk_colliders.h>
#include <cy/scene/serialization/worldfile.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace cy::sample::editor_window {

/// Whether what is drawn at `row` belongs in the baked mesh. What is disabled, itself or by
/// something above it, does not: a house that is only a pattern for a game to copy is in nobody's
/// way. Nor does what a blocking `NavObstacle` stands for, on it or above it: a game marks that on
/// the mesh while it is there, and a hole baked under it would stay when it had gone.
[[nodiscard]] bool stays_in_the_mesh(const scene::serialization::World& world, u32 row) noexcept;

class NavigationAuthor;
struct AuthoredMesh;

/// The terrain as it is now: as it was evaluated, and what it was evaluated from.
struct NavigationGround {
    /// Null, or without a snapshot, until the terrain has been evaluated.
    const editor::TerrainPreview* terrain = nullptr;
    /// The painted plants and their trunks. Null until they have grown.
    const editor::FoliagePreview* foliage = nullptr;
    const game_backend::TrunkStand* trunks = nullptr;
};

class NavigationSources {
public:
    /// `project` is where mesh references resolve.
    NavigationSources(Allocator& allocator, std::string project) noexcept;
    ~NavigationSources();
    NavigationSources(const NavigationSources&) = delete;
    NavigationSources& operator=(const NavigationSources&) = delete;
    NavigationSources(NavigationSources&&) = delete;
    NavigationSources& operator=(NavigationSources&&) = delete;

    /// A `MeshRenderer` gives its triangles to every navigation world with an including surface
    /// that overlaps the mesh's world bounds, unless it or what it is below is a body the solver
    /// moves or is posed by a skeleton, and the terrain likewise. A trunk that reaches into such a
    /// surface is a pillar to go round. A world whose terrain is not there yet, or whose painted
    /// plants are not, is refused: the mesh would have no floor, or lead through its trees.
    /// `NavSourceBuffers::authored` is a digest of the records all of it came from (nav_author.h),
    /// which is what the bake is known by.
    [[nodiscard]] Status gather(const scene::serialization::World& authored,
                                const NavigationGround& ground, u32 world,
                                editor::NavSourceBuffers& out) noexcept;

    /// The bounds of the mesh `reference` names, or null when it cannot be read.
    [[nodiscard]] const Aabb* mesh_bounds(const std::string& reference) noexcept;
    /// Mesh loads that failed, so a missing asset is reported rather than silently unwalkable.
    [[nodiscard]] u32 mesh_failures() const noexcept { return mesh_failures_; }

private:
    struct LoadedMesh;

    /// The import record that made the cooked mesh `reference`, or nothing when there is none.
    [[nodiscard]] std::string import_record(const std::string& reference);
    [[nodiscard]] Status load(const std::string& reference, LoadedMesh& out) noexcept;
    /// The mesh a reference names, loaded once. Null when it cannot be read.
    [[nodiscard]] const LoadedMesh* mesh(const std::string& reference) noexcept;
    /// Whether what is at `row` is, or is carried by, something the solver moves or a model posed
    /// by a skeleton. That one is somebody, who walks away from where the author put them with all
    /// they have on.
    [[nodiscard]] bool goes_about(const scene::serialization::World& authored, u32 row) noexcept;
    [[nodiscard]] Status gather_node(const scene::serialization::World& authored, usize row,
                                     const Mat4& matrix, const NavigationGround& ground,
                                     NavigationAuthor& author,
                                     editor::NavSourceBuffers& out) noexcept;

    Allocator* allocator_;
    std::string project_;
    std::map<std::string, std::unique_ptr<LoadedMesh>> meshes_;
    struct ImportRecord {
        std::string path;
        std::string text;
    };
    std::vector<ImportRecord> imports_;
    u32 mesh_failures_ = 0;
};

}  // namespace cy::sample::editor_window
