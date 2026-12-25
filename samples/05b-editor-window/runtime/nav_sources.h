// SPDX-License-Identifier: MIT
#pragma once
// What a navigation bake of an authored world is made from: its surfaces and areas, the triangles
// of the meshes a surface overlaps, and the terrain as sculpted. The editor bakes from it, and the
// cook that packages the world gathers it again, so a bake made from anything else is known to be
// stale. The components are read by `cy/game_backend/authored_navigation.h`.

#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/shapes.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/editor/navigation_service.h>
#include <cy/scene/serialization/worldfile.h>
#include <cy/terrain/region.h>

#include <map>
#include <memory>
#include <string>

namespace cy::sample::editor_window {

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
    /// that overlaps the mesh's world bounds, unless its node is a body the solver moves, and the
    /// terrain `ground` likewise. A world with a terrain and no `ground` is refused: a mesh baked
    /// without it would have no floor.
    [[nodiscard]] Status gather(const scene::serialization::World& authored,
                                const terrain::RegionSnapshot* ground, u32 world,
                                editor::NavSourceBuffers& out) noexcept;

    /// The bounds of the mesh `reference` names, or null when it cannot be read.
    [[nodiscard]] const Aabb* mesh_bounds(const std::string& reference) noexcept;
    /// Mesh loads that failed, so a missing asset is reported rather than silently unwalkable.
    [[nodiscard]] u32 mesh_failures() const noexcept { return mesh_failures_; }

private:
    struct LoadedMesh;

    /// The mesh a reference names, loaded once. Null when it cannot be read.
    [[nodiscard]] const LoadedMesh* mesh(const std::string& reference) noexcept;
    [[nodiscard]] Status gather_node(const scene::serialization::World& authored,
                                     const scene::serialization::WorldNode& node,
                                     const Mat4& matrix, const terrain::RegionSnapshot* ground,
                                     editor::NavSourceBuffers& out) noexcept;

    Allocator* allocator_;
    std::string project_;
    std::map<std::string, std::unique_ptr<LoadedMesh>> meshes_;
    u32 mesh_failures_ = 0;
};

}  // namespace cy::sample::editor_window
