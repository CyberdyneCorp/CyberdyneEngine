// The modifier stack: the generator, the fold, the declared halo, the derivation key and the cook
// that flattens it. M10 task 2.2.

#include <cy/terrain/material.h>
#include <cy/terrain/stack.h>

#include <algorithm>
#include <bit>
#include <cmath>

namespace cy::terrain {
namespace {

[[nodiscard]] f32 clamp_f32(f32 value, f32 low, f32 high) noexcept {
    if (value < low) {
        return low;
    }
    return (value > high) ? high : value;
}

[[nodiscard]] i64 ifloor(f64 value) noexcept {
    return static_cast<i64>(std::floor(value));
}

[[nodiscard]] f32 smooth(f32 t) noexcept {
    return t * t * (3.0F - (2.0F * t));
}

/// The stream one modifier draws from. `substream` keyed by the modifier's INDEX IN THE STACK —
/// a stable identifier of the modifier — then `draw` keyed by the lattice point. The M10 spike's
/// fourth condition, applied to terrain: never a traversal counter.
[[nodiscard]] determinism::RandomStream modifier_stream(u64 seed, u64 index) noexcept {
    const determinism::StreamId root = determinism::stream_id("terrain.stack.modifier");
    return {seed, determinism::substream(root, index), determinism::StreamPurpose::Authoritative};
}

/// The stream a noise modifier draws from: its own seed when it carries one, so its hills stay put
/// when the stack around it is reordered, and its position otherwise.
[[nodiscard]] determinism::RandomStream noise_stream(u64 seed, const Modifier& modifier,
                                                     u32 index) noexcept {
    if (modifier.seed == 0) {
        return modifier_stream(seed, static_cast<u64>(index) + 1);
    }
    const determinism::StreamId root = determinism::stream_id("terrain.stack.noise.seeded");
    return {seed, determinism::substream(root, modifier.seed),
            determinism::StreamPurpose::Authoritative};
}

/// How many passes over its neighbours a modifier runs. Zero for one whose effect at a position is
/// a function of that position alone, which therefore needs no halo.
[[nodiscard]] u32 neighbourhood_passes(const Modifier& modifier) noexcept {
    if (modifier.kind == ModifierKind::Erosion) {
        return modifier.iterations;
    }
    if (modifier.kind == ModifierKind::Brush && modifier.brush == BrushOp::Smooth) {
        return (modifier.iterations == 0) ? kBrushSmoothPasses : modifier.iterations;
    }
    return 0;
}

[[nodiscard]] f32 lattice(const determinism::RandomStream& stream, i64 x, i64 z,
                          u64 octave) noexcept {
    const u64 packed = (static_cast<u64>(static_cast<u32>(static_cast<i32>(x))) << 32U) |
                       static_cast<u64>(static_cast<u32>(static_cast<i32>(z)));
    return stream.unit_float(determinism::SimulationPoint{}, packed, octave);
}

/// Value noise at one position, for one octave.
[[nodiscard]] f32 value_noise(const determinism::RandomStream& stream, f64 x, f64 z, f64 period,
                              u64 octave) noexcept {
    const f64 lx = x / period;
    const f64 lz = z / period;
    const i64 x0 = ifloor(lx);
    const i64 z0 = ifloor(lz);
    const f32 fx = smooth(static_cast<f32>(lx - static_cast<f64>(x0)));
    const f32 fz = smooth(static_cast<f32>(lz - static_cast<f64>(z0)));
    const f32 v00 = lattice(stream, x0, z0, octave);
    const f32 v10 = lattice(stream, x0 + 1, z0, octave);
    const f32 v01 = lattice(stream, x0, z0 + 1, octave);
    const f32 v11 = lattice(stream, x0 + 1, z0 + 1, octave);
    return (((v00 * (1.0F - fx)) + (v10 * fx)) * (1.0F - fz)) +
           (((v01 * (1.0F - fx)) + (v11 * fx)) * fz);
}

[[nodiscard]] bool is_corridor(const Modifier& modifier) noexcept {
    return modifier.kind == ModifierKind::RoadSpline || modifier.kind == ModifierKind::RiverCarve;
}

[[nodiscard]] bool is_roadbed(const Modifier& modifier) noexcept {
    return modifier.kind == ModifierKind::RoadSpline && modifier.profile == RoadProfile::Roadbed;
}

/// Where a roadbed's surface starts to wear, as a fraction of half its width.
constexpr f64 kRoadWearFrom = 0.6;

/// How far from its line a corridor writes anything. Its material is written over its width,
/// whatever radius was declared for its height.
[[nodiscard]] f64 corridor_reach(const Modifier& modifier) noexcept {
    return std::max(static_cast<f64>(modifier.radius), static_cast<f64>(modifier.period) * 0.5);
}

/// Whether a corridor's bounds decide anything its segments do not: a declared radius narrower than
/// the corridor cuts its height off at the bounds.
[[nodiscard]] bool bounds_matter(const Modifier& modifier) noexcept {
    return !is_corridor(modifier) || modifier.radius < modifier.period * 0.5F;
}

}  // namespace

const char* modifier_kind_name(ModifierKind kind) noexcept {
    switch (kind) {
        case ModifierKind::Noise:
            return "noise";
        case ModifierKind::Erosion:
            return "erosion";
        case ModifierKind::RoadSpline:
            return "road-spline";
        case ModifierKind::RiverCarve:
            return "river-carve";
        case ModifierKind::Flatten:
            return "flatten";
        case ModifierKind::Crater:
            return "crater";
        case ModifierKind::Sculpt:
            return "sculpt";
        case ModifierKind::Hole:
            return "hole";
        case ModifierKind::Brush:
            return "brush";
        case ModifierKind::Heightmap:
            return "heightmap";
    }
    return "unknown";
}

const char* brush_op_name(BrushOp op) noexcept {
    switch (op) {
        case BrushOp::Raise:
            return "raise";
        case BrushOp::Lower:
            return "lower";
        case BrushOp::Smooth:
            return "smooth";
        case BrushOp::Flatten:
            return "flatten";
        case BrushOp::Paint:
            return "paint";
        case BrushOp::Hole:
            return "hole";
    }
    return "unknown";
}

f32 brush_falloff(f32 distance, f32 radius, f32 falloff) noexcept {
    if (!(radius > 0.0F) || !(distance < radius)) {
        return 0.0F;
    }
    const f32 hard = radius * (1.0F - clamp_f32(falloff, 0.0F, 1.0F));
    if (distance <= hard) {
        return 1.0F;
    }
    return smooth(clamp_f32((radius - distance) / (radius - hard), 0.0F, 1.0F));
}

TerrainBounds modifier_reach(const Modifier& modifier) noexcept {
    return modifier.bounds.expanded(static_cast<f64>(modifier.radius));
}

ModifierStack::ModifierStack(Allocator& allocator, const TileLayout& layout, u64 seed) noexcept
    : layout_(layout),
      seed_(seed),
      modifiers_(allocator),
      points_(allocator),
      point_heights_(allocator),
      samples_(allocator),
      dabs_(allocator),
      grids_(allocator),
      decorations_(allocator) {}

Expected<u32, Error> ModifierStack::add(const Modifier& modifier) noexcept {
    if (Status pushed = modifiers_.push_back(modifier); !pushed) {
        return make_unexpected(pushed.error());
    }
    return static_cast<u32>(modifiers_.size() - 1);
}

Status ModifierStack::insert_at(u32 index, const Modifier& modifier) noexcept {
    if (index > modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: that position is past the end of the stack");
    }
    if (Status pushed = modifiers_.push_back(modifier); !pushed) {
        return pushed;
    }
    Span<Modifier> span = modifiers_.span();
    for (usize slot = span.size() - 1; slot > index; --slot) {
        const Modifier moved = span[slot - 1];
        span[slot - 1] = span[slot];
        span[slot] = moved;
    }
    return ok();
}

Status ModifierStack::move(u32 from, u32 to) noexcept {
    if (from >= modifiers_.size() || to >= modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: no such modifier");
    }
    Span<Modifier> span = modifiers_.span();
    const Modifier moving = span[from];
    if (from < to) {
        for (u32 slot = from; slot < to; ++slot) {
            span[slot] = span[slot + 1];
        }
    } else {
        for (u32 slot = from; slot > to; --slot) {
            span[slot] = span[slot - 1];
        }
    }
    span[to] = moving;
    return ok();
}

Status ModifierStack::set_enabled(u32 index, bool enabled) noexcept {
    if (index >= modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: no such modifier");
    }
    modifiers_[index].enabled = enabled;
    return ok();
}

Status ModifierStack::edit(u32 index, const Modifier& modifier) noexcept {
    if (index >= modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: no such modifier");
    }
    // The pool ranges are the stack's bookkeeping, not the caller's: an edit that carried a stale
    // `first_point` would silently point a road at another road's spline.
    Modifier updated = modifier;
    updated.first_point = modifiers_[index].first_point;
    updated.point_count = modifiers_[index].point_count;
    updated.first_height = modifiers_[index].first_height;
    updated.first_sample = modifiers_[index].first_sample;
    updated.stamp_edge = modifiers_[index].stamp_edge;
    updated.first_dab = modifiers_[index].first_dab;
    updated.dab_count = modifiers_[index].dab_count;
    updated.heightmap = modifiers_[index].heightmap;
    modifiers_[index] = updated;
    return ok();
}

Status ModifierStack::add_spline(u32 index, Span<const TerrainPoint> points) noexcept {
    if (index >= modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: no such modifier");
    }
    const auto first = static_cast<u32>(points_.size());
    if (Status appended = points_.append(points); !appended) {
        return appended;
    }
    modifiers_[index].first_point = first;
    modifiers_[index].point_count = static_cast<u32>(points.size());
    return ok();
}

Status ModifierStack::add_road(u32 index, Span<const RoadPoint> points) noexcept {
    if (index >= modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: no such modifier");
    }
    Modifier& modifier = modifiers_[index];
    if (!is_roadbed(modifier) || points.size() < 2 || !(modifier.period > 0.0F) ||
        !(modifier.shoulder >= 0.0F)) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a road's line belongs to a roadbed with a width, and has two points");
    }
    const auto first_point = static_cast<u32>(points_.size());
    const auto first_height = static_cast<u32>(point_heights_.size());
    TerrainBounds bounds{points[0].x, points[0].z, points[0].x, points[0].z};
    for (const RoadPoint& at : points) {
        bounds.min_x = std::min(bounds.min_x, at.x);
        bounds.min_z = std::min(bounds.min_z, at.z);
        bounds.max_x = std::max(bounds.max_x, at.x);
        bounds.max_z = std::max(bounds.max_z, at.z);
        if (Status pushed = points_.push_back(TerrainPoint{at.x, at.z}); !pushed) {
            return pushed;
        }
        if (Status pushed = point_heights_.push_back(at.height); !pushed) {
            return pushed;
        }
    }
    modifier.first_point = first_point;
    modifier.first_height = first_height;
    modifier.point_count = static_cast<u32>(points.size());
    modifier.bounds = bounds;
    modifier.radius = (modifier.period * 0.5F) + modifier.shoulder;
    return ok();
}

