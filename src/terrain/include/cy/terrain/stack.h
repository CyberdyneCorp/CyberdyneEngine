#pragma once
// The terrain modifier stack: a generator plus an ordered, non-destructive stack of modifiers, and
// the cook that flattens it. M10 task 2.2.
//
// `terrain` — "Terrain modifier stack": authoring "SHALL be non-destructive: a terrain SHALL be
// defined as a generator plus an ordered stack of modifiers — noise, erosion, spline roads, river
// carving, area flattening, craters, and artist sculpting — each of which can be REORDERED,
// DISABLED, OR EDITED AFTER LATER ONES EXIST", writing "stamps and layers into the stack rather
// than destructively rewriting the source heightfield". "Cooking SHALL flatten the stack; the
// runtime SHALL NOT carry it."
//
// ================================================================================================
// WHAT MAKES REORDERING WORK, AND WHY IT IS NOT A FEATURE OF THE EVALUATOR
// ================================================================================================
//
// "WHEN an author inserts an erosion pass beneath an existing sculpt, THEN the sculpt SHALL be
// preserved and reapplied above it."
//
// That scenario is satisfied by the STORAGE, not by the evaluation order. A sculpt that had been
// applied by editing the heightfield would be indistinguishable from the terrain by the time the
// erosion arrived, and no evaluator could lift it back out. So a sculpt is a STAMP — its own
// buffer of offsets, owned by the modifier — and evaluation is a fold over the stack from the
// generator upward. Reordering is then a permutation of a list, and every modifier survives it.
//
// ================================================================================================
// THE STACK IS A PROCEDURAL PROGRAM, AND THE FOUR CONDITIONS THE M10 SPIKE IMPOSED APPLY HERE
// ================================================================================================
//
// "Generators and modifiers SHALL BE PROCEDURAL PROGRAMS (see `procedural-content-generation`):
// they are authored as graphs, compiled to programs, executed by region, cached by derivation key,
// and invalidated by the dependency and radius declarations that capability defines. Terrain SHALL
// NOT maintain a separate procedural execution model."
//
// `src/pcg/` does not exist yet, so this file is shaped to be lowered into it rather than to
// replace it, and it obeys the conditions M10's spike made binding (design.md §1.6):
//
//   * RANDOMNESS IS `cy::determinism::RandomStream`, substream then draw, keyed by stable
//     identifiers — the modifier's own seed, or its index in the stack when it carries none, and
//     the lattice point — never by a traversal counter. Condition 4.
//   * EVERY MODIFIER DECLARES ITS REACH (`Modifier::radius`) and evaluation reads nothing outside
//     its own tile plus that reach: `evaluate()` builds a PADDED grid with one sample for every
//     erosion or smoothing pass that can reach the tile, and crops. A halo smaller than the passes
//     would produce a tile that depends on where the tile boundaries are, which is the seam
//     version of condition 2.
//   * AN ITERATIVE MODIFIER DECLARES ITS ITERATIONS AND RUNS ALL OF THEM. There is no sweep budget
//     here, because a budgeted result is not cacheable — condition 3, and the spike's only axis
//     with no survivor anywhere.
//   * EVALUATION IS A PURE FUNCTION OF THE STACK AND THE TILE. It reads no sibling tile's OUTPUT.
//     Condition 2.
//
// `derivation_key()` is what a cache and an incremental re-cook key on, and it covers every enabled
// modifier's parameters in order — so disabling one, moving one, or editing one changes it.

#include <cy/core/base/expected.h>
#include <cy/core/determinism/random.h>
#include <cy/core/memory/array.h>
#include <cy/terrain/heightmap.h>
#include <cy/terrain/road.h>
#include <cy/terrain/tile.h>

