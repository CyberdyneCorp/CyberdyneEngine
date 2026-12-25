// SPDX-License-Identifier: MIT
// Painted strokes into clusters of plants and grass. See painting.h.

#include <cy/foliage/painting.h>

#include <cy/core/determinism/random.h>
#include <cy/core/math/scalar.h>
#include <cy/core/memory/hash.h>
#include <cy/foliage/grass_cover.h>
#include <cy/terrain/stack.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <utility>

namespace cy::foliage {
namespace {

constexpr u64 kPaintHashSeed = 0x6379'7061'696e'7431ULL;
/// The furthest a cluster can be from the origin, in clusters: 2^20 of them is 16,000 km.
constexpr f64 kMaxClusterIndex = 1048576.0;
/// Cover under this is bare, so a brush's edge does not leave a blade a metre.
constexpr f32 kLeastGrassCover = 0.05F;
constexpr f64 kGrassCellMetres = 1.0;

/// One sample of one stroke reaching one cluster.
struct Touch {
    u64 order = 0;
    u32 stroke = 0;
    u32 dab = 0;
};

[[nodiscard]] bool earlier(const Touch& a, const Touch& b) noexcept {
    if (a.order != b.order) {
        return a.order < b.order;
    }
    return a.stroke != b.stroke ? a.stroke < b.stroke : a.dab < b.dab;
}

[[nodiscard]] u64 order_of(u32 x, u32 z) noexcept {
    return (static_cast<u64>(z) << 32U) | x;
}

[[nodiscard]] u64 mix(u64 key, f32 value) noexcept {
    return hash_combine(key, std::bit_cast<u32>(value));
}

[[nodiscard]] u64 species_key(u64 key, const PaintSpecies& species) noexcept {
    key = hash_combine(key, species.id.value);
    key = hash_combine(key, species.grass ? 1U : 0U);
    key = mix(key, species.spacing_metres);
    key = mix(key, species.scale_min);
    key = mix(key, species.scale_max);
    return mix(key, species.max_lean_degrees);
}

[[nodiscard]] u64 stroke_key(u64 key, const PaintStroke& stroke) noexcept {
    key = hash_combine(key, (static_cast<u64>(stroke.op) << 32U) | stroke.species);
    key = mix(key, stroke.radius);
    key = mix(key, stroke.falloff);
    key = mix(key, stroke.density);
    key = mix(key, stroke.limits.min_slope_degrees);
    key = mix(key, stroke.limits.max_slope_degrees);
    key = mix(key, stroke.limits.min_height);
    return mix(key, stroke.limits.max_height);
}

[[nodiscard]] bool finite_unit(f32 value) noexcept {
    return std::isfinite(value) && value >= 0.0F && value <= 1.0F;
}

[[nodiscard]] Status refuse(const char* message) noexcept {
    return fail(ErrorCode::InvalidArgument, message);
}

[[nodiscard]] Status validate_species(const PaintSpecies& species) noexcept {
    if (!species.id.is_valid()) {
        return refuse("painted foliage: a species has no name");
    }
    if (species.grass) {
        return ok();
    }
    if (!std::isfinite(species.spacing_metres) || species.spacing_metres < kMinPaintSpacing) {
        return refuse("painted foliage: a species' spacing is under a quarter of a metre");
    }
    if (!std::isfinite(species.scale_max) || !(species.scale_min > 0.0F) ||
        !(species.scale_max >= species.scale_min)) {
        return refuse("painted foliage: a species' scale range is empty");
    }
    if (!std::isfinite(species.max_lean_degrees) || species.max_lean_degrees < 0.0F ||
        species.max_lean_degrees > 30.0F) {
        return refuse("painted foliage: a species leans by more than 30 degrees");
    }
    return ok();
}

[[nodiscard]] Status validate_stroke(const PaintRequest& request,
                                     const PaintStroke& stroke) noexcept {
    const bool every = stroke.species == kEveryPaintSpecies && stroke.op == PaintOp::Erase;
    if (!every && stroke.species >= request.species.size()) {
        return refuse("painted foliage: a stroke names no species of the request");
    }
    if (!std::isfinite(stroke.radius) || !(stroke.radius > 0.0F)) {
        return refuse("painted foliage: a stroke's radius is not positive");
    }
    if (!finite_unit(stroke.falloff) || !finite_unit(stroke.density)) {
        return refuse("painted foliage: a stroke's falloff or density is outside 0 to 1");
    }
    if (!stroke.limits.is_valid()) {
        return refuse("painted foliage: a stroke's slope or height limits are the wrong way round");
    }
    if (stroke.first_dab > request.dabs.size() ||
        stroke.dab_count > request.dabs.size() - stroke.first_dab) {
        return refuse("painted foliage: a stroke's samples are not in the request");
    }
    return ok();
}

/// The clusters along one axis a sample reaches, clipped to the region. Empty when `first > last`.
struct Reach {
    u32 first = 1;
    u32 last = 0;
};

[[nodiscard]] Reach reach_of(f64 at, f64 radius, f64 extent) noexcept {
    const f64 low = math::max(at - radius, 0.0);
    const f64 high = math::min(at + radius, extent);
    if (!(low < high)) {
        return {};
    }
    const f64 last = math::min(std::ceil(high / kPaintClusterMetres) - 1.0, kMaxClusterIndex);
    return Reach{static_cast<u32>(low / kPaintClusterMetres), static_cast<u32>(last)};
}

/// Every (cluster, stroke, sample) that meets, sorted by cluster and then as painted.
[[nodiscard]] Status gather(const PaintRequest& request, f64 extent, Array<Touch>& out) noexcept {
    for (u32 index = 0; index < request.strokes.size(); ++index) {
        const PaintStroke& stroke = request.strokes[index];
        for (u32 at = stroke.first_dab; at < stroke.first_dab + stroke.dab_count; ++at) {
            const PaintDab& dab = request.dabs[at];
            const auto radius = static_cast<f64>(stroke.radius);
            const Reach x = reach_of(static_cast<f64>(dab.x), radius, extent);
            const Reach z = reach_of(static_cast<f64>(dab.z), radius, extent);
            if (x.first > x.last || z.first > z.last) {
                continue;
            }
            const usize added = usize{x.last - x.first + 1U} * (z.last - z.first + 1U);
            if (added > kMaxPaintTouches - out.size()) {
                return refuse("painted foliage: the strokes cover too much ground to evaluate");
            }
            for (u32 row = z.first; row <= z.last; ++row) {
                for (u32 column = x.first; column <= x.last; ++column) {
                    if (Status pushed = out.push_back(Touch{order_of(column, row), index, at});
                        !pushed) {
                        return pushed;
                    }
                }
            }
        }
    }
    std::ranges::sort(out, earlier);
    return ok();
}

enum class Refusal : u8 { None = 0, Slope, Height, Ground };

[[nodiscard]] Refusal refusal_of(const PaintLimits& limits, const GroundPoint& ground) noexcept {
    if (!ground.surface) {
        return Refusal::Ground;
    }
    if (ground.slope_degrees < limits.min_slope_degrees ||
        ground.slope_degrees > limits.max_slope_degrees) {
        return Refusal::Slope;
    }
    if (ground.height < limits.min_height || ground.height > limits.max_height) {
        return Refusal::Height;
    }
    return Refusal::None;
}

/// What the strokes say of one species at one place.
struct Painted {
    f32 density = 0.0F;
    /// The density the refused strokes would have given, and what refused the last of them.
    f32 refused_density = 0.0F;
    Refusal refusal = Refusal::None;

