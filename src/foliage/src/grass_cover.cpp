// SPDX-License-Identifier: MIT
// Patches from the ground's painted layers. See grass_cover.h.

#include <cy/foliage/grass_cover.h>

#include <cy/core/math/scalar.h>

#include <cmath>

namespace cy::foliage {
namespace {

enum class CellVerdict : u8 { Placed = 0, NoSurface, Uncovered, UnderWater, TooSteep };

struct CellGround {
    GrassGroundSample corners[4];
    /// The least cover of the corners and the middle: a cell a road clips is a road.
    f32 cover = 0.0F;
    f32 lowest = 0.0F;
    bool surface = true;
};

[[nodiscard]] CellGround sample_cell(const GrassGround& ground, f64 x, f64 z, f64 edge) noexcept {
    CellGround cell;
    const GrassGroundSample middle = ground.at(x + (edge * 0.5), z + (edge * 0.5));
    cell.cover = middle.cover;
    cell.lowest = middle.height;
    cell.surface = middle.surface;
    for (u32 corner = 0; corner < 4; ++corner) {
        const f64 across = (corner & 1U) != 0U ? edge : 0.0;
        const f64 down = (corner & 2U) != 0U ? edge : 0.0;
        const GrassGroundSample sample = ground.at(x + across, z + down);
        cell.corners[corner] = sample;
        cell.cover = math::min(cell.cover, sample.cover);
        cell.lowest = math::min(cell.lowest, sample.height);
        cell.surface = cell.surface && sample.surface;
    }
    return cell;
}

/// The plane through the cell, as the patch stores it: the corners' mean slopes and mean height.
void fit_plane(const CellGround& cell, f32 edge, GrassPatch& patch) noexcept {
    const f32 a = cell.corners[0].height;
    const f32 b = cell.corners[1].height;
    const f32 c = cell.corners[2].height;
    const f32 d = cell.corners[3].height;
    patch.height_dx = ((b - a) + (d - c)) * 0.5F / edge;
    patch.height_dz = ((c - a) + (d - b)) * 0.5F / edge;
    patch.base_height =
        ((a + b + c + d) * 0.25F) - ((patch.height_dx + patch.height_dz) * edge * 0.5F);
}

[[nodiscard]] CellVerdict judge(const CellGround& cell, const GrassCoverRules& rules,
                                f32 slope_degrees) noexcept {
    if (!cell.surface) {
        return CellVerdict::NoSurface;
    }
    if (cell.cover < rules.min_cover) {
        return CellVerdict::Uncovered;
    }
    if (cell.lowest < rules.water_level + rules.shore_metres) {
        return CellVerdict::UnderWater;
    }
    return slope_degrees >= rules.max_slope_degrees ? CellVerdict::TooSteep : CellVerdict::Placed;
}

[[nodiscard]] f32 slope_of(const GrassPatch& patch) noexcept {
    const f32 rise =
        std::sqrt((patch.height_dx * patch.height_dx) + (patch.height_dz * patch.height_dz));
    return std::atan(rise) * math::kRadToDeg;
}

void count(CellVerdict verdict, GrassCoverReport& report) noexcept {
    switch (verdict) {
        case CellVerdict::Placed:
            ++report.placed;
            break;
        case CellVerdict::NoSurface:
            ++report.without_surface;
            break;
        case CellVerdict::Uncovered:
            ++report.uncovered;
            break;
        case CellVerdict::UnderWater:
            ++report.under_water;
            break;
        case CellVerdict::TooSteep:
            ++report.too_steep;
            break;
    }
}

}  // namespace

GrassGroundSample TerrainGrassGround::at(f64 x, f64 z) const noexcept {
    const terrain::SurfaceSample sample = query_->sample(x, z);
    GrassGroundSample ground;
    ground.height = sample.height;
    // A hole does not resolve.
    ground.surface = sample.resolved;
    ground.cover = sample.layer < 64 && ((layers_ >> sample.layer) & 1U) != 0U ? 1.0F : 0.0F;
    return ground;
}

Expected<GrassCoverReport, Error> cover_ground(GrassField& field, ClusterId cluster,
                                               const ClusterBounds& bounds,
                                               const GrassCoverRules& rules,
                                               const GrassGround& ground) noexcept {
    if (!rules.is_valid()) {
        return fail(ErrorCode::InvalidArgument, "the grass cover's rules are not valid");
    }
    const f64 edge = static_cast<f64>(rules.patch_decimetres) * 0.1;
    const auto columns = static_cast<u32>(bounds.span_x() / edge);
    const auto rows = static_cast<u32>(bounds.span_z() / edge);
    const determinism::StreamId stream = determinism::stream_id("foliage.grass.cover");
    GrassCoverReport report;
    for (u32 row = 0; row < rows; ++row) {
        for (u32 column = 0; column < columns; ++column) {
            const f64 x = bounds.min_x + (static_cast<f64>(column) * edge);
            const f64 z = bounds.min_z + (static_cast<f64>(row) * edge);
            const CellGround cell = sample_cell(ground, x, z, edge);
            GrassPatch patch;
            fit_plane(cell, static_cast<f32>(edge), patch);
            const f32 slope = slope_of(patch);
            const CellVerdict verdict = judge(cell, rules, slope);
            ++report.cells;
            count(verdict, report);
            if (verdict != CellVerdict::Placed) {
                continue;
            }
            const f32 level = math::clamp((rules.max_slope_degrees - slope) /
                                              (rules.max_slope_degrees - rules.full_slope_degrees),
                                          0.0F, 1.0F);
            const f32 cover = math::clamp(cell.cover, 0.0F, 1.0F);
            FoliageInstance anchor;
            bounds.encode(world::WorldVec3d{x, static_cast<f64>(bounds.min_y), z}, anchor);
            patch.qx = anchor.qx;
            patch.qz = anchor.qz;
            patch.edge_decimetres = rules.patch_decimetres;
            // Thin cover is short cover: the edge of a meadow does not end in a wall of blades.
            patch.height_cm =
                static_cast<u8>(static_cast<f32>(rules.height_cm) * (0.55F + (0.45F * cover)));
            patch.height_variance_cm = static_cast<u8>(static_cast<f32>(rules.height_variance_cm) *
                                                       (0.55F + (0.45F * cover)));
            patch.spread_degrees = 255;
            const f32 density = math::max(static_cast<f32>(rules.density) * cover * level, 1.0F);
            const u32 layers = static_cast<u32>(std::ceil(density / 255.0F));
            patch.density = static_cast<u8>(density / static_cast<f32>(layers));
            const determinism::StreamId cell_stream =
                determinism::substream(determinism::substream(stream, rules.seed),
                                       (static_cast<u64>(row) << 32U) | column);
            for (u32 layer = 0; layer < layers; ++layer) {
                patch.seed = determinism::substream(cell_stream, layer).value;
                patch.orientation = static_cast<u8>(patch.seed >> 56U);
                if (Status added = field.add(cluster, bounds, patch); !added) {
                    return make_unexpected(added.error());
                }
                ++report.patches;
            }
        }
    }
    return report;
}

}  // namespace cy::foliage