Status ModifierStack::add_sculpt(u32 index, u32 edge, Span<const f32> offsets) noexcept {
    if (index >= modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: no such modifier");
    }
    if (edge < 2 || offsets.size() != static_cast<usize>(edge) * edge) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a sculpt stamp is edge x edge offsets over the modifier's bounds");
    }
    const auto first = static_cast<u32>(samples_.size());
    if (Status appended = samples_.append(offsets); !appended) {
        return appended;
    }
    modifiers_[index].first_sample = first;
    modifiers_[index].stamp_edge = edge;
    return ok();
}

Status ModifierStack::add_brush(u32 index, Span<const BrushPoint> dabs) noexcept {
    if (index >= modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: no such modifier");
    }
    if (modifiers_[index].kind != ModifierKind::Brush || dabs.empty()) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: brush dabs belong to a brush modifier and there must be one");
    }
    TerrainBounds bounds{dabs[0].x, dabs[0].z, dabs[0].x, dabs[0].z};
    for (const BrushPoint& dab : dabs) {
        if (!std::isfinite(dab.x) || !std::isfinite(dab.z) || !std::isfinite(dab.pressure) ||
            dab.pressure < 0.0F || dab.pressure > 1.0F) {
            return fail(ErrorCode::InvalidArgument,
                        "terrain: a brush dab needs a finite position and a pressure in [0, 1]");
        }
        bounds.min_x = (dab.x < bounds.min_x) ? dab.x : bounds.min_x;
        bounds.min_z = (dab.z < bounds.min_z) ? dab.z : bounds.min_z;
        bounds.max_x = (dab.x > bounds.max_x) ? dab.x : bounds.max_x;
        bounds.max_z = (dab.z > bounds.max_z) ? dab.z : bounds.max_z;
    }
    const auto first = static_cast<u32>(dabs_.size());
    if (Status appended = dabs_.append(dabs); !appended) {
        return appended;
    }
    modifiers_[index].first_dab = first;
    modifiers_[index].dab_count = static_cast<u32>(dabs.size());
    modifiers_[index].bounds = bounds;
    return ok();
}

