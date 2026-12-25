// SPDX-License-Identifier: MIT
#include <cy/game_backend/authored_navigation.h>

#include <cy/core/assets/file.h>
#include <cy/core/math/shapes.h>
#include <cy/scene/serialization/component_reader.h>

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <string_view>
#include <utility>

namespace cy::game_backend {
namespace {

namespace nav = navigation;
namespace ser = scene::serialization;
using ser::ComponentReader;

[[nodiscard]] nav::AreaType area_value(const ComponentReader& reader,
                                       nav::AreaType fallback) noexcept {
    const i64 area = reader.integer("area", fallback);
    return area >= 0 && std::cmp_less(area, nav::kAreaCount) ? static_cast<nav::AreaType>(area)
                                                             : fallback;
}

[[nodiscard]] nav::NavBakeSettings read_settings(const ComponentReader& reader) {
    nav::NavBakeSettings settings;
    settings.agent_radius = reader.real("agent_radius", settings.agent_radius);
    settings.agent_height = reader.real("agent_height", settings.agent_height);
    settings.max_slope_degrees = reader.real("max_slope", settings.max_slope_degrees);
    settings.step_height = reader.real("step_height", settings.step_height);
    settings.cell_size = reader.real("cell_size", settings.cell_size);
    settings.cell_height = reader.real("cell_height", settings.cell_height);
    settings.tile_size = reader.real("tile_size", settings.tile_size);
    if (reader.value("layers") != nullptr) {
        settings.layers = reader.word("layers");
    }
    if (reader.value("tags") != nullptr) {
        settings.tags = reader.word("tags");
    }
    const i64 backend = reader.integer("backend", static_cast<i64>(settings.backend));
    settings.backend = static_cast<nav::NavBuildBackend>(static_cast<u8>(backend & 0xFF));
    return settings;
}

[[nodiscard]] Aabb local_box(const ComponentReader& reader, const Mat4& matrix) noexcept {
    const Vec3 low = reader.vector("bounds.min", Vec3{-0.5F, -0.5F, -0.5F});
    const Vec3 high = reader.vector("bounds.max", Vec3{0.5F, 0.5F, 0.5F});
    return transformed(Aabb::from_min_max(low, high), matrix);
}

[[nodiscard]] Error refuse(std::string& problem, const NavigationWorldRecord& record,
                           const std::string& what, Error error) {
    problem = "navigation world " + std::to_string(record.world) + " " + what;
    return error;
}

}  // namespace

Status read_navigation_worlds(const ser::World& world, Array<NavigationWorldRecord>& out) noexcept {
    for (const ser::WorldNode& node : world.nodes()) {
        const ComponentReader reader(world, node, "NavigationWorld");
        if (!node.live || !reader.present()) {
            continue;
        }
        const u32 id = reader.world_id();
        const bool seen = std::ranges::any_of(
            out.span(), [id](const NavigationWorldRecord& record) { return record.world == id; });
        if (seen) {
            continue;
        }
        NavigationWorldRecord record;
        record.world = id;
        record.settings = read_settings(reader);
        record.overlay = static_cast<u32>(reader.integer("overlay", 0) & 0xFFFF'FFFF);
        record.bake_identity = reader.word("bake_identity");
        record.source_fingerprint = reader.word("source_fingerprint");
        if (Status pushed = out.push_back(record); !pushed) {
            return pushed;
        }
    }
    return ok();
}

Status node_matrices(const ser::World& world, Array<Mat4>& out) noexcept {
    const Span<const ser::WorldNode> nodes = world.nodes();
    if (Status sized = out.resize(nodes.size()); !sized) {
        return sized;
    }
    for (usize row = 0; row < nodes.size(); ++row) {
        Transform local;
        (void)ser::transform_of(world, nodes[row], local);
        out[row] = local.to_matrix();
        const u32 parent = nodes[row].parent;
        if (parent < row && nodes[parent].live) {
            out[row] = out[parent] * out[row];
        }
    }
    return ok();
}

std::optional<NavigationPart<nav::NavSurfaceVolume>> navigation_surface(
    const ser::World& world, const ser::WorldNode& node, const Mat4& matrix) noexcept {
    const ComponentReader reader(world, node, "NavMeshSurface");
    if (!node.live || !reader.present()) {
        return std::nullopt;
    }
    return NavigationPart<nav::NavSurfaceVolume>{
        reader.world_id(),
        {node.identity, local_box(reader, matrix), reader.flag("exclude", false)}};
}

std::optional<NavigationPart<nav::NavAreaVolume>> navigation_area(const ser::World& world,
                                                                  const ser::WorldNode& node,
                                                                  const Mat4& matrix) noexcept {
    const ComponentReader reader(world, node, "NavArea");
    if (!node.live || !reader.present()) {
        return std::nullopt;
    }
    return NavigationPart<nav::NavAreaVolume>{
        reader.world_id(),
        {node.identity, local_box(reader, matrix), area_value(reader, nav::kAreaGround),
         reader.real("cost", 1.0F)}};
}

std::optional<NavigationPart<nav::NavObstacleShape>> navigation_obstacle(
    const ser::World& world, const ser::WorldNode& node, const Mat4& matrix) noexcept {
    const ComponentReader reader(world, node, "NavObstacle");
    if (!node.live || !reader.present()) {
        return std::nullopt;
    }
    nav::NavObstacleShape shape;
    shape.centre = transform_point(matrix, Vec3{}) + reader.vector("shape.offset", Vec3{});
    shape.radius = reader.real("shape.radius", 0.0F);
    shape.height = reader.real("shape.height", 0.0F);
    const Vec3 half = reader.vector("shape.half_extents", Vec3{0.5F, 0.5F, 0.5F});
    shape.bounds = Aabb::from_center_extents(shape.centre, half);
    shape.area = area_value(reader, nav::kAreaNull);
    return NavigationPart<nav::NavObstacleShape>{reader.world_id(), shape};
}

std::optional<NavigationPart<nav::NavLink>> navigation_link(const ser::World& world,
                                                            const ser::WorldNode& node,
                                                            const Mat4& matrix) {
    const ComponentReader reader(world, node, "NavLink");
    if (!node.live || !reader.present()) {
        return std::nullopt;
    }
    nav::NavLink link;
    link.from = transform_point(matrix, reader.vector("from", Vec3{}));
    link.to = transform_point(matrix, reader.vector("to", Vec3{0.0F, 0.0F, 1.0F}));
    link.cost = reader.real("cost", 1.0F);
    link.area = area_value(reader, nav::kAreaGround);
    link.bidirectional = reader.flag("bidirectional", true);
    link.requires_capabilities = reader.word("requires_capabilities");
    const std::string action = reader.text("action");
    link.action = action.empty() ? Name{} : Name::intern(action);
    return NavigationPart<nav::NavLink>{reader.world_id(), link};
}

std::string navigation_sidecar(u64 identity) {
    char name[64] = {};
    (void)std::snprintf(name, sizeof(name), "navigation/%016" PRIx64 ".cynavmesh", identity);
    return name;
}

Expected<nav::NavBakeAsset, Error> read_navigation_bake(Allocator& allocator,
                                                        const std::string& directory,
                                                        const NavigationWorldRecord& record,
                                                        std::string& problem) {
    if (record.bake_identity == 0) {
        return make_unexpected(
            refuse(problem, record, "has never been baked; bake it in the editor",
                   {ErrorCode::NotFound, "a navigation world has no baked mesh"}));
    }
    const std::string file = navigation_sidecar(record.bake_identity);
    Array<u8> bytes(allocator);
    if (!assets::fs::read_whole((directory + "/" + file).c_str(), bytes)) {
        return make_unexpected(refuse(problem, record, "has no baked mesh: " + file + " is missing",
                                      {ErrorCode::NotFound, "a baked navigation mesh is missing"}));
    }
    Expected<nav::NavBakeAsset, Error> asset = nav::decode_nav_bake(allocator, bytes.span());
    if (!asset) {
        return make_unexpected(refuse(
            problem, record, "has a damaged baked mesh: " + file + ": " + asset.error().message,
            asset.error()));
    }
    if (asset->bake_identity != record.bake_identity ||
        asset->source_fingerprint != record.source_fingerprint) {
        return make_unexpected(refuse(
            problem, record, "has another bake's mesh in " + file,
            {ErrorCode::InvalidArgument, "a baked navigation mesh is not the recorded one"}));
    }
    return asset;
}

}  // namespace cy::game_backend