    [[nodiscard]] Refusal why_not(f32 draw) const noexcept {
        return draw < refused_density ? refusal : Refusal::None;
    }
};

/// One cluster's strokes over the ground.
class Canvas {
public:
    Canvas(const PaintRequest& request, Span<const Touch> touches,
           const RegionGround& ground) noexcept
        : request_(&request), touches_(touches), ground_(&ground) {}

    [[nodiscard]] const RegionGround& ground() const noexcept { return *ground_; }

    [[nodiscard]] bool names(u32 species) const noexcept {
        return std::ranges::any_of(touches_, [this, species](const Touch& touch) noexcept {
            const PaintStroke& stroke = request_->strokes[touch.stroke];
            return stroke.species == species && stroke.op == PaintOp::Paint;
        });
    }

    /// Fold the strokes in order over `species` at a place whose ground is `at`.
    [[nodiscard]] Painted fold(u32 species, f64 x, f64 z, const GroundPoint& at) const noexcept {
        Painted out;
        usize next = 0;
        while (next < touches_.size()) {
            const u32 index = touches_[next].stroke;
            const PaintStroke& stroke = request_->strokes[index];
            const bool applies = stroke.species == species || stroke.species == kEveryPaintSpecies;
            f32 coverage = 0.0F;
            for (; next < touches_.size() && touches_[next].stroke == index; ++next) {
                if (applies) {
                    coverage = math::max(
                        coverage, dab_weight(stroke, request_->dabs[touches_[next].dab], x, z));
                }
            }
            if (coverage > 0.0F) {
                apply(stroke, coverage, at, out);
            }
        }
        return out;
    }

private:
    [[nodiscard]] static f32 dab_weight(const PaintStroke& stroke, const PaintDab& dab, f64 x,
                                        f64 z) noexcept {
        const f64 dx = x - static_cast<f64>(dab.x);
        const f64 dz = z - static_cast<f64>(dab.z);
        const auto distance = static_cast<f32>(std::sqrt((dx * dx) + (dz * dz)));
        return terrain::brush_falloff(distance, stroke.radius, stroke.falloff) * dab.pressure;
    }