Status ModifierStack::add_heightmap(u32 index, const HeightmapView& grid, u64 content) noexcept {
    if (index >= modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: no such modifier");
    }
    if (modifiers_[index].kind != ModifierKind::Heightmap || grid.edge < 2) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a height grid belongs to a heightmap modifier and has samples");
    }
    if (Status pushed = grids_.push_back(Grid{grid, content}); !pushed) {
        return pushed;
    }
    modifiers_[index].heightmap = static_cast<u32>(grids_.size());
    return ok();
}

f32 ModifierStack::brush_weight(const Modifier& modifier, f64 x, f64 z) const noexcept {
    return brush_weight(modifier, dabs_of(modifier), x, z);
}

Span<const BrushPoint> ModifierStack::dabs_of(const Modifier& modifier) const noexcept {
    return dabs_.span().subspan(modifier.first_dab, modifier.dab_count);
}

f32 ModifierStack::brush_weight(const Modifier& modifier, Span<const BrushPoint> dabs, f64 x,
                                f64 z) noexcept {
    if (modifier.kind != ModifierKind::Brush || !modifier_reach(modifier).contains(x, z)) {
        return 0.0F;
    }
    f32 best = 0.0F;
    for (const BrushPoint& dab : dabs) {
        const f64 dx = x - dab.x;
        const f64 dz = z - dab.z;
        const auto distance = static_cast<f32>(std::sqrt((dx * dx) + (dz * dz)));
        const f32 weight =
            brush_falloff(distance, modifier.radius, modifier.falloff) * dab.pressure;
        best = (weight > best) ? weight : best;
    }
    return best;
}

Status ModifierStack::declare_decoration(u8 layer, bool suppresses) noexcept {
    for (u16& existing : decorations_.span()) {
        if (static_cast<u8>(existing & 0xFFU) == layer) {
            existing = static_cast<u16>(layer | (suppresses ? 0x100U : 0U));
            return ok();
        }
    }
    return decorations_.push_back(static_cast<u16>(layer | (suppresses ? 0x100U : 0U)));
}

bool ModifierStack::suppresses_foliage(u8 layer) const noexcept {
    for (const u16 entry : decorations_.span()) {
        if (static_cast<u8>(entry & 0xFFU) == layer) {
            return (entry & 0x100U) != 0;
        }
    }
    return false;
}

// --- Evaluation
// -----------------------------------------------------------------------------------

u32 ModifierStack::halo_samples(const TileCoord& coord) const noexcept {
    // A pass reads one sample in every direction, and a later modifier's passes read what an
    // earlier one's left, so K passes in total need K samples: the SUM over the stack. A smaller
    // halo produces a tile whose interior depends on where the tile boundary is — a seam, and the
    // local form of the spike's second condition.
    //
    // Only the modifiers that can reach this tile count, or a hundred smoothing strokes scattered
    // over a region would charge every tile for all of them. The cap bounds the grid; passes past
    // it reach the tile's edge only through more than `kTileQuads` successive averages, whose
    // weight there is below a stored height's precision for any stack of a few hundred passes.
    u32 total = 0;
    for (const Modifier& modifier : modifiers_.span()) {
        total += modifier.enabled ? std::min(neighbourhood_passes(modifier), kTileQuads) : 0U;
        total = std::min(total, kTileQuads);
    }
    const TerrainBounds area = tile_bounds(layout_, coord)
                                   .expanded(static_cast<f64>(total) *
                                             static_cast<f64>(layout_.sample_metres(coord.level)));
    u32 pad = 0;
    for (const Modifier& modifier : modifiers_.span()) {
        if (modifier.enabled && modifier_reach(modifier).overlaps(area)) {
            pad = std::min(pad + std::min(neighbourhood_passes(modifier), kTileQuads), kTileQuads);
        }
    }
    return pad;
}

