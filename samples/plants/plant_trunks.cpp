// SPDX-License-Identifier: MIT
// plant_trunks.cpp — see plant_trunks.h.

#include "plant_trunks.h"

#include <cy/core/math/matrix.h>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <vector>

#include "plant_look.h"

namespace sample::plants {
namespace {

using cy::f32;
using cy::i32;
using cy::Mat4;
using cy::u32;
using cy::usize;
using cy::Vec3;
using cy::game_backend::TrunkCell;
using cy::game_backend::TrunkStand;

/// A tree, and what decides which body its trunk is in.
struct Tree {
    i32 row = 0;
    i32 column = 0;
    const StandingPlant* standing = nullptr;

    [[nodiscard]] std::tuple<i32, i32, u32> cell() const noexcept {
        return {row, column, standing->plant};
    }
};

[[nodiscard]] i32 cell_of(f32 metres) noexcept {
    return static_cast<i32>(std::floor(metres / kTrunkCellMetres));
}

void append_trunk(cy::Span<const TrunkPoint> line, const Mat4& placed, f32 scale, TrunkStand& out) {
    for (usize at = 0; at + 1 < line.size(); ++at) {
        out.segments.push_back({cy::transform_point(placed, line[at].at),
                                cy::transform_point(placed, line[at + 1].at),
                                line[at].radius * scale});
    }
}

}  // namespace

TrunkStand trunks_of(cy::Span<const StandingPlant> standing, cy::Span<const std::string> plants) {
    TrunkStand out;
    std::vector<cy::Span<const TrunkPoint>> lines;
    lines.reserve(plants.size());
    for (const std::string& plant : plants) {
        out.species.push_back(plant);
        lines.push_back(trunk_of(plant));
    }
    std::vector<Tree> trees;
    for (const StandingPlant& each : standing) {
        if (each.plant < lines.size() && !lines[each.plant].empty()) {
            trees.push_back({cell_of(each.position.z), cell_of(each.position.x), &each});
        }
    }
    std::ranges::stable_sort(trees, {}, &Tree::cell);
    for (usize at = 0; at < trees.size(); ++at) {
        const StandingPlant& each = *trees[at].standing;
        if (at == 0 || trees[at].cell() != trees[at - 1].cell()) {
            out.cells.push_back({each.plant, static_cast<u32>(out.segments.size()), 0});
        }
        const Mat4 placed =
            plant_placement(each.position, each.tilt_x, each.tilt_z, each.yaw, each.scale);
        append_trunk(lines[each.plant], placed, each.scale, out);
        TrunkCell& cell = out.cells.back();
        cell.count = static_cast<u32>(out.segments.size()) - cell.first;
    }
    out.trees = static_cast<u32>(trees.size());
    return out;
}

TrunkStand trunks_of(const cy::foliage::PaintedFoliage& painted, cy::Span<const std::string> keys) {
    namespace foliage = cy::foliage;
    const cy::Span<const foliage::PaintSpecies> species = painted.species();
    std::vector<StandingPlant> standing;
    standing.reserve(painted.plant_count());
    for (const foliage::PaintedFoliage::Cluster& cluster : painted.clusters()) {
        for (const foliage::FoliageInstance& plant : cluster.plants.instances()) {
            const foliage::SpeciesId id = cluster.plants.species_at(plant.species_slot);
            const auto found = std::ranges::find(species, id, &foliage::PaintSpecies::id);
            if (found == species.end()) {
                continue;
            }
            const cy::world::WorldVec3d at = cluster.plants.bounds().decode(plant);
            standing.push_back(
                {static_cast<u32>(found - species.begin()),
                 Vec3{static_cast<f32>(at.x), static_cast<f32>(at.y), static_cast<f32>(at.z)},
                 foliage::tilt_x_radians(plant), foliage::tilt_z_radians(plant),
                 foliage::yaw_radians(plant), foliage::PaintedFoliage::scale_of(*found, plant)});
        }
    }
    return trunks_of({standing.data(), standing.size()}, keys);
}

}  // namespace sample::plants