    static void apply(const PaintStroke& stroke, f32 coverage, const GroundPoint& at,
                      Painted& out) noexcept {
        const f32 amount = stroke.density * coverage;
        if (stroke.op == PaintOp::Erase) {
            out.density *= 1.0F - amount;
            out.refused_density *= 1.0F - amount;
            return;
        }
        const Refusal refusal = refusal_of(stroke.limits, at);
        if (refusal == Refusal::None) {
            out.density = math::max(out.density, amount);
        } else {
            out.refused_density = math::max(out.refused_density, amount);
            out.refusal = refusal;
        }
    }

    const PaintRequest* request_;
    Span<const Touch> touches_;
    const RegionGround* ground_;
};

void count(Refusal refusal, PaintCounts& counts) noexcept {
    switch (refusal) {
        case Refusal::None:
            break;
        case Refusal::Slope:
            ++counts.refused_slope;
            break;
        case Refusal::Height:
            ++counts.refused_height;
            break;
        case Refusal::Ground:
            ++counts.refused_ground;
            break;
    }
}

/// A plant before its cluster's height range is known.
struct Sprout {
    SpeciesId species;
    world::WorldVec3d position;
    f32 yaw = 0.0F;
    f32 scale = 0.0F;
    f32 lean_x = 0.0F;
    f32 lean_z = 0.0F;
    u8 variation = 0;
};

/// The candidates of one species whose place is inside `bounds`.
[[nodiscard]] Status sprout(const Canvas& canvas, u32 index, const PaintSpecies& species, u64 seed,
                            const ClusterBounds& bounds, Array<Sprout>& out,
                            PaintCounts& counts) noexcept {
    const determinism::RandomStream draws(
        seed, determinism::substream(determinism::stream_id(kPaintStream), species.id.value),
        determinism::StreamPurpose::Authoritative);
    const determinism::SimulationPoint point = generation_point();
    const auto spacing = static_cast<f64>(species.spacing_metres);
    const auto first = [&](f64 low) noexcept { return static_cast<u32>(low / spacing); };
    const f32 lean = species.max_lean_degrees * math::kDegToRad;
    for (u32 row = first(bounds.min_z); static_cast<f64>(row) * spacing < bounds.max_z; ++row) {
        for (u32 column = first(bounds.min_x); static_cast<f64>(column) * spacing < bounds.max_x;
             ++column) {
            const u64 cell = order_of(column, row);
            const f64 x = (static_cast<f64>(column) + draws.unit_double(point, cell, 0)) * spacing;
            const f64 z = (static_cast<f64>(row) + draws.unit_double(point, cell, 1)) * spacing;
            if (!bounds.contains(x, z)) {
                continue;
            }
            const f32 draw = draws.unit_float(point, cell, 2);
            const GroundPoint ground = canvas.ground().at(x, z);
            const Painted painted = canvas.fold(index, x, z, ground);
            if (!ground.surface || draw >= painted.density) {
                count(painted.why_not(draw), counts);
                continue;
            }
            Sprout plant;
            plant.species = species.id;
            plant.position = world::WorldVec3d{x, static_cast<f64>(ground.height), z};
            plant.yaw = draws.unit_float(point, cell, 3) * math::kTwoPi;
            plant.scale = draws.unit_float(point, cell, 4);
            plant.lean_x = ((draws.unit_float(point, cell, 5) * 2.0F) - 1.0F) * lean;
            plant.lean_z = ((draws.unit_float(point, cell, 6) * 2.0F) - 1.0F) * lean;
            plant.variation = static_cast<u8>(draws.below(256, point, cell, 7));
            if (Status pushed = out.push_back(plant); !pushed) {
                return pushed;
            }
            ++counts.grown;
        }
    }
    return ok();
}

/// A species' painted cover as the ground `cover_ground` reads.
class PaintedCover final : public GrassGround {
public:
    PaintedCover(const Canvas& canvas, u32 species) noexcept
        : canvas_(&canvas), species_(species) {}