Expected<ModifierStack::Padded, Error> ModifierStack::generate(Allocator& allocator,
                                                               const TileCoord& coord,
                                                               u32 pad) const noexcept {
    Padded grid(allocator);
    grid.pad = pad;
    grid.edge = kTileVerts + (2 * pad);
    if (Status sized = grid.heights.resize(static_cast<usize>(grid.edge) * grid.edge); !sized) {
        return make_unexpected(sized.error());
    }

    const determinism::RandomStream stream = modifier_stream(seed_, 0);
    for (u32 j = 0; j < grid.edge; ++j) {
        for (u32 i = 0; i < grid.edge; ++i) {
            const i64 sample_i = static_cast<i64>(i) - static_cast<i64>(pad);
            const i64 sample_j = static_cast<i64>(j) - static_cast<i64>(pad);
            const f64 spacing = layout_.tile_size(coord.level) / static_cast<f64>(kTileQuads);
            const f64 x =
                layout_.origin_x +
                (static_cast<f64>((static_cast<i64>(coord.x) * kTileQuads) + sample_i) * spacing);
            const f64 z =
                layout_.origin_z +
                (static_cast<f64>((static_cast<i64>(coord.z) * kTileQuads) + sample_j) * spacing);

            f32 height = generator_.base_height;
            f64 period = static_cast<f64>(generator_.period);
            f32 amplitude = generator_.amplitude;
            for (u32 octave = 0; octave < generator_.octaves; ++octave) {
                height += (value_noise(stream, x, z, period, octave) - 0.5F) * 2.0F * amplitude;
                period *= 0.5;
                amplitude *= 0.5F;
            }
            grid.at(i, j) = height;
        }
    }
    return grid;
}

ModifierStack::CorridorHit ModifierStack::closest(Span<const CorridorSegment> segments, f64 x,
                                                  f64 z) noexcept {
    CorridorHit best;
    for (const CorridorSegment& segment : segments) {
        const f64 dx = segment.to.x - segment.from.x;
        const f64 dz = segment.to.z - segment.from.z;
        const f64 length_squared = (dx * dx) + (dz * dz);
        f64 t = 0.0;
        if (length_squared > 0.0) {
            t = (((x - segment.from.x) * dx) + ((z - segment.from.z) * dz)) / length_squared;
            t = std::clamp(t, 0.0, 1.0);
        }
        const f64 px = segment.from.x + (dx * t);
        const f64 pz = segment.from.z + (dz * t);
        const f64 distance = std::sqrt(((x - px) * (x - px)) + ((z - pz) * (z - pz)));
        if (best.valid && distance >= best.distance) {
            continue;
        }
        best.valid = true;
        best.distance = distance;
        best.height =
            segment.from_height + ((segment.to_height - segment.from_height) * static_cast<f32>(t));
    }
    return best;
}

f32 ModifierStack::corridor_height(const Modifier& modifier, const CorridorHit& hit,
                                   f32 current) noexcept {
    const f64 half_width = static_cast<f64>(modifier.period) * 0.5;
    if (!hit.valid || half_width <= 0.0) {
        return current;
    }
    if (is_roadbed(modifier)) {
        const auto beyond = static_cast<f32>(hit.distance - half_width);
        if (beyond <= 0.0F) {
            return hit.height;
        }
        if (beyond >= modifier.shoulder) {
            return current;
        }
        return current + ((hit.height - current) * smooth(1.0F - (beyond / modifier.shoulder)));
    }
    if (hit.distance > half_width) {
        return current;
    }
    const f32 weight =
        smooth(clamp_f32(static_cast<f32>(1.0 - (hit.distance / half_width)), 0.0F, 1.0F));
    const f32 target =
        (modifier.kind == ModifierKind::RoadSpline) ? modifier.height : current + modifier.height;
    return current + ((target - current) * weight);
}

f32 ModifierStack::corridor_cover(const Modifier& modifier, const CorridorHit& hit, f64 x,
                                  f64 z) const noexcept {
    const f64 half_width = static_cast<f64>(modifier.period) * 0.5;
    if (!hit.valid) {
        return 0.0F;
    }
    if (!is_roadbed(modifier)) {
        return (hit.distance > half_width) ? 0.0F : 1.0F;
    }
    // Whole over the middle of the road, and worn away from there to a little way into the
    // shoulder.
    const f64 inner = half_width * kRoadWearFrom;
    const f64 outer =
        half_width + std::min(static_cast<f64>(modifier.shoulder), half_width - inner);
    const f32 across = clamp_f32(static_cast<f32>((hit.distance - inner) / (outer - inner)),  //
                                 0.0F, 1.0F);
    if (across <= 0.0F || across >= 1.0F) {
        return (across <= 0.0F) ? 1.0F : 0.0F;
    }
    // Two sizes of wear, keyed by the place alone, so a road wears the same wherever it stands in
    // the stack and two tiles agree about it. `across * (1 - across)` leaves both ends where they
    // are.
    const determinism::RandomStream stream{seed_, determinism::stream_id("terrain.stack.road.wear"),
                                           determinism::StreamPurpose::Authoritative};
    const f64 period = static_cast<f64>(modifier.period) * 0.75;
    const f32 wear = (value_noise(stream, x, z, period, 0) * 1.2F) +
                     (value_noise(stream, x, z, period * 0.3, 1) * 0.8F) - 1.0F;
    return 1.0F - smooth(across + (wear * across * (1.0F - across)));
}