namespace cy::terrain {

/// The modifiers `terrain` names, in the order it names them, plus the two the specification's
/// other requirements need: a hole cutter and a decoration layer writer.
enum class ModifierKind : u8 {
    /// Fractal value noise added to the surface.
    Noise = 0,
    /// Thermal smoothing, `iterations` Jacobi passes over its bounds plus its radius.
    Erosion,
    /// A spline road: flattens toward the spline and writes its decoration layer.
    RoadSpline,
    /// A spline river: carves below the surrounding surface.
    RiverCarve,
    /// Levels a region toward `height`.
    Flatten,
    /// A radial depression or mound.
    Crater,
    /// An artist's stamp: its own buffer of offsets, added over whatever is beneath it.
    Sculpt,
    /// Cuts the surface away. A cave mouth, a pit, a building's interior footprint.
    Hole,
    /// An editor brush gesture: raise, lower, smooth, flatten, paint or cut holes under a stroke of
    /// dabs. Its footprint is the union of the dabs' discs and it writes nothing outside it.
    Brush,
    /// An imported height grid, which REPLACES whatever is beneath it over its bounds. The grid
    /// spans `period` metres from the layout's origin along each axis.
    Heightmap,
};

/// What a `ModifierKind::Brush` does under its footprint.
enum class BrushOp : u8 {
    /// Adds `kBrushReliefMetres * strength * weight`.
    Raise = 0,
    /// Subtracts the same.
    Lower,
    /// Blends each sample toward its four neighbours' mean, `iterations` Jacobi passes.
    Smooth,
    /// Blends toward `Modifier::height`.
    Flatten,
    /// Blends `Modifier::layer` into the material texels.
    Paint,
    /// Cuts the quads whose minimum corner the footprint covers.
    Hole,
};

[[nodiscard]] const char* brush_op_name(BrushOp op) noexcept;

/// The cross-section a `RoadSpline` cuts.
enum class RoadProfile : u8 {
    /// Level with `Modifier::height` along the centre line only, easing to the ground at half the
    /// width, and surfaced to a hard edge there.
    Crown = 0,
    /// Level across the whole width at the height the road has there, easing to the ground over
    /// `Modifier::shoulder` metres beyond it, with a surface that wears away unevenly at its edges.
    Roadbed,
};

/// Metres a raise or lower brush moves the surface at full strength, pressure and weight.
inline constexpr f32 kBrushReliefMetres = 4.0F;
/// The Jacobi passes a smooth brush runs when the author asks for none.
inline constexpr u32 kBrushSmoothPasses = 4;

/// One dab of a brush stroke, in absolute world metres.
struct BrushPoint {
    f64 x = 0.0;
    f64 z = 0.0;
    /// Input pressure, zero to one; it scales the dab's weight.
    f32 pressure = 1.0F;
};

/// The weight of one dab at `distance` metres from its centre: one inside the hard core
/// `radius * (1 - falloff)`, a smoothstep to zero at `radius`, and zero at and beyond it.
[[nodiscard]] f32 brush_falloff(f32 distance, f32 radius, f32 falloff) noexcept;

[[nodiscard]] const char* modifier_kind_name(ModifierKind kind) noexcept;

/// The base surface the stack is folded over.
struct TerrainGenerator {
    /// Metres between noise features at the coarsest octave.
    f32 period = 512.0F;
    /// Metres of relief the coarsest octave contributes.
    f32 amplitude = 120.0F;
    /// How many octaves, each half the period and half the amplitude of the one before.
    u32 octaves = 5;
    /// The surface the noise is added to.
    f32 base_height = 0.0F;
};

/// One modifier. A value type: the stack owns its spline points and its sculpt samples in its own
/// pools, so reordering is a permutation of this array and nothing has to be re-linked.
struct Modifier {
    ModifierKind kind = ModifierKind::Noise;
    const char* name = "";
    bool enabled = true;

    /// What the modifier's own authored data touches.
    TerrainBounds bounds;
    /// How far beyond `bounds` its effect reaches, in metres. THE DECLARED RADIUS: `dirty_tiles()`
    /// is exactly bounds-plus-this, and an evaluation reads nothing outside it.
    f32 radius = 0.0F;

    /// Noise, Crater, Sculpt: metres of change at full weight. Negative digs.
    f32 amplitude = 0.0F;
    /// Noise: metres between features. RoadSpline, RiverCarve: the width of the corridor.
    /// Heightmap: metres along each edge of the grid.
    f32 period = 64.0F;
    /// Erosion: how many passes. Noise: how many octaves.
    u32 iterations = 1;
    /// Noise: which hills. Zero keys the noise by the modifier's index in the stack, so moving it
    /// draws different ones; any other value keeps them wherever the modifier stands.
    u64 seed = 0;
    /// Flatten, RoadSpline: the height to level toward. RiverCarve: how far below the surrounding
    /// surface to carve.
    f32 height = 0.0F;
    /// The material layer this modifier writes, where it writes one.
    u8 layer = 0;
    /// Whether content placed by other systems is suppressed over this modifier's footprint. A
    /// road's answer is yes: "the road SHALL blend into the terrain material and SUPPRESS FOLIAGE
    /// placement along its width."
    bool suppresses_foliage = false;

