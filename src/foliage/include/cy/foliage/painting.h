#pragma once
// SPDX-License-Identifier: MIT
// Foliage an author paints: brush strokes over a terrain region, evaluated into the module's
// compact instances and grass patches.
//
// A stroke says where and how densely a species grows, not where each plant stands. Each species
// has a lattice of candidates, one a cell of its spacing, whose place, turn, size and the density
// at which they appear are drawn from the seed, the species and the cell. The strokes give each
// place a density and a candidate whose draw is below it grows, so painting more densely adds
// plants and moves none.
//
// The result is a pure function of the strokes, the seed, the species and the ground, held in
// clusters. A cluster's key hashes what of those reaches it, and `update()` keeps every cluster
// whose key is unchanged: an undo, a reorder and a sculpted hill all come down to which keys
// changed.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/foliage/grass.h>
#include <cy/foliage/instance.h>
#include <cy/foliage/species.h>
#include <cy/terrain/region.h>

namespace cy::foliage {

/// The random stream painted candidates are drawn from. Renaming it moves every painted plant.
inline constexpr const char* kPaintStream = "foliage.paint";

/// A painted cluster's edge in metres. Small enough that a dab redoes a few of them.
inline constexpr f64 kPaintClusterMetres = 16.0;
/// Species one evaluation may name: what a cluster can hold.
inline constexpr u32 kMaxPaintSpecies = kMaxClusterSpecies;
/// The most (sample, cluster) pairs one evaluation may make, which bounds its work and its memory.
inline constexpr usize kMaxPaintTouches = usize{1} << 22U;
/// The most instances a painted cluster holds: sixteen species at the least spacing.
inline constexpr u32 kMaxPaintedInstances = 1U << 17U;
/// The least distance between two plants of a species, which bounds a cluster's candidates.
inline constexpr f32 kMinPaintSpacing = 0.25F;

/// Whether a stroke adds plants or takes them away.
enum class PaintOp : u8 { Paint = 0, Erase };

/// The ground a stroke grows on, both ends included.
struct PaintLimits {
    f32 min_slope_degrees = 0.0F;
    f32 max_slope_degrees = 90.0F;
    f32 min_height = -1.0e6F;
    f32 max_height = 1.0e6F;

    [[nodiscard]] bool is_valid() const noexcept {
        return min_slope_degrees <= max_slope_degrees && min_height <= max_height;
    }
};

/// One sample of a stroke, in region metres.
struct PaintDab {
    f32 x = 0.0F;
    f32 z = 0.0F;
    f32 pressure = 1.0F;
};

/// An erase stroke's species when it erases them all.
inline constexpr u32 kEveryPaintSpecies = 0xFFFF'FFFFU;

/// One drag of the brush. Strokes apply in the order the request lists them.
struct PaintStroke {
    /// An index into the request's species.
    u32 species = 0;
    PaintOp op = PaintOp::Paint;
    f32 radius = 4.0F;
    /// The share of the radius the brush fades over, as `terrain::brush_falloff` takes it.
    f32 falloff = 0.5F;
    /// The share of the species' candidates that grow, or for an erase the share taken away.
    f32 density = 1.0F;
    PaintLimits limits;
    /// Its samples in the request's.
    u32 first_dab = 0;
    u32 dab_count = 0;
};

/// What painting needs to know of a species to place it.
struct PaintSpecies {
    SpeciesId id;
    /// Laid as `GrassPatch`es rather than placed as plants. Its other fields are not read.
    bool grass = false;
    f32 spacing_metres = 2.0F;
    f32 scale_min = 0.9F;
    f32 scale_max = 1.1F;
    f32 max_lean_degrees = 0.0F;
};

/// What to evaluate. The spans are read during `update()` and not kept.
struct PaintRequest {
    u64 seed = 0;
    Span<const PaintSpecies> species;
    Span<const PaintStroke> strokes;
    Span<const PaintDab> dabs;
};

/// Where the painted cluster at `order` is on the lattice.
[[nodiscard]] ClusterCoord paint_cluster_coord(u64 order) noexcept;
/// The ground it covers. Its heights are its plants'.
[[nodiscard]] ClusterBounds paint_cluster_bounds(ClusterCoord coord) noexcept;

/// Refuses a species table, a stroke or a sample that means nothing, naming the problem.
[[nodiscard]] Status validate_paint(const PaintRequest& request) noexcept;

/// How much of a species grew, and what refused the rest: plants, or square metres of grass.
struct PaintCounts {
    u32 grown = 0;
    u32 refused_slope = 0;
    u32 refused_height = 0;
    /// Painted over a hole or past the terrain's edge.
    u32 refused_ground = 0;