f32 ModifierStack::contribution(const Modifier& modifier, u32 index, const Near& near, f64 x, f64 z,
                                f32 current) const noexcept {
    const TerrainBounds reach = modifier_reach(modifier);
    if (!reach.contains(x, z)) {
        return current;
    }
    switch (modifier.kind) {
        case ModifierKind::Noise: {
            const determinism::RandomStream stream = noise_stream(seed_, modifier, index);
            f32 total = 0.0F;
            f64 period = static_cast<f64>(modifier.period);
            f32 amplitude = modifier.amplitude;
            for (u32 octave = 0; octave < modifier.iterations; ++octave) {
                total += (value_noise(stream, x, z, period, octave) - 0.5F) * 2.0F * amplitude;
                period *= 0.5;
                amplitude *= 0.5F;
            }
            return current + total;
        }
        case ModifierKind::Flatten: {
            if (!modifier.bounds.contains(x, z)) {
                return current;
            }
            return modifier.height;
        }
        case ModifierKind::Crater: {
            const f64 centre_x = (modifier.bounds.min_x + modifier.bounds.max_x) * 0.5;
            const f64 centre_z = (modifier.bounds.min_z + modifier.bounds.max_z) * 0.5;
            const f64 radius = (modifier.bounds.max_x - modifier.bounds.min_x) * 0.5;
            if (radius <= 0.0) {
                return current;
            }
            const f64 dx = (x - centre_x) / radius;
            const f64 dz = (z - centre_z) / radius;
            const f64 distance = std::sqrt((dx * dx) + (dz * dz));
            if (distance >= 1.0) {
                return current;
            }
            return current + (modifier.amplitude * smooth(static_cast<f32>(1.0 - distance)));
        }
        case ModifierKind::Sculpt: {
            if (modifier.stamp_edge < 2 || !modifier.bounds.contains(x, z)) {
                return current;
            }
            const f64 span_x = modifier.bounds.max_x - modifier.bounds.min_x;
            const f64 span_z = modifier.bounds.max_z - modifier.bounds.min_z;
            const auto edge = static_cast<f64>(modifier.stamp_edge - 1);
            const auto si = static_cast<u32>(
                clamp_f32(static_cast<f32>(((x - modifier.bounds.min_x) / span_x * edge) + 0.5),
                          0.0F, static_cast<f32>(edge)));
            const auto sj = static_cast<u32>(
                clamp_f32(static_cast<f32>(((z - modifier.bounds.min_z) / span_z * edge) + 0.5),
                          0.0F, static_cast<f32>(edge)));
            const usize offset =
                modifier.first_sample + (static_cast<usize>(sj) * modifier.stamp_edge) + si;
            if (offset >= samples_.size()) {
                return current;
            }
            // ADDED over whatever is beneath. That is what makes an erosion pass inserted below a
            // sculpt reapply the sculpt rather than erase it.
            return current + (samples_[offset] * modifier.amplitude);
        }
        case ModifierKind::RoadSpline:
        case ModifierKind::RiverCarve:
            return corridor_height(modifier, closest(near.segments, x, z), current);
        case ModifierKind::Brush: {
            const f32 weight =
                clamp_f32(modifier.amplitude, 0.0F, 1.0F) * brush_weight(modifier, near.dabs, x, z);
            switch (modifier.brush) {
                case BrushOp::Raise:
                    return current + (kBrushReliefMetres * weight);
                case BrushOp::Lower:
                    return current - (kBrushReliefMetres * weight);
                case BrushOp::Flatten:
                    return current + ((modifier.height - current) * weight);
                case BrushOp::Smooth:
                case BrushOp::Paint:
                case BrushOp::Hole:
                    return current;
            }
            return current;
        }
        case ModifierKind::Heightmap: {
            if (modifier.heightmap == 0 || !(modifier.period > 0.0F)) {
                return current;
            }
            const auto span = static_cast<f64>(modifier.period);
            return grids_[modifier.heightmap - 1].view.sample((x - layout_.origin_x) / span,
                                                              (z - layout_.origin_z) / span);
        }
        case ModifierKind::Erosion:
        case ModifierKind::Hole:
            // Handled in `apply()`: one reads a neighbourhood and the other writes no height.
            return current;
    }
    return current;
}

f64 ModifierStack::sample_x(const TileCoord& coord, const Padded& grid, u32 i) const noexcept {
    const f64 spacing = layout_.tile_size(coord.level) / static_cast<f64>(kTileQuads);
    const i64 sample = static_cast<i64>(i) - static_cast<i64>(grid.pad);
    return layout_.origin_x +
           (static_cast<f64>((static_cast<i64>(coord.x) * kTileQuads) + sample) * spacing);
}

f64 ModifierStack::sample_z(const TileCoord& coord, const Padded& grid, u32 j) const noexcept {
    const f64 spacing = layout_.tile_size(coord.level) / static_cast<f64>(kTileQuads);
    const i64 sample = static_cast<i64>(j) - static_cast<i64>(grid.pad);
    return layout_.origin_z +
           (static_cast<f64>((static_cast<i64>(coord.z) * kTileQuads) + sample) * spacing);
}

f32 ModifierStack::diffusion_weight(const Modifier& modifier, Span<const BrushPoint> dabs, f64 x,
                                    f64 z) noexcept {
    const f32 strength = clamp_f32(modifier.amplitude, 0.0F, 1.0F);
    if (modifier.kind == ModifierKind::Brush) {
        return strength * brush_weight(modifier, dabs, x, z);
    }
    return modifier_reach(modifier).contains(x, z) ? strength : 0.0F;
}

void ModifierStack::diffuse(const Modifier& modifier, Span<const BrushPoint> dabs,
                            const TileCoord& coord, Padded& grid) const noexcept {
    // Every declared pass, to completion of the declared program rather than to a budget — the
    // spike's third condition — and JACOBI rather than an in-place sweep: every sample of a pass
    // reads the previous pass's neighbours, so a pass reaches exactly one sample. A sweep that read
    // its own output would carry a value the whole length of the scan, and two tiles scanning from
    // different origins would disagree on the edge they share. Two rows of originals are all a pass
    // needs to keep.
    constexpr u32 kMaxEdge = kTileVerts + (2 * kTileQuads);
    if (grid.edge < 3 || grid.edge > kMaxEdge) {
        return;
    }
    f32 above[kMaxEdge];
    f32 row[kMaxEdge];
    const u32 passes = neighbourhood_passes(modifier);
    // A sample weighs the same in every pass. Without the memory to keep it, it is worked out
    // again.
    const bool keeps = grid.weights.resize(grid.heights.size()).has_value();
    for (u32 pass = 0; pass < passes; ++pass) {
        for (u32 i = 0; i < grid.edge; ++i) {
            above[i] = grid.at(i, 0);
        }
        for (u32 j = 1; j + 1 < grid.edge; ++j) {
            for (u32 i = 0; i < grid.edge; ++i) {
                row[i] = grid.at(i, j);
            }
            const f64 z = sample_z(coord, grid, j);
            for (u32 i = 1; i + 1 < grid.edge; ++i) {
                const usize sample = (static_cast<usize>(j) * grid.edge) + i;
                const f32 weight =
                    keeps && pass > 0
                        ? grid.weights[sample]
                        : diffusion_weight(modifier, dabs, sample_x(coord, grid, i), z);
                if (keeps) {
                    grid.weights[sample] = weight;
                }
                if (weight <= 0.0F) {
                    continue;
                }
                const f32 mean = (row[i - 1] + row[i + 1] + above[i] + grid.at(i, j + 1)) * 0.25F;
                grid.at(i, j) = row[i] + ((mean - row[i]) * weight);
            }
            for (u32 i = 0; i < grid.edge; ++i) {
                above[i] = row[i];
            }
        }
    }
}

