// SPDX-License-Identifier: MIT
#pragma once
// The navigation a world authors, read by the names the editor's `navigation.*` commands write, and
// the mesh it recorded a bake of. The editor's bake, its Play mode, a package's cook and the
// packaged game all read it here, so none of them can read a field another does not.
//
//   NavigationWorld  world (int), agent_radius, agent_height, max_slope, step_height, cell_size,
//                    cell_height, tile_size (float), layers, tags (int), backend (int: 1 engine,
//                    2 recast), overlay (int: NavDebugFlags bits), bake_identity,
//                    source_fingerprint (int: the u64 bit pattern, or decimal/0x text)
//   NavMeshSurface   world (int), bounds.min, bounds.max (vec3, node-local), exclude (bool)
//   NavArea          world (int), bounds.min, bounds.max (vec3, node-local), area (int),
//                    cost (float)
//   NavObstacle      world (int), shape.offset (vec3), shape.radius, shape.height (float),
//                    shape.half_extents (vec3; a box when the radius is zero), area (int,
//                    default 63: carved out). The centre is the node's world translation plus the
//                    offset, so the transform gizmo moves an obstacle.
//   NavLink          world (int), from, to (vec3, node-local), cost (float), area (int),
//                    bidirectional (bool), requires_capabilities (int), action (text)
//
// A missing field takes the engine default.

#include <cy/core/base/expected.h>
#include <cy/core/math/matrix.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/navigation/bake.h>
#include <cy/navigation/bake_codec.h>
#include <cy/navigation/navmesh.h>
#include <cy/scene/serialization/component_reader.h>
#include <cy/scene/serialization/worldfile.h>

#include <optional>
#include <string>

namespace cy::game_backend {

/// One `NavigationWorld` as the document records it.
struct NavigationWorldRecord {
    u32 world = 0;
    navigation::NavBakeSettings settings;
    u32 overlay = 0;
    /// The bake the editor accepted, or zero before the first.
    u64 bake_identity = 0;
    u64 source_fingerprint = 0;
};

/// What a node gives navigation world `world`.
template <class Value>
struct NavigationPart {
    u32 world = 0;
    Value value;
};

/// Every `NavigationWorld` of `world`, in node order. A world id declared twice keeps the first.
[[nodiscard]] Status read_navigation_worlds(const scene::serialization::World& world,
                                            Array<NavigationWorldRecord>& out) noexcept;

/// The matrix each node stands by, by its row.
[[nodiscard]] Status node_matrices(const scene::serialization::World& world,
                                   Array<Mat4>& out) noexcept;

/// The box a surface's or an area's component states, in its node's own space.
[[nodiscard]] Aabb navigation_box(const scene::serialization::ComponentReader& reader) noexcept;

/// What `node`, standing by `matrix`, authors, or nothing. A node that is not live authors nothing.
[[nodiscard]] std::optional<NavigationPart<navigation::NavSurfaceVolume>> navigation_surface(
    const scene::serialization::World& world, const scene::serialization::WorldNode& node,
    const Mat4& matrix) noexcept;
[[nodiscard]] std::optional<NavigationPart<navigation::NavAreaVolume>> navigation_area(
    const scene::serialization::World& world, const scene::serialization::WorldNode& node,
    const Mat4& matrix) noexcept;
[[nodiscard]] std::optional<NavigationPart<navigation::NavObstacleShape>> navigation_obstacle(
    const scene::serialization::World& world, const scene::serialization::WorldNode& node,
    const Mat4& matrix) noexcept;
[[nodiscard]] std::optional<NavigationPart<navigation::NavLink>> navigation_link(
    const scene::serialization::World& world, const scene::serialization::WorldNode& node,
    const Mat4& matrix);

/// Appends every part navigation world `id` has of one kind, in node order: `read` is one of the
/// four functions above.
template <class Value, class Read>
[[nodiscard]] Status gather_navigation(const scene::serialization::World& world, u32 id, Read read,
                                       Array<Value>& out) noexcept {
    Array<Mat4> matrices(out.allocator());
    if (Status placed = node_matrices(world, matrices); !placed) {
        return placed;
    }
    for (usize row = 0; row < matrices.size(); ++row) {
        const auto part = read(world, world.nodes()[row], matrices[row]);
        if (!part || part->world != id) {
            continue;
        }
        if (Status pushed = out.push_back(part->value); !pushed) {
            return pushed;
        }
    }
    return ok();
}

/// Where the bake `identity` is, below a project or a package's copy of one.
[[nodiscard]] std::string navigation_sidecar(u64 identity);

/// The bake `record` names, below `directory`: read, checked against its own digests and against
/// what the world recorded. A refusal's `problem` names the navigation world, the file and what is
/// wrong with it, for a person. A world never baked is refused too.
[[nodiscard]] Expected<navigation::NavBakeAsset, Error> read_navigation_bake(
    Allocator& allocator, const std::string& directory, const NavigationWorldRecord& record,
    std::string& problem);

}  // namespace cy::game_backend