    /// RoadSpline: the cross-section.
    RoadProfile profile = RoadProfile::Crown;
    /// Roadbed: metres beyond the road's edge over which the ground returns to its own height.
    f32 shoulder = 0.0F;

    /// Spline control points, as a range in the stack's point pool. Set by `add_spline()` and
    /// `add_road()`.
    u32 first_point = 0;
    u32 point_count = 0;
    /// The height at each of those points, as a range in the stack's height pool of the same
    /// length, when `add_road()` gave them.
    u32 first_height = 0;
    /// Sculpt samples, as a range in the stack's sample pool, over a `stamp_edge` x `stamp_edge`
    /// grid spanning `bounds`. Set by `add_sculpt()`.
    u32 first_sample = 0;
    u32 stamp_edge = 0;

    /// Brush: the operation. `amplitude` is the strength (zero to one), `radius` the dab radius,
    /// `height` the flatten target, `layer` the painted layer and `iterations` the smooth passes.
    BrushOp brush = BrushOp::Raise;
    /// Brush: the soft fraction of the dab radius, zero (a hard disc) to one.
    f32 falloff = 0.5F;
    /// Brush dabs, as a range in the stack's dab pool. Set by `add_brush()`.
    u32 first_dab = 0;
    u32 dab_count = 0;
    /// Heightmap: one more than the grid's place in the stack's pool, zero for none. Set by
    /// `add_heightmap()`.
    u32 heightmap = 0;
};

/// What one modifier's edit reaches, as a rectangle. `terrain` — "WHEN a road spline is moved, THEN
/// only the terrain regions its stamp and declared radius reach SHALL be re-evaluated."
[[nodiscard]] TerrainBounds modifier_reach(const Modifier& modifier) noexcept;

/// The generator, the modifiers, their pools, and the evaluation.
class ModifierStack {
public:
    ModifierStack(Allocator& allocator, const TileLayout& layout, u64 seed) noexcept;

    ModifierStack(const ModifierStack&) = delete;
    ModifierStack& operator=(const ModifierStack&) = delete;

    void set_generator(const TerrainGenerator& generator) noexcept { generator_ = generator; }
    [[nodiscard]] const TerrainGenerator& generator() const noexcept { return generator_; }

    /// Append a modifier. Returns its index.
    [[nodiscard]] Expected<u32, Error> add(const Modifier& modifier) noexcept;
    /// Insert one BENEATH an existing modifier. The scenario's own operation.
    [[nodiscard]] Status insert_at(u32 index, const Modifier& modifier) noexcept;
    /// Move a modifier to another position in the order.
    [[nodiscard]] Status move(u32 from, u32 to) noexcept;
    [[nodiscard]] Status set_enabled(u32 index, bool enabled) noexcept;
    /// Edit a modifier in place, keeping its pool ranges. What moving a road spline's parameters
    /// does; `add_spline()` is what moving its points does.
    [[nodiscard]] Status edit(u32 index, const Modifier& modifier) noexcept;

    /// Attach a polyline to a modifier, in absolute world coordinates.
    [[nodiscard]] Status add_spline(u32 index, Span<const TerrainPoint> points) noexcept;
    /// Attach a road's line, with its height at every point, to a `Roadbed` modifier, and set its
    /// bounds and radius to what the road and its shoulders reach. `smooth_road()` makes the line.
    [[nodiscard]] Status add_road(u32 index, Span<const RoadPoint> points) noexcept;
    /// Attach a sculpt stamp: `edge * edge` offsets in metres, spanning the modifier's bounds.
    [[nodiscard]] Status add_sculpt(u32 index, u32 edge, Span<const f32> offsets) noexcept;
    /// Attach a brush stroke's dabs to a `Brush` modifier, and set its bounds to the dabs' extent
    /// so that its reach is exactly the dabs plus the declared radius.
    [[nodiscard]] Status add_brush(u32 index, Span<const BrushPoint> dabs) noexcept;
    /// Attach an imported grid to a `Heightmap` modifier. The samples are BORROWED and must outlive
    /// the stack; `content` identifies them to the derivation key, so that a tile does not hash a
    /// million samples to learn that the grid is the one it had.
    [[nodiscard]] Status add_heightmap(u32 index, const HeightmapView& grid, u64 content) noexcept;
    /// The brush's weight at a position: the strongest dab's falloff times its pressure, before
    /// strength. Zero outside the footprint, which is what bounds every brush edit.
    [[nodiscard]] f32 brush_weight(const Modifier& modifier, f64 x, f64 z) const noexcept;