void ModifierStack::apply(const Modifier& modifier, u32 index, const Near& near,
                          const TileCoord& coord, Padded& grid) const noexcept {
    if (neighbourhood_passes(modifier) > 0) {
        diffuse(modifier, near.dabs, coord, grid);
        return;
    }
    // Neither a hole nor a painted layer changes a height; `write_material()` writes them.
    const bool brush_material =
        modifier.kind == ModifierKind::Brush &&
        (modifier.brush == BrushOp::Paint || modifier.brush == BrushOp::Hole);
    if (modifier.kind == ModifierKind::Hole || brush_material) {
        return;
    }
    for (u32 j = 0; j < grid.edge; ++j) {
        const f64 z = sample_z(coord, grid, j);
        for (u32 i = 0; i < grid.edge; ++i) {
            grid.at(i, j) =
                contribution(modifier, index, near, sample_x(coord, grid, i), z, grid.at(i, j));
        }
    }
}

void ModifierStack::write_brush_material(const Modifier& modifier, Span<const BrushPoint> dabs,
                                         const TileCoord& coord, TerrainTile& tile) const noexcept {
    const f32 strength = clamp_f32(modifier.amplitude, 0.0F, 1.0F);
    for (u32 j = 0; j < kTileTexels; ++j) {
        for (u32 i = 0; i < kTileTexels; ++i) {
            const TerrainPoint at = sample_position(layout_, coord, i, j);
            const f32 weight = brush_weight(modifier, dabs, at.x, at.z);
            if (weight <= 0.0F) {
                continue;
            }
            if (modifier.brush == BrushOp::Hole) {
                tile.set_hole(i, j, true);
            } else {
                paint_texel(tile.texel(i, j), modifier.layer, strength * weight);
            }
        }
    }
}

void ModifierStack::write_corridor_material(const Modifier& modifier,
                                            Span<const CorridorSegment> segments,
                                            const TileCoord& coord,
                                            TerrainTile& tile) const noexcept {
    // A texel is drawn over its whole quad, so a roadbed is asked at the quad's middle. A crowned
    // road is asked at the quad's first corner, as documents that hold one were.
    const f64 middle =
        is_roadbed(modifier) ? layout_.tile_size(coord.level) / (2.0 * kTileQuads) : 0.0;
    for (u32 j = 0; j < kTileTexels; ++j) {
        for (u32 i = 0; i < kTileTexels; ++i) {
            TerrainPoint at = sample_position(layout_, coord, i, j);
            at.x += middle;
            at.z += middle;
            const f32 cover = corridor_cover(modifier, closest(segments, at.x, at.z), at.x, at.z);
            if (cover <= 0.0F) {
                continue;
            }
            // The decoration's own layer. "the road SHALL blend into the terrain material and
            // suppress foliage placement along its width" — the suppression half is the declared
            // decoration, asked through `suppresses_foliage()`.
            MaterialTexel& texel = tile.texel(i, j);
            if (cover < 1.0F) {
                paint_texel(texel, modifier.layer, cover);
                continue;
            }
            texel = MaterialTexel{};
            texel.layer[0] = modifier.layer;
            texel.weight[0] = 255;
        }
    }
}

void ModifierStack::write_material(const Modifier& modifier, const Near& near,
                                   const TileCoord& coord, TerrainTile& tile) const noexcept {
    if (modifier.kind == ModifierKind::Brush) {
        if (modifier.brush == BrushOp::Paint || modifier.brush == BrushOp::Hole) {
            write_brush_material(modifier, near.dabs, coord, tile);
        }
        return;
    }
    if (is_corridor(modifier)) {
        write_corridor_material(modifier, near.segments, coord, tile);
        return;
    }
    if (modifier.kind != ModifierKind::Hole) {
        return;
    }
    for (u32 j = 0; j < kTileTexels; ++j) {
        for (u32 i = 0; i < kTileTexels; ++i) {
            const TerrainPoint at = sample_position(layout_, coord, i, j);
            if (modifier.bounds.contains(at.x, at.z)) {
                tile.set_hole(i, j, true);
            }
        }
    }
}

TerrainBounds ModifierStack::read_area(const TileCoord& coord, u32 pad) const noexcept {
    return tile_bounds(layout_, coord)
        .expanded(static_cast<f64>(pad + 1) * static_cast<f64>(layout_.sample_metres(coord.level)));
}

bool ModifierStack::touches(const Modifier& modifier, const TerrainBounds& area) noexcept {
    if (!is_corridor(modifier)) {
        return modifier_reach(modifier).overlaps(area);
    }
    return modifier.bounds.expanded(corridor_reach(modifier)).overlaps(area);
}