    [[nodiscard]] GrassGroundSample at(f64 x, f64 z) const noexcept override {
        const GroundPoint ground = canvas_->ground().at(x, z);
        return GrassGroundSample{ground.height, canvas_->fold(species_, x, z, ground).density,
                                 ground.surface};
    }

private:
    const Canvas* canvas_;
    u32 species_;
};

/// Lay one species of grass over a cluster.
[[nodiscard]] Status lay_grass(const Canvas& canvas, u32 index, const PaintSpecies& species,
                               u64 seed, ClusterId id, const ClusterBounds& bounds, GrassField& out,
                               PaintCounts& counts) noexcept {
    GrassCoverRules rules;
    // A cell's draw is by its place in the cluster, so the cluster is part of the seed.
    rules.seed =
        determinism::substream(determinism::StreamId{seed ^ species.id.value}, id.value).value;
    rules.patch_decimetres = static_cast<u8>(kGrassCellMetres * 10.0);
    rules.min_cover = kLeastGrassCover;
    // The strokes' limits decide the slope.
    rules.full_slope_degrees = 88.0F;
    rules.max_slope_degrees = 89.0F;
    const Expected<GrassCoverReport, Error> laid =
        cover_ground(out, id, bounds, rules, PaintedCover(canvas, index));
    if (!laid) {
        return make_unexpected(laid.error());
    }
    counts.grown += laid->placed;
    constexpr auto kCells = static_cast<u32>(kPaintClusterMetres / kGrassCellMetres);
    for (u32 row = 0; row < kCells; ++row) {
        const f64 z = bounds.min_z + ((static_cast<f64>(row) + 0.5) * kGrassCellMetres);
        for (u32 column = 0; column < kCells; ++column) {
            const f64 x = bounds.min_x + ((static_cast<f64>(column) + 0.5) * kGrassCellMetres);
            const GroundPoint ground = canvas.ground().at(x, z);
            const Painted painted = canvas.fold(index, x, z, ground);
            if (painted.density < kLeastGrassCover) {
                count(painted.why_not(kLeastGrassCover), counts);
            }
        }
    }
    return ok();
}

[[nodiscard]] Expected<FoliageCluster, Error> plant(Allocator& allocator, ClusterId id,
                                                    ClusterCoord coord, ClusterBounds bounds,
                                                    Span<const Sprout> sprouts) noexcept {
    if (!sprouts.empty()) {
        bounds.min_y = static_cast<f32>(sprouts[0].position.y);
        bounds.max_y = bounds.min_y;
        for (const Sprout& at : sprouts) {
            bounds.min_y = math::min(bounds.min_y, static_cast<f32>(at.position.y));
            bounds.max_y = math::max(bounds.max_y, static_cast<f32>(at.position.y));
        }
    }
    ClusterPolicy policy;
    policy.edge_metres = static_cast<f32>(kPaintClusterMetres);
    // A cluster never drops a plant it counted.
    policy.max_instances = kMaxPaintedInstances;
    ClusterBuilder builder(allocator, policy, id, coord, bounds);
    InstanceFlags flags;
    flags.set(InstanceFlags::kPainted);
    for (const Sprout& at : sprouts) {
        if (Status added = builder.add(at.species, at.position, at.yaw, at.scale, at.variation,
                                       255U, at.lean_x, at.lean_z, flags);
            !added) {
            return make_unexpected(added.error());
        }
    }
    return builder.finish();
}

[[nodiscard]] Expected<PaintedFoliage::Cluster, Error> evaluate(Allocator& allocator,
                                                                const PaintRequest& request,
                                                                u64 order, u64 key,
                                                                const Canvas& canvas) noexcept {
    const ClusterCoord coord = paint_cluster_coord(order);
    const ClusterId id = cluster_identity(request.seed, coord, 1);
    const ClusterBounds bounds = paint_cluster_bounds(coord);
    Array<Sprout> sprouts(allocator);
    GrassField laid(allocator);
    Array<PaintCounts> counts(allocator);
    if (Status sized = counts.resize(request.species.size()); !sized) {
        return make_unexpected(sized.error());
    }
    for (u32 index = 0; index < request.species.size(); ++index) {
        if (!canvas.names(index)) {
            continue;
        }
        const PaintSpecies& species = request.species[index];
        const Status grown =
            species.grass
                ? lay_grass(canvas, index, species, request.seed, id, bounds, laid, counts[index])
                : sprout(canvas, index, species, request.seed, bounds, sprouts, counts[index]);
        if (!grown) {
            return make_unexpected(grown.error());
        }
    }
    Expected<FoliageCluster, Error> plants = plant(allocator, id, coord, bounds, sprouts.span());
    if (!plants) {
        return make_unexpected(plants.error());
    }
    Array<GrassPatch> grass(allocator);
    for (u32 patch = 0; patch < laid.size(); ++patch) {
        if (Status pushed = grass.push_back(laid.patch(patch)); !pushed) {
            return make_unexpected(pushed.error());
        }
    }
    return PaintedFoliage::Cluster{order, key, std::move(plants.value()), std::move(grass),
                                   std::move(counts)};
}

/// What a cluster is made from, besides its place: `base` is what every cluster shares.
[[nodiscard]] u64 cluster_key(u64 base, const PaintRequest& request, Span<const Touch> touches,
                              const RegionGround& ground) noexcept {
    const ClusterBounds bounds = paint_cluster_bounds(paint_cluster_coord(touches[0].order));
    u64 key =
        hash_combine(base, ground.key(bounds.min_x, bounds.min_z, bounds.max_x, bounds.max_z));
    u32 stroke = kEveryPaintSpecies;
    for (const Touch& touch : touches) {
        if (touch.stroke != stroke) {
            stroke = touch.stroke;
            key = stroke_key(key, request.strokes[stroke]);
        }
        const PaintDab& dab = request.dabs[touch.dab];
        key = mix(mix(mix(key, dab.x), dab.z), dab.pressure);
    }
    return key;
}

}  // namespace

ClusterCoord paint_cluster_coord(u64 order) noexcept {
    return ClusterCoord{static_cast<i32>(order & 0xFFFF'FFFFU), static_cast<i32>(order >> 32U), 0};
}

ClusterBounds paint_cluster_bounds(ClusterCoord coord) noexcept {
    ClusterBounds bounds;
    bounds.min_x = static_cast<f64>(coord.x) * kPaintClusterMetres;
    bounds.min_z = static_cast<f64>(coord.z) * kPaintClusterMetres;
    bounds.max_x = bounds.min_x + kPaintClusterMetres;
    bounds.max_z = bounds.min_z + kPaintClusterMetres;
    return bounds;
}

Status validate_paint(const PaintRequest& request) noexcept {
    if (request.species.size() > kMaxPaintSpecies) {
        return refuse("painted foliage: more than sixteen species");
    }
    for (usize index = 0; index < request.species.size(); ++index) {
        if (Status valid = validate_species(request.species[index]); !valid) {
            return valid;
        }
        for (usize other = 0; other < index; ++other) {
            if (request.species[other].id == request.species[index].id) {
                return refuse("painted foliage: a species is listed twice");
            }
        }
    }
    for (const PaintStroke& stroke : request.strokes) {
        if (Status valid = validate_stroke(request, stroke); !valid) {
            return valid;
        }
    }
    for (const PaintDab& dab : request.dabs) {
        if (!std::isfinite(dab.x) || !std::isfinite(dab.z) || !finite_unit(dab.pressure)) {
            return refuse("painted foliage: a sample is not a place with a pressure of 0 to 1");
        }
    }
    return ok();
}

RegionGround::RegionGround(const terrain::RegionDescription& region,
                           const terrain::RegionSnapshot& snapshot) noexcept
    : snapshot_(&snapshot),
      layout_(terrain::region_layout(region)),
      extent_(static_cast<f64>(region.extent)),
      spacing_(extent_ / static_cast<f64>(snapshot.edge - 1U)),
      tiles_(region.tiles) {}

GroundPoint RegionGround::at(f64 x, f64 z) const noexcept {
    GroundPoint point;
    if (!(x >= 0.0) || !(z >= 0.0) || x > extent_ || z > extent_) {
        return point;
    }
    const u32 quads = snapshot_->edge - 1U;
    const u32 i = math::min(static_cast<u32>(x / spacing_), quads - 1U);
    const u32 j = math::min(static_cast<u32>(z / spacing_), quads - 1U);
    if (snapshot_->holes[(static_cast<usize>(j) * quads) + i] != 0) {
        return point;
    }
    const auto height = [&](u32 across, u32 down) noexcept {
        const usize sample = (static_cast<usize>(j + down) * snapshot_->edge) + i + across;
        return terrain::dequantise_height(layout_, snapshot_->heights[sample]);
    };
    const f32 a = height(0, 0);
    const f32 b = height(1, 0);
    const f32 c = height(0, 1);
    const f32 d = height(1, 1);
    const auto fx = static_cast<f32>((x / spacing_) - static_cast<f64>(i));
    const auto fz = static_cast<f32>((z / spacing_) - static_cast<f64>(j));
    // `mesh_tile` splits a quad from its +x corner to its +z one.
    point.height = (fx + fz <= 1.0F) ? a + ((b - a) * fx) + ((c - a) * fz)
                                     : d + ((c - d) * (1.0F - fx)) + ((b - d) * (1.0F - fz));
    const auto metres = static_cast<f32>(spacing_);
    const f32 dx = ((b - a) + (d - c)) * 0.5F / metres;
    const f32 dz = ((c - a) + (d - b)) * 0.5F / metres;
    point.slope_degrees = std::atan(std::sqrt((dx * dx) + (dz * dz))) * math::kRadToDeg;
    point.surface = true;
    return point;
}

u64 RegionGround::key(f64 min_x, f64 min_z, f64 max_x, f64 max_z) const noexcept {
    const f64 tile = extent_ / static_cast<f64>(tiles_);
    const auto index = [&](f64 at) noexcept {
        return math::min(static_cast<u32>(math::max(at, 0.0) / tile), tiles_ - 1U);
    };
    u64 key = hash_integer(std::bit_cast<u64>(extent_), kPaintHashSeed);
    for (u32 row = index(min_z); row <= index(max_z); ++row) {
        for (u32 column = index(min_x); column <= index(max_x); ++column) {
            key = hash_combine(key,
                               snapshot_->tiles[(static_cast<usize>(row) * tiles_) + column].key);
        }
    }
    return key;
}

PaintedFoliage::PaintedFoliage(Allocator& allocator) noexcept
    : allocator_(&allocator),
      clusters_(allocator),
      species_(allocator),
      counts_(allocator),
      grass_(allocator) {}

f32 PaintedFoliage::scale_of(const PaintSpecies& species,
                             const FoliageInstance& instance) noexcept {
    const f32 share = static_cast<f32>(instance.scale) / 65535.0F;
    return species.scale_min + ((species.scale_max - species.scale_min) * share);
}

Status PaintedFoliage::total() noexcept {
    GrassField grass(*allocator_);
    Array<PaintCounts> counts(*allocator_);
    if (Status sized = counts.resize(species_.size()); !sized) {
        return sized;
    }
    u32 plants = 0;
    for (const Cluster& cluster : clusters_.span()) {
        plants += static_cast<u32>(cluster.plants.size());
        for (usize index = 0; index < counts.size(); ++index) {
            counts[index].grown += cluster.counts[index].grown;
            counts[index].refused_slope += cluster.counts[index].refused_slope;
            counts[index].refused_height += cluster.counts[index].refused_height;
            counts[index].refused_ground += cluster.counts[index].refused_ground;
        }
        for (const GrassPatch& patch : cluster.grass.span()) {
            if (Status added = grass.add(cluster.plants.id(), cluster.plants.bounds(), patch);
                !added) {
                return added;
            }
        }
    }
    grass_ = std::move(grass);
    counts_ = std::move(counts);
    plants_ = plants;
    return ok();
}

Expected<PaintedFoliage, Error> PaintedFoliage::of_clusters(Allocator& allocator,
                                                            Span<const PaintSpecies> species,
                                                            Array<Cluster>&& clusters) noexcept {
    PaintedFoliage out(allocator);
    if (Status copied = out.species_.append(species); !copied) {
        return make_unexpected(copied.error());
    }
    out.clusters_ = std::move(clusters);
    out.revision_ = 1;
    if (Status counted = out.total(); !counted) {
        return make_unexpected(counted.error());
    }
    return out;
}

Status PaintedFoliage::update(const PaintRequest& request, const RegionGround& ground) noexcept {
    if (Status valid = validate_paint(request); !valid) {
        return valid;
    }
    Array<PaintSpecies> species(*allocator_);
    if (Status copied = species.append(request.species); !copied) {
        return copied;
    }
    Array<Touch> touches(*allocator_);
    if (Status gathered = gather(request, ground.extent(), touches); !gathered) {
        return gathered;
    }
    u64 base = hash_integer(request.seed, kPaintHashSeed);
    for (const PaintSpecies& listed : request.species) {
        base = species_key(base, listed);
    }

    // Held clusters and touched ones are both in order, so this is a merge. What is kept is moved
    // only once nothing can fail.
    constexpr usize kNew = ~usize{0};
    struct Source {
        usize held = kNew;
    };
    Array<Source> sources(*allocator_);
    Array<Cluster> made(*allocator_);
    usize held = 0;
    for (usize first = 0; first < touches.size();) {
        const u64 order = touches[first].order;
        usize last = first;
        while (last < touches.size() && touches[last].order == order) {
            ++last;
        }
        const Span<const Touch> of(touches.data() + first, last - first);
        first = last;
        while (held < clusters_.size() && clusters_[held].order < order) {
            ++held;
        }
        const u64 key = cluster_key(base, request, of, ground);
        const bool kept =
            held < clusters_.size() && clusters_[held].order == order && clusters_[held].key == key;
        if (Status pushed = sources.push_back(Source{kept ? held : kNew}); !pushed) {
            return pushed;
        }
        if (kept) {
            continue;
        }
        Expected<Cluster, Error> cluster =
            evaluate(*allocator_, request, order, key, Canvas(request, of, ground));
        if (!cluster) {
            return make_unexpected(cluster.error());
        }
        if (Status pushed = made.push_back(std::move(cluster.value())); !pushed) {
            return pushed;
        }
    }
    Array<Cluster> next(*allocator_);
    if (Status reserved = next.reserve(sources.size()); !reserved) {
        return reserved;
    }
    usize fresh = 0;
    for (const Source& source : sources.span()) {
        Cluster& from = source.held == kNew ? made[fresh++] : clusters_[source.held];
        if (Status pushed = next.push_back(std::move(from)); !pushed) {
            return pushed;
        }
    }
    const bool changed = !made.empty() || next.size() != clusters_.size();
    rebuilt_ = static_cast<u32>(made.size());
    clusters_ = std::move(next);
    species_ = std::move(species);
    if (!changed && counts_.size() == species_.size()) {
        return ok();
    }
    ++revision_;
    return total();
}

}  // namespace cy::foliage