    /// Declare that a material layer suppresses other systems' placement. A declared mapping, so a
    /// foliage row asks a question rather than special-casing a road.
    [[nodiscard]] Status declare_decoration(u8 layer, bool suppresses_foliage) noexcept;
    [[nodiscard]] bool suppresses_foliage(u8 layer) const noexcept;

    [[nodiscard]] Span<const Modifier> modifiers() const noexcept { return modifiers_.span(); }
    [[nodiscard]] usize size() const noexcept { return modifiers_.size(); }
    [[nodiscard]] u64 seed() const noexcept { return seed_; }

    /// Evaluate one tile. A pure function of the stack, the layout and the tile coordinate: no
    /// sibling tile's output is read and no state survives the call.
    [[nodiscard]] Expected<TerrainTile, Error> evaluate(Allocator& allocator,
                                                        const TileCoord& coord) const noexcept;

    /// Everything a tile's content is a function of, hashed. A cook cache and an incremental
    /// re-cook key on it, and `TerrainTile::derivation_key` carries it forward.
    [[nodiscard]] u64 derivation_key(const TileCoord& coord) const noexcept;

    /// Everything `evaluate()` READS for this tile, hashed: `derivation_key()` without the
    /// modifiers, and the dabs of a stroke, that cannot reach it. Two stacks whose keys agree
    /// evaluate the tile to the same bytes, so an author's region keeps the tiles an edit did not
    /// reach (region.h). A modifier that covers the terrain is in every tile's key.
    [[nodiscard]] Expected<u64, Error> evaluation_key(Allocator& allocator,
                                                      const TileCoord& coord) const noexcept;

    /// The tiles one modifier's edit reaches at a level: its bounds expanded by its declared
    /// radius, and nothing else.
    [[nodiscard]] Status dirty_tiles(u32 index, u8 level, Array<TileCoord>& out) const noexcept;

    /// Cook a rectangle of tiles into a store. `terrain` — "Cooking SHALL flatten the stack; the
    /// runtime SHALL NOT carry it", and the runtime type this fills (`TerrainStore`) has no way to
    /// name a stack, which is the statement made structural.
    [[nodiscard]] Status flatten(TerrainStore& out, i32 min_tile_x, i32 min_tile_z, i32 max_tile_x,
                                 i32 max_tile_z, u8 level) const noexcept;

private:
    /// A padded height grid: the tile plus one sample for every neighbourhood pass that reaches it.
    struct Padded {
        Array<f32> heights;
        /// What `diffuse` weighs each sample by, kept from its first pass for the rest.
        Array<f32> weights;
        u32 edge = 0;
        u32 pad = 0;

        explicit Padded(Allocator& allocator) noexcept : heights(allocator), weights(allocator) {}

        [[nodiscard]] f32& at(u32 i, u32 j) noexcept { return heights[(j * edge) + i]; }
        [[nodiscard]] f32 at(u32 i, u32 j) const noexcept { return heights[(j * edge) + i]; }
    };

    /// One straight piece of a road or a river, with its height at each end.
    struct CorridorSegment {
        TerrainPoint from;
        TerrainPoint to;
        f32 from_height = 0.0F;
        f32 to_height = 0.0F;
    };
    /// What a corridor is at a position: how far off its line, and the line's height there.
    struct CorridorHit {
        f64 distance = 0.0;
        f32 height = 0.0F;
        bool valid = false;
    };
    /// The parts of a modifier's own data that reach an area.
    struct Near {
        Span<const BrushPoint> dabs;
        Span<const CorridorSegment> segments;
    };
    /// A modifier that reaches an area, with the ranges of its dabs and segments that do.
    struct ReachingModifier {
        u32 index = 0;
        u32 first_dab = 0;
        u32 dab_count = 0;
        u32 first_segment = 0;
        u32 segment_count = 0;
    };
    /// The enabled modifiers that reach an area, in stack order.
    struct Reaching {
        Array<ReachingModifier> modifiers;
        Array<BrushPoint> dabs;
        Array<CorridorSegment> segments;

        explicit Reaching(Allocator& allocator) noexcept
            : modifiers(allocator), dabs(allocator), segments(allocator) {}

        [[nodiscard]] Near near(const ReachingModifier& entry) const noexcept {
            return Near{dabs.span().subspan(entry.first_dab, entry.dab_count),
                        segments.span().subspan(entry.first_segment, entry.segment_count)};
        }
    };