    friend constexpr bool operator==(const PaintCounts&, const PaintCounts&) noexcept = default;
};

/// What a plant would stand on at one place.
struct GroundPoint {
    f32 height = 0.0F;
    f32 slope_degrees = 0.0F;
    /// False over a hole and outside the region.
    bool surface = false;
};

/// A region's surface as its mesh has it: the height is on the triangle drawn at that place.
class RegionGround {
public:
    RegionGround(const terrain::RegionDescription& region,
                 const terrain::RegionSnapshot& snapshot) noexcept;

    [[nodiscard]] GroundPoint at(f64 x, f64 z) const noexcept;
    /// What the ground over a rectangle was evaluated from: equal keys are equal ground.
    [[nodiscard]] u64 key(f64 min_x, f64 min_z, f64 max_x, f64 max_z) const noexcept;
    [[nodiscard]] f64 extent() const noexcept { return extent_; }

private:
    const terrain::RegionSnapshot* snapshot_;
    terrain::TileLayout layout_;
    f64 extent_ = 0.0;
    f64 spacing_ = 1.0;
    u32 tiles_ = 0;
};

/// The painted foliage of one region.
class PaintedFoliage {
public:
    struct Cluster {
        /// Position in the lattice, row-major: the order clusters are held in.
        u64 order = 0;
        u64 key = 0;
        FoliageCluster plants;
        /// Of `GrassPatch`es laid over `plants.bounds()`.
        Array<GrassPatch> grass;
        /// One for each of the request's species.
        Array<PaintCounts> counts;
    };

    explicit PaintedFoliage(Allocator& allocator) noexcept;

    /// Foliage placed before, from its clusters in order. Each holds one count a species.
    [[nodiscard]] static Expected<PaintedFoliage, Error> of_clusters(
        Allocator& allocator, Span<const PaintSpecies> species, Array<Cluster>&& clusters) noexcept;

    /// Bring the foliage up to date. On a refusal it is unchanged.
    [[nodiscard]] Status update(const PaintRequest& request, const RegionGround& ground) noexcept;

    /// Sorted by `Cluster::order`.
    [[nodiscard]] Span<const Cluster> clusters() const noexcept { return clusters_.span(); }
    [[nodiscard]] const GrassField& grass() const noexcept { return grass_; }
    /// Totals for each species of the last request.
    [[nodiscard]] Span<const PaintCounts> counts() const noexcept { return counts_.span(); }
    /// The table the instances' scales are read with.
    [[nodiscard]] Span<const PaintSpecies> species() const noexcept { return species_.span(); }
    [[nodiscard]] u32 plant_count() const noexcept { return plants_; }

    /// Counts the updates that changed something. A consumer that has copied this one is current.
    [[nodiscard]] u64 revision() const noexcept { return revision_; }
    /// Clusters the last update placed again.
    [[nodiscard]] u32 rebuilt() const noexcept { return rebuilt_; }

    /// An instance's scale under its species' range.
    [[nodiscard]] static f32 scale_of(const PaintSpecies& species,
                                      const FoliageInstance& instance) noexcept;

private:
    [[nodiscard]] Status total() noexcept;

    Allocator* allocator_;
    Array<Cluster> clusters_;
    Array<PaintSpecies> species_;
    Array<PaintCounts> counts_;
    GrassField grass_;
    u32 plants_ = 0;
    u32 rebuilt_ = 0;
    u64 revision_ = 0;
};

}  // namespace cy::foliage