Status ModifierStack::reaching_dabs(const Modifier& modifier, const TerrainBounds& area,
                                    ReachingModifier& entry, Reaching& out) const noexcept {
    entry.first_dab = static_cast<u32>(out.dabs.size());
    const TerrainBounds near = area.expanded(static_cast<f64>(modifier.radius));
    for (const BrushPoint& dab : dabs_of(modifier)) {
        if (!near.contains(dab.x, dab.z)) {
            continue;
        }
        if (Status pushed = out.dabs.push_back(dab); !pushed) {
            return pushed;
        }
        ++entry.dab_count;
    }
    return ok();
}

Status ModifierStack::reaching_segments(const Modifier& modifier, const TerrainBounds& area,
                                        ReachingModifier& entry, Reaching& out) const noexcept {
    entry.first_segment = static_cast<u32>(out.segments.size());
    if (!is_corridor(modifier)) {
        return ok();
    }
    const TerrainBounds near = area.expanded(corridor_reach(modifier));
    const Span<const TerrainPoint> points =
        points_.span().subspan(modifier.first_point, modifier.point_count);
    const Span<const f32> heights =
        is_roadbed(modifier)
            ? point_heights_.span().subspan(modifier.first_height, modifier.point_count)
            : Span<const f32>();
    for (usize index = 1; index < points.size(); ++index) {
        const TerrainPoint& a = points[index - 1];
        const TerrainPoint& b = points[index];
        const TerrainBounds bounds{std::min(a.x, b.x), std::min(a.z, b.z), std::max(a.x, b.x),
                                   std::max(a.z, b.z)};
        if (!bounds.overlaps(near)) {
            continue;
        }
        const bool sloped = !heights.empty();
        const CorridorSegment segment{a, b, sloped ? heights[index - 1] : 0.0F,
                                      sloped ? heights[index] : 0.0F};
        if (Status pushed = out.segments.push_back(segment); !pushed) {
            return pushed;
        }
        ++entry.segment_count;
    }
    return ok();
}

Expected<ModifierStack::Reaching, Error> ModifierStack::reaching(
    Allocator& allocator, const TerrainBounds& area) const noexcept {
    Reaching out(allocator);
    for (u32 index = 0; index < modifiers_.size(); ++index) {
        const Modifier& modifier = modifiers_[index];
        if (!modifier.enabled || !touches(modifier, area)) {
            continue;
        }
        ReachingModifier entry;
        entry.index = index;
        if (Status found = reaching_dabs(modifier, area, entry, out); !found) {
            return make_unexpected(found.error());
        }
        if (Status found = reaching_segments(modifier, area, entry, out); !found) {
            return make_unexpected(found.error());
        }
        const bool elsewhere = (modifier.kind == ModifierKind::Brush && entry.dab_count == 0) ||
                               (is_corridor(modifier) && entry.segment_count == 0);
        if (elsewhere) {
            continue;
        }
        if (Status pushed = out.modifiers.push_back(entry); !pushed) {
            return make_unexpected(pushed.error());
        }
    }
    return out;
}

Expected<TerrainTile, Error> ModifierStack::evaluate(Allocator& allocator,
                                                     const TileCoord& coord) const noexcept {
    const u32 pad = halo_samples(coord);
    Expected<Padded, Error> generated = generate(allocator, coord, pad);
    if (!generated) {
        return make_unexpected(generated.error());
    }
    Padded grid = std::move(generated.value());
    // Nothing writes outside its reach, so a modifier elsewhere costs this tile nothing, and
    // neither do the dabs of a long stroke that fell elsewhere.
    const Expected<Reaching, Error> found = reaching(allocator, read_area(coord, pad));
    if (!found) {
        return make_unexpected(found.error());
    }
    const Reaching& near = found.value();
    for (const ReachingModifier& entry : near.modifiers.span()) {
        apply(modifiers_[entry.index], entry.index, near.near(entry), coord, grid);
    }

    Expected<TerrainTile, Error> made =
        TerrainTile::create(allocator, layout_, coord, layout_.height_min);
    if (!made) {
        return made;
    }
    TerrainTile tile = std::move(made.value());
    for (u32 j = 0; j < kTileVerts; ++j) {
        for (u32 i = 0; i < kTileVerts; ++i) {
            tile.set_stored(i, j, quantise_height(layout_, grid.at(i + pad, j + pad)));
        }
    }
    for (const ReachingModifier& entry : near.modifiers.span()) {
        write_material(modifiers_[entry.index], near.near(entry), coord, tile);
    }
    tile.refresh_extent(layout_);
    tile.derivation_key = derivation_key(coord);
    return tile;
}

// --- Keys
// -----------------------------------------------------------------------------------------

namespace {

[[nodiscard]] u64 hash_f32(u64 key, f32 value) noexcept {
    return hash_combine(key, static_cast<u64>(std::bit_cast<u32>(value)));
}

[[nodiscard]] u64 hash_f64(u64 key, f64 value) noexcept {
    return hash_combine(key, std::bit_cast<u64>(value));
}

/// The numbers a modifier evaluates with, and its place where that decides what it draws.
[[nodiscard]] u64 hash_numbers(u64 key, const Modifier& modifier, u32 index) noexcept {
    key = hash_combine(key, static_cast<u64>(modifier.kind));
    if (modifier.kind == ModifierKind::Noise) {
        // What the noise is drawn from: see `noise_stream()`.
        key = hash_combine(key, modifier.seed);
        key = hash_combine(key, (modifier.seed == 0) ? index : 0U);
    }
    key = hash_f32(key, modifier.amplitude);
    key = hash_f32(key, modifier.period);
    key = hash_f32(key, modifier.height);
    key = hash_f32(key, modifier.radius);
    key = hash_combine(key, modifier.iterations);
    if (is_roadbed(modifier)) {
        key = hash_combine(key, static_cast<u64>(modifier.profile));
        key = hash_f32(key, modifier.shoulder);
    }
    return hash_combine(key, modifier.layer);
}

[[nodiscard]] u64 hash_bounds(u64 key, const TerrainBounds& bounds) noexcept {
    key = hash_f64(key, bounds.min_x);
    key = hash_f64(key, bounds.min_z);
    key = hash_f64(key, bounds.max_x);
    return hash_f64(key, bounds.max_z);
}

[[nodiscard]] u64 hash_brush(u64 key, const Modifier& modifier,
                             Span<const BrushPoint> dabs) noexcept {
    key = hash_combine(key, static_cast<u64>(modifier.brush));
    key = hash_f32(key, modifier.falloff);
    for (const BrushPoint& at : dabs) {
        key = hash_f64(key, at.x);
        key = hash_f64(key, at.z);
        key = hash_f32(key, at.pressure);
    }
    return key;
}

}  // namespace