    /// Everything a tile with this halo reads, and one sample more, so that no rounding of a
    /// position decides whether a modifier counts.
    [[nodiscard]] TerrainBounds read_area(const TileCoord& coord, u32 pad) const noexcept;
    [[nodiscard]] static bool touches(const Modifier& modifier, const TerrainBounds& area) noexcept;
    [[nodiscard]] Expected<Reaching, Error> reaching(Allocator& allocator,
                                                     const TerrainBounds& area) const noexcept;
    /// Append the dabs, or the segments, of one modifier that reach an area.
    [[nodiscard]] Status reaching_dabs(const Modifier& modifier, const TerrainBounds& area,
                                       ReachingModifier& entry, Reaching& out) const noexcept;
    [[nodiscard]] Status reaching_segments(const Modifier& modifier, const TerrainBounds& area,
                                           ReachingModifier& entry, Reaching& out) const noexcept;
    [[nodiscard]] static CorridorHit closest(Span<const CorridorSegment> segments, f64 x,
                                             f64 z) noexcept;
    [[nodiscard]] static f32 corridor_height(const Modifier& modifier, const CorridorHit& hit,
                                             f32 current) noexcept;
    /// How much of a texel the corridor's surface covers there, zero to one.
    [[nodiscard]] f32 corridor_cover(const Modifier& modifier, const CorridorHit& hit, f64 x,
                                     f64 z) const noexcept;
    void write_corridor_material(const Modifier& modifier, Span<const CorridorSegment> segments,
                                 const TileCoord& coord, TerrainTile& tile) const noexcept;
    [[nodiscard]] Span<const BrushPoint> dabs_of(const Modifier& modifier) const noexcept;
    [[nodiscard]] static f32 brush_weight(const Modifier& modifier, Span<const BrushPoint> dabs,
                                          f64 x, f64 z) noexcept;
    [[nodiscard]] u64 hash_ground(const TileCoord& coord) const noexcept;
    [[nodiscard]] u64 hash_points(u64 key, const Modifier& modifier) const noexcept;
    [[nodiscard]] static u64 hash_segments(u64 key, Span<const CorridorSegment> segments) noexcept;
    [[nodiscard]] u64 hash_grids(u64 key, const Modifier& modifier) const noexcept;
    [[nodiscard]] u32 halo_samples(const TileCoord& coord) const noexcept;
    [[nodiscard]] Expected<Padded, Error> generate(Allocator& allocator, const TileCoord& coord,
                                                   u32 pad) const noexcept;
    void apply(const Modifier& modifier, u32 index, const Near& near, const TileCoord& coord,
               Padded& grid) const noexcept;
    /// The modifier's contribution at one position, in metres, and the weight it carries there.
    [[nodiscard]] f32 contribution(const Modifier& modifier, u32 index, const Near& near, f64 x,
                                   f64 z, f32 current) const noexcept;
    void write_material(const Modifier& modifier, const Near& near, const TileCoord& coord,
                        TerrainTile& tile) const noexcept;
    void write_brush_material(const Modifier& modifier, Span<const BrushPoint> dabs,
                              const TileCoord& coord, TerrainTile& tile) const noexcept;
    /// Blend each sample toward its four neighbours' mean, once per declared pass: an erosion
    /// modifier, or a smooth brush.
    void diffuse(const Modifier& modifier, Span<const BrushPoint> dabs, const TileCoord& coord,
                 Padded& grid) const noexcept;
    [[nodiscard]] static f32 diffusion_weight(const Modifier& modifier, Span<const BrushPoint> dabs,
                                              f64 x, f64 z) noexcept;
    [[nodiscard]] f64 sample_x(const TileCoord& coord, const Padded& grid, u32 i) const noexcept;
    [[nodiscard]] f64 sample_z(const TileCoord& coord, const Padded& grid, u32 j) const noexcept;

    TileLayout layout_;
    u64 seed_;
    TerrainGenerator generator_;
    Array<Modifier> modifiers_;
    Array<TerrainPoint> points_;
    Array<f32> point_heights_;
    Array<f32> samples_;
    Array<BrushPoint> dabs_;
    struct Grid {
        HeightmapView view;
        u64 content = 0;
    };
    Array<Grid> grids_;
    Array<u16> decorations_;  ///< layer in the low byte, suppression flag in bit 8
};

}  // namespace cy::terrain
