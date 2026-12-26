// SPDX-License-Identifier: MIT
#include "nav_author.h"

#include <cy/game_backend/authored_navigation.h>
#include <cy/scene/serialization/component_reader.h>

#include <algorithm>
#include <cmath>
#include <ranges>

#include "../../plants/plant_look.h"

namespace cy::sample::editor_window {
namespace {

namespace ser = scene::serialization;
using foliage::PaintOp;

/// Metres, and far more than the gatherer's own rounding.
constexpr f64 kMargin = 0.1;

/// What a record is of, so that one kind cannot be read as another.
enum class Record : u8 { Surface = 1, Area, Mesh, Terrain, Trees, Stroke };

/// Exact, whatever the two are.
[[nodiscard]] f64 product(f32 a, f32 b) noexcept {
    return static_cast<f64>(a) * static_cast<f64>(b);
}

/// `a * b`, rounded alike everywhere.
[[nodiscard]] Quat turned(const Quat& a, const Quat& b) noexcept {
    return {static_cast<f32>(product(a.w, b.x) + product(a.x, b.w) + product(a.y, b.z) -
                             product(a.z, b.y)),
            static_cast<f32>(product(a.w, b.y) - product(a.x, b.z) + product(a.y, b.w) +
                             product(a.z, b.x)),
            static_cast<f32>(product(a.w, b.z) + product(a.x, b.y) - product(a.y, b.x) +
                             product(a.z, b.w)),
            static_cast<f32>(product(a.w, b.w) - product(a.x, b.x) - product(a.y, b.y) -
                             product(a.z, b.z))};
}

/// How far from its root, seen from above, a tree of `species` can have wood; nothing for a plant
/// that is walked through. A sine is less than its angle, and a degree is less than 1/57.
[[nodiscard]] f32 trunk_reach(const foliage::PaintSpecies& species, const std::string& plant) {
    f64 furthest = 0.0;
    for (const ::sample::plants::TrunkPoint& point : ::sample::plants::trunk_of(plant)) {
        const f64 upright = static_cast<f64>(std::abs(point.at.x)) +
                            static_cast<f64>(std::abs(point.at.z)) + static_cast<f64>(point.radius);
        const f64 lean = 2.0 * (product(point.at.y, species.max_lean_degrees) / 57.0);
        furthest = std::max(furthest, upright + lean);
    }
    return static_cast<f32>(furthest);
}

[[nodiscard]] bool has_trunk(const std::string& plant) {
    return !::sample::plants::trunk_of(plant).empty();
}

void add_species(const foliage::PaintSpecies& species, const std::string& plant,
                 navigation::SourceDigest& out) {
    out.text(plant);
    out.f32_value(species.spacing_metres);
    out.f32_value(species.scale_min);
    out.f32_value(species.scale_max);
    out.f32_value(species.max_lean_degrees);
    for (const ::sample::plants::TrunkPoint& point : ::sample::plants::trunk_of(plant)) {
        out.vec3(point.at);
        out.f32_value(point.radius);
    }
}

void add_stroke(const foliage::PaintStroke& stroke, const std::vector<foliage::PaintDab>& dabs,
                navigation::SourceDigest& out) {
    out.u8_value(static_cast<u8>(Record::Stroke));
    out.u8_value(static_cast<u8>(stroke.op));
    out.f32_value(stroke.radius);
    out.f32_value(stroke.falloff);
    out.f32_value(stroke.density);
    out.f32_value(stroke.limits.min_slope_degrees);
    out.f32_value(stroke.limits.max_slope_degrees);
    out.f32_value(stroke.limits.min_height);
    out.f32_value(stroke.limits.max_height);
    out.u64_value(dabs.size());
    for (const foliage::PaintDab& dab : dabs) {
        out.f32_value(dab.x);
        out.f32_value(dab.z);
        out.f32_value(dab.pressure);
    }
}

}  // namespace

NavigationAuthor::Placement NavigationAuthor::placement_of(const Transform& local,
                                                           const Placement* parent) {
    Placement out;
    navigation::SourceDigest authored;
    authored.u64_value(parent != nullptr ? parent->authored : 0);
    authored.vec3(local.translation);
    authored.vec3(local.scale);
    for (const f32 lane :
         {local.rotation.x, local.rotation.y, local.rotation.z, local.rotation.w}) {
        authored.f32_value(lane);
    }
    out.authored = authored.value();
    out.rotation = parent != nullptr ? turned(parent->rotation, local.rotation) : local.rotation;
    out.scale = parent != nullptr ? cwise_mul(parent->scale, local.scale) : local.scale;
    const f32 at[3] = {local.translation.x, local.translation.y, local.translation.z};
    for (usize row = 0; row < 3; ++row) {
        out.origin[row] = at[row];
        if (parent != nullptr) {
            const f32* by = parent->basis[row];
            out.origin[row] =
                static_cast<f32>(product(by[0], at[0]) + product(by[1], at[1]) +
                                 product(by[2], at[2]) + static_cast<f64>(parent->origin[row]));
        }
    }
    const Quat q = out.rotation;
    const f64 axes[3][3] = {
        {1.0 - (2.0 * (product(q.y, q.y) + product(q.z, q.z))),
         2.0 * (product(q.x, q.y) - product(q.z, q.w)),
         2.0 * (product(q.x, q.z) + product(q.y, q.w))},
        {2.0 * (product(q.x, q.y) + product(q.z, q.w)),
         1.0 - (2.0 * (product(q.x, q.x) + product(q.z, q.z))),
         2.0 * (product(q.y, q.z) - product(q.x, q.w))},
        {2.0 * (product(q.x, q.z) - product(q.y, q.w)),
         2.0 * (product(q.y, q.z) + product(q.x, q.w)),
         1.0 - (2.0 * (product(q.x, q.x) + product(q.y, q.y)))},
    };
    const f32 scale[3] = {out.scale.x, out.scale.y, out.scale.z};
    for (usize row = 0; row < 3; ++row) {
        for (usize column = 0; column < 3; ++column) {
            out.basis[row][column] =
                static_cast<f32>(product(static_cast<f32>(axes[row][column]), scale[column]));
        }
    }
    return out;
}

NavigationAuthor::Placement NavigationAuthor::placement_at(const ser::World& world,
                                                           usize row) const {
    const Span<const ser::WorldNode> nodes = world.nodes();
    // Those above it that were not placed yet: an edit can put a node below one made after it.
    std::vector<usize> unplaced{row};
    u32 above = ser::parent_row(world, nodes[row]);
    while (above != ser::WorldNode::kNoParent && above >= placements_.size() &&
           unplaced.size() < nodes.size()) {
        unplaced.push_back(above);
        above = ser::parent_row(world, nodes[above]);
    }
    Placement stands;
    bool held = above < placements_.size();
    if (held) {
        stands = placements_[above];
    }
    for (const usize each : unplaced | std::views::reverse) {
        Transform local;
        (void)ser::transform_of(world, nodes[each], local);
        stands = placement_of(local, held ? &stands : nullptr);
        held = true;
    }
    return stands;
}

NavigationAuthor::Box NavigationAuthor::placed(const Placement& at, const Aabb& box) noexcept {
    const f32 low[3] = {box.min.x, box.min.y, box.min.z};
    const f32 high[3] = {box.max.x, box.max.y, box.max.z};
    Box out;
    for (usize row = 0; row < 3; ++row) {
        out.low[row] = static_cast<f64>(at.origin[row]);
        out.high[row] = out.low[row];
        for (usize column = 0; column < 3; ++column) {
            const f64 one = product(at.basis[row][column], low[column]);
            const f64 other = product(at.basis[row][column], high[column]);
            out.low[row] += std::min(one, other);
            out.high[row] += std::max(one, other);
        }
    }
    return out;
}

bool NavigationAuthor::within_reach(const Box& box, bool from_above) const noexcept {
    return std::ranges::any_of(surfaces_, [&](const Box& surface) {
        for (usize axis = 0; axis < 3; ++axis) {
            const bool counts = axis != 1 || !from_above;
            if (counts && (box.low[axis] > surface.high[axis] + kMargin ||
                           surface.low[axis] > box.high[axis] + kMargin)) {
                return false;
            }
        }
        return true;
    });
}

NavigationAuthor::NavigationAuthor(const ser::World& world, u32 id) {
    const Span<const ser::WorldNode> nodes = world.nodes();
    placements_.reserve(nodes.size());
    for (usize row = 0; row < nodes.size(); ++row) {
        const ser::WorldNode& node = nodes[row];
        placements_.push_back(placement_at(world, row));
        const Placement& at = placements_.back();
        if (const auto surface = game_backend::navigation_surface(world, node, Mat4::identity());
            surface && surface->world == id) {
            const Aabb box =
                game_backend::navigation_box(ser::ComponentReader(world, node, "NavMeshSurface"));
            digest_.u8_value(static_cast<u8>(Record::Surface));
            digest_.u64_value(node.identity);
            digest_.u64_value(at.authored);
            digest_.aabb(box);
            digest_.u8_value(surface->value.exclude ? u8{1} : u8{0});
            if (!surface->value.exclude) {
                surfaces_.push_back(placed(at, box));
            }
        }
        if (const auto area = game_backend::navigation_area(world, node, Mat4::identity());
            area && area->world == id) {
            digest_.u8_value(static_cast<u8>(Record::Area));
            digest_.u64_value(node.identity);
            digest_.u64_value(at.authored);
            digest_.aabb(
                game_backend::navigation_box(ser::ComponentReader(world, node, "NavArea")));
            digest_.u8_value(area->value.area);
            digest_.f32_value(area->value.cost);
        }
    }
}

void NavigationAuthor::add_mesh(usize row, const AuthoredMesh& mesh) {
    const Placement& at = placements_[row];
    if (!within_reach(placed(at, mesh.box), false)) {
        return;
    }
    digest_.u8_value(static_cast<u8>(Record::Mesh));
    digest_.u64_value(at.authored);
    digest_.u64_value(mesh.digest);
}

void NavigationAuthor::add_terrain(usize row, const editor::TerrainPreview& terrain,
                                   const editor::FoliagePreview* foliage) {
    // The terrain stands where its node does and is turned by nothing.
    const Placement& at = placements_[row];
    const Vec3 origin{at.origin[0], at.origin[1], at.origin[2]};
    const f32 extent = terrain.region().extent;
    const bool trees = foliage != nullptr &&
                       add_strokes(origin, extent, foliage->strokes(terrain), foliage->keys());
    Box land;
    land.low[0] = static_cast<f64>(origin.x);
    land.low[2] = static_cast<f64>(origin.z);
    land.high[0] = land.low[0] + static_cast<f64>(extent);
    land.high[2] = land.low[2] + static_cast<f64>(extent);
    if (!trees && !within_reach(land, true)) {
        return;
    }
    digest_.u8_value(static_cast<u8>(Record::Terrain));
    digest_.vec3(origin);
    digest_.u64_value(terrain.authored());
}

std::vector<foliage::PaintDab> NavigationAuthor::dabs_in_reach(Vec3 origin, f32 extent,
                                                               Span<const foliage::PaintDab> dabs,
                                                               f64 radius) const {
    std::vector<foliage::PaintDab> out;
    for (const foliage::PaintDab& dab : dabs) {
        const f64 x = static_cast<f64>(origin.x) + product(dab.x, extent);
        const f64 z = static_cast<f64>(origin.z) + product(dab.z, extent);
        const Box round{{x - radius, 0.0, z - radius}, {x + radius, 0.0, z + radius}};
        if (within_reach(round, true)) {
            out.push_back(dab);
        }
    }
    return out;
}

bool NavigationAuthor::add_strokes(Vec3 origin, f32 extent, const foliage::PaintRequest& strokes,
                                   Span<const std::string> plants) {
    f64 widest = 0.0;
    std::vector<f64> reaches;
    for (usize at = 0; at < strokes.species.size(); ++at) {
        const foliage::PaintSpecies& species = strokes.species[at];
        const f64 reach = product(trunk_reach(species, plants[at]), species.scale_max);
        reaches.push_back(reach);
        widest = std::max(widest, reach);
    }
    bool any = false;
    for (const foliage::PaintStroke& stroke : strokes.strokes) {
        const bool every = stroke.species == foliage::kEveryPaintSpecies;
        // Grass and bushes stop nobody, and there is nothing yet for a first erase to take away.
        if ((!every && !has_trunk(plants[stroke.species])) ||
            (!any && stroke.op == PaintOp::Erase)) {
            continue;
        }
        const std::vector<foliage::PaintDab> dabs = dabs_in_reach(
            origin, extent, strokes.dabs.subspan(stroke.first_dab, stroke.dab_count),
            static_cast<f64>(stroke.radius) + (every ? widest : reaches[stroke.species]));
        if (dabs.empty()) {
            continue;
        }
        if (!any) {
            digest_.u8_value(static_cast<u8>(Record::Trees));
            digest_.u64_value(strokes.seed);
            any = true;
        }
        add_stroke(stroke, dabs, digest_);
        if (!every) {
            add_species(strokes.species[stroke.species], plants[stroke.species], digest_);
        }
    }
    return any;
}

}  // namespace cy::sample::editor_window
