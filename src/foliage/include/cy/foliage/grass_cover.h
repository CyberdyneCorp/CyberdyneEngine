#pragma once
// SPDX-License-Identifier: MIT
// Where ground cover grows: `GrassPatch` descriptions laid over a region from what the ground is.
//
// `foliage` stores ground cover as patches. This is what writes them from the ground's painted
// layers: a square lattice, one patch a cell, each carrying the cell's plane, a density scaled by
// how much of the cell is painted as cover, and a seed from the world's seed and the cell. A cell
// with a corner that is a hole, a road, too steep or under water gets no patch at all, so no blade
// of it can stand there.
//
// The ground is asked through `GrassGround`, because the same rules run over a live
// `terrain::TerrainQuery` and over a cooked map that holds only a lattice and a layer map.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/foliage/grass.h>
#include <cy/foliage/instance.h>
#include <cy/terrain/surface.h>

namespace cy::foliage {

/// The ground at one place.
struct GrassGroundSample {
    f32 height = 0.0F;
    /// The share of the ground painted with a layer grass grows on, 0..1.
    f32 cover = 0.0F;
    /// False over a hole, or where there is no ground.
    bool surface = false;
};

/// The ground grass is laid over, as the project describes it. Read at start-up, not a frame.
class GrassGround {
public:
    GrassGround() = default;
    GrassGround(const GrassGround&) = delete;
    GrassGround& operator=(const GrassGround&) = delete;
    virtual ~GrassGround() = default;

    [[nodiscard]] virtual GrassGroundSample at(f64 x, f64 z) const noexcept = 0;
};

/// A terrain's own query as ground: grass grows on the layers named in `layers`, one bit a layer.
class TerrainGrassGround final : public GrassGround {
public:
    TerrainGrassGround(const terrain::TerrainQuery& query, u64 layers) noexcept
        : query_(&query), layers_(layers) {}

    [[nodiscard]] GrassGroundSample at(f64 x, f64 z) const noexcept override;

private:
    const terrain::TerrainQuery* query_;
    u64 layers_;
};

/// How dense and tall the grass is, and the ground it is refused.
struct GrassCoverRules {
    /// Four patches a cell.
    static constexpr u16 kMaxDensity = 1020;
    u64 seed = 0;
    /// A cell's edge. A patch stores tenths of a metre.
    u8 patch_decimetres = 10;
    /// Blades a square metre on a fully covered, level cell. A patch holds 255 at most, so a denser
    /// cell is several patches one over another.
    u16 density = 160;
    u8 height_cm = 32;
    u8 height_variance_cm = 12;
    /// Cover below this at any corner is not cover.
    f32 min_cover = 0.25F;
    /// Density falls from the first of these to nothing at the second.
    f32 full_slope_degrees = 28.0F;
    f32 max_slope_degrees = 38.0F;
    /// No corner may be under the water's surface plus the shore.
    f32 water_level = -1.0e9F;
    f32 shore_metres = 0.15F;

    [[nodiscard]] bool is_valid() const noexcept {
        return patch_decimetres > 0 && density > 0 && density <= kMaxDensity &&
               height_cm > height_variance_cm && full_slope_degrees < max_slope_degrees &&
               min_cover > 0.0F;
    }
};

/// What `cover_ground` laid, and why it left the rest bare.
struct GrassCoverReport {
    u32 cells = 0;
    /// Cells grass grows on, and the patches laid on them.
    u32 placed = 0;
    u32 patches = 0;
    /// Why the others were refused: the first of these that applies.
    u32 without_surface = 0;
    u32 uncovered = 0;
    u32 under_water = 0;
    u32 too_steep = 0;
};

/// Lay patches over `bounds`, as `cluster`'s. A pure function of the rules and the ground.
[[nodiscard]] Expected<GrassCoverReport, Error> cover_ground(GrassField& field, ClusterId cluster,
                                                             const ClusterBounds& bounds,
                                                             const GrassCoverRules& rules,
                                                             const GrassGround& ground) noexcept;

}  // namespace cy::foliage