u64 ModifierStack::hash_ground(const TileCoord& coord) const noexcept {
    u64 key = hash_integer(layout_.signature(), kTerrainHashSeed);
    key = hash_combine(key, tile_id_of(layout_, coord).value);
    key = hash_combine(key, seed_);
    key = hash_f32(key, generator_.period);
    key = hash_f32(key, generator_.amplitude);
    key = hash_combine(key, generator_.octaves);
    return hash_f32(key, generator_.base_height);
}

u64 ModifierStack::hash_points(u64 key, const Modifier& modifier) const noexcept {
    for (const TerrainPoint& at :
         points_.span().subspan(modifier.first_point, modifier.point_count)) {
        key = hash_f64(key, at.x);
        key = hash_f64(key, at.z);
    }
    if (is_roadbed(modifier)) {
        for (const f32 height :
             point_heights_.span().subspan(modifier.first_height, modifier.point_count)) {
            key = hash_f32(key, height);
        }
    }
    return key;
}

u64 ModifierStack::hash_segments(u64 key, Span<const CorridorSegment> segments) noexcept {
    for (const CorridorSegment& segment : segments) {
        key = hash_f64(key, segment.from.x);
        key = hash_f64(key, segment.from.z);
        key = hash_f64(key, segment.to.x);
        key = hash_f64(key, segment.to.z);
        key = hash_f32(key, segment.from_height);
        key = hash_f32(key, segment.to_height);
    }
    return key;
}

u64 ModifierStack::hash_grids(u64 key, const Modifier& modifier) const noexcept {
    if (modifier.heightmap != 0) {
        key = hash_combine(key, grids_[modifier.heightmap - 1].content);
    }
    const usize samples = static_cast<usize>(modifier.stamp_edge) * modifier.stamp_edge;
    for (const f32 sample : samples_.span().subspan(modifier.first_sample, samples)) {
        key = hash_f32(key, sample);
    }
    return key;
}

u64 ModifierStack::derivation_key(const TileCoord& coord) const noexcept {
    u64 key = hash_ground(coord);
    // In stack ORDER, and only the enabled ones: reordering changes the key, and so does disabling
    // one, because both change what the tile is.
    for (u32 index = 0; index < modifiers_.size(); ++index) {
        const Modifier& modifier = modifiers_[index];
        if (!modifier.enabled) {
            continue;
        }
        key = hash_numbers(key, modifier, index);
        key = hash_bounds(key, modifier.bounds);
        key = hash_points(key, modifier);
        key = hash_brush(key, modifier, dabs_of(modifier));
        key = hash_grids(key, modifier);
    }
    return key;
}

Expected<u64, Error> ModifierStack::evaluation_key(Allocator& allocator,
                                                   const TileCoord& coord) const noexcept {
    const u32 pad = halo_samples(coord);
    const Expected<Reaching, Error> found = reaching(allocator, read_area(coord, pad));
    if (!found) {
        return make_unexpected(found.error());
    }
    u64 key = hash_combine(hash_ground(coord), pad);
    for (const ReachingModifier& entry : found.value().modifiers.span()) {
        const Modifier& modifier = modifiers_[entry.index];
        key = hash_numbers(key, modifier, entry.index);
        const Near near = found.value().near(entry);
        // A stroke's bounds follow from its dabs, and a road's from its points, and both grow with
        // ones this tile never reads.
        if (modifier.kind != ModifierKind::Brush && bounds_matter(modifier)) {
            key = hash_bounds(key, modifier.bounds);
        }
        key = hash_segments(key, near.segments);
        key = hash_brush(key, modifier, near.dabs);
        key = hash_grids(key, modifier);
    }
    return key;
}

Status ModifierStack::dirty_tiles(u32 index, u8 level, Array<TileCoord>& out) const noexcept {
    if (index >= modifiers_.size()) {
        return fail(ErrorCode::OutOfRange, "terrain: no such modifier");
    }
    const TerrainBounds reach = modifier_reach(modifiers_[index]);
    const TileCoord low = tile_at(layout_, reach.min_x, reach.min_z, level);
    const TileCoord high = tile_at(layout_, reach.max_x, reach.max_z, level);
    for (i32 z = low.z; z <= high.z; ++z) {
        for (i32 x = low.x; x <= high.x; ++x) {
            if (Status pushed = out.push_back(TileCoord{x, z, level}); !pushed) {
                return pushed;
            }
        }
    }
    return ok();
}

Status ModifierStack::flatten(TerrainStore& out, i32 min_tile_x, i32 min_tile_z, i32 max_tile_x,
                              i32 max_tile_z, u8 level) const noexcept {
    for (i32 z = min_tile_z; z <= max_tile_z; ++z) {
        for (i32 x = min_tile_x; x <= max_tile_x; ++x) {
            Expected<TerrainTile, Error> tile = evaluate(out.allocator(), TileCoord{x, z, level});
            if (!tile) {
                return Status{make_unexpected(tile.error())};
            }
            if (Status inserted = out.insert(std::move(tile.value())); !inserted) {
                return inserted;
            }
        }
    }
    return ok();
}

}  // namespace cy::terrain
