// SPDX-License-Identifier: MIT
#include "nav_sources.h"

#include <cy/game_backend/authored_navigation.h>
#include <cy/game_backend/painted_strokes.h>
#include <cy/import/mesh.h>
#include <cy/scene/serialization/component_reader.h>

#include <algorithm>
#include <cstdio>
#include <limits>
#include <utility>

#include "authored_components.h"

namespace cy::sample::editor_window {
namespace {

namespace nav = navigation;

[[nodiscard]] bool overlaps_including(Span<const nav::NavSurfaceVolume> surfaces,
                                      const Aabb& bounds) noexcept {
    return std::ranges::any_of(surfaces, [&](const nav::NavSurfaceVolume& surface) {
        return !surface.exclude && surface.bounds.intersects(bounds);
    });
}

/// Appends triangles, each corner put through `place`, to the source buffers.
template <class Place>
[[nodiscard]] Status append_triangles(Span<const Vec3> positions, Span<const u32> indices,
                                      Place place, editor::NavSourceBuffers& out) noexcept {
    const usize base = out.vertices.size();
    if (base + positions.size() > std::numeric_limits<u32>::max()) {
        return fail(ErrorCode::OutOfRange, "navigation sources exceed 2^32 vertices");
    }
    for (const Vec3 position : positions) {
        if (Status pushed = out.vertices.push_back(place(position)); !pushed) {
            return pushed;
        }
    }
    for (const u32 index : indices) {
        if (Status pushed = out.indices.push_back(static_cast<u32>(base) + index); !pushed) {
            return pushed;
        }
    }
    return ok();
}

[[nodiscard]] bool has_terrain(const ser::World& world, const ser::WorldNode& node) noexcept {
    return node.live && ComponentReader(world, node, "TerrainAuthoring").present();
}

/// What the solver moves is not ground: a crate or a gate would leave its hole, or its top, in the
/// mesh after it had gone.
[[nodiscard]] bool is_moved_by_the_solver(const ser::World& world,
                                          const ser::WorldNode& node) noexcept {
    return ComponentReader(world, node, "RigidBody").present() ||
           ComponentReader(world, node, "KinematicBody").present();
}

/// Every trunk that reaches into an including surface. The others are left out, so that a tree
/// painted elsewhere does not make a bake stale.
[[nodiscard]] Status append_trunks(const game_backend::TrunkStand& stand, Vec3 origin,
                                   editor::NavSourceBuffers& out) noexcept {
    for (const game_backend::TrunkSegment& each : stand.segments) {
        const nav::NavPillar pillar{each.foot + origin, each.top + origin, each.radius};
        const Vec3 round{each.radius, each.radius, each.radius};
        const Aabb bounds = merge(Aabb::from_min_max(pillar.foot - round, pillar.foot + round),
                                  Aabb::from_min_max(pillar.top - round, pillar.top + round));
        if (!overlaps_including(out.surfaces.span(), bounds)) {
            continue;
        }
        if (Status pushed = out.pillars.push_back(pillar); !pushed) {
            return pushed;
        }
    }
    return ok();
}

/// The terrain stands where its node does and is turned by nothing, as it is drawn and as it is
/// solid in Play.
[[nodiscard]] Status append_terrain(const ser::World& world, const ser::WorldNode& node,
                                    const NavigationGround& ground,
                                    editor::NavSourceBuffers& out) noexcept {
    if (ground.surface == nullptr) {
        return fail(ErrorCode::Unavailable,
                    "the terrain is not built yet; bake again when it is drawn");
    }
    if (ground.trunks == nullptr && game_backend::paints_plants(world)) {
        return fail(ErrorCode::Unavailable,
                    "the painted plants have not grown yet; bake again when they are drawn");
    }
    Transform placed;
    (void)ser::transform_of(world, node, placed);
    const Vec3 origin = placed.translation;
    if (ground.trunks != nullptr) {
        if (Status stood = append_trunks(*ground.trunks, origin, out); !stood) {
            return stood;
        }
    }
    Aabb bounds;
    for (const Vec3 position : ground.surface->positions) {
        bounds = merge(bounds, Aabb::from_point(position + origin));
    }
    if (!overlaps_including(out.surfaces.span(), bounds)) {
        return ok();
    }
    return append_triangles(
        ground.surface->positions.span(), ground.surface->indices.span(),
        [origin](Vec3 position) { return position + origin; }, out);
}

}  // namespace

struct NavigationSources::LoadedMesh {
    import::MeshData data;
    Aabb bounds;
};

NavigationSources::NavigationSources(Allocator& allocator, std::string project) noexcept
    : allocator_(&allocator), project_(std::move(project)) {}

NavigationSources::~NavigationSources() = default;

const NavigationSources::LoadedMesh* NavigationSources::mesh(
    const std::string& reference) noexcept {
    const auto found = meshes_.find(reference);
    if (found != meshes_.end()) {
        return found->second.get();
    }
    auto loaded = std::make_unique<LoadedMesh>();
    if (Status read = read_mesh_reference(project_, reference, *allocator_, loaded->data); !read) {
        mesh_failures_ += 1;
        std::fprintf(stderr, "navigation source mesh '%s': %s\n", reference.c_str(),
                     read.error().message);
        return nullptr;
    }
    loaded->bounds = loaded->data.bounds();
    return meshes_.emplace(reference, std::move(loaded)).first->second.get();
}

const Aabb* NavigationSources::mesh_bounds(const std::string& reference) noexcept {
    const LoadedMesh* loaded = mesh(reference);
    return loaded == nullptr ? nullptr : &loaded->bounds;
}

Status NavigationSources::gather(const ser::World& authored, const NavigationGround& ground,
                                 u32 world, editor::NavSourceBuffers& out) noexcept {
    Status read = game_backend::gather_navigation(authored, world, game_backend::navigation_surface,
                                                  out.surfaces);
    read = read ? game_backend::gather_navigation(authored, world, game_backend::navigation_area,
                                                  out.areas)
                : read;
    Array<Mat4> matrices(*allocator_);
    read = read ? game_backend::node_matrices(authored, matrices) : read;
    for (usize row = 0; read && row < matrices.size(); ++row) {
        read = gather_node(authored, authored.nodes()[row], matrices[row], ground, out);
    }
    return read;
}

Status NavigationSources::gather_node(const ser::World& authored, const ser::WorldNode& node,
                                      const Mat4& matrix, const NavigationGround& ground,
                                      editor::NavSourceBuffers& out) noexcept {
    if (has_terrain(authored, node)) {
        return append_terrain(authored, node, ground, out);
    }
    const std::string reference = ComponentReader(authored, node, "MeshRenderer").text("mesh");
    if (reference.empty() || !node.live || is_moved_by_the_solver(authored, node)) {
        return ok();
    }
    const LoadedMesh* loaded = mesh(reference);
    if (loaded == nullptr ||
        !overlaps_including(out.surfaces.span(), transformed(loaded->bounds, matrix))) {
        return ok();
    }
    return append_triangles(
        loaded->data.positions.span(), loaded->data.indices.span(),
        [&matrix](Vec3 position) { return transform_point(matrix, position); }, out);
}

}  // namespace cy::sample::editor_window
