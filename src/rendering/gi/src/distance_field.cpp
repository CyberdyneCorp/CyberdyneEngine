#include <cy/rendering/gi/distance_field.h>

#include <cy/core/jobs/parallel.h>
#include <cy/core/math/scalar.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>
#include <utility>

namespace cy::rendering::gi {
namespace {

/// Pack a signed brick coordinate into one key. 21 bits per axis covers +/-1,048,576 bricks, which
/// at a metre a brick is a world a thousand kilometres across.
[[nodiscard]] u64 brick_key(i32 x, i32 y, i32 z) noexcept {
    const auto fold = [](i32 value) {
        return static_cast<u64>(static_cast<u32>(value + (1 << 20)) & 0x1FFFFFU);
    };
    return (fold(x) << 42U) | (fold(y) << 21U) | fold(z);
}

/// The asset's bounds a grid spacing wider: where a point is answered by the grid's distances.
[[nodiscard]] Aabb answered_bounds(const Aabb& bounds, u32 dimension) noexcept {
    const Vec3 size = bounds.size();
    const f32 spacing = std::max({size.x, size.y, size.z}) / static_cast<f32>(dimension - 1);
    return bounds.expanded(spacing);
}

[[nodiscard]] i32 floor_div(f32 value, f32 divisor) noexcept {
    return static_cast<i32>(std::floor(value / divisor));
}

/// Trilinear read out of one brick's 5x5x5 corner samples, with the voxel coordinate already
/// local: a point in voxel `i` interpolates between corners `i` and `i + 1`, the last voxel's far
/// corner being the next brick's first.
[[nodiscard]] f32 trilinear(const f32* voxels, f32 fx, f32 fy, f32 fz) noexcept {
    const auto clampi = [](i32 value) {
        return std::min(std::max(value, 0), static_cast<i32>(kBrickEdge) - 1);
    };
    const i32 x0 = clampi(static_cast<i32>(std::floor(fx)));
    const i32 y0 = clampi(static_cast<i32>(std::floor(fy)));
    const i32 z0 = clampi(static_cast<i32>(std::floor(fz)));
    const i32 x1 = x0 + 1;
    const i32 y1 = y0 + 1;
    const i32 z1 = z0 + 1;
    const f32 tx = math::clamp(fx - static_cast<f32>(x0), 0.0F, 1.0F);
    const f32 ty = math::clamp(fy - static_cast<f32>(y0), 0.0F, 1.0F);
    const f32 tz = math::clamp(fz - static_cast<f32>(z0), 0.0F, 1.0F);

    const auto at = [voxels](i32 x, i32 y, i32 z) {
        return voxels[(((static_cast<usize>(z) * kBrickSampleEdge) + static_cast<usize>(y)) *
                       kBrickSampleEdge) +
                      static_cast<usize>(x)];
    };
    const f32 c00 = math::lerp(at(x0, y0, z0), at(x1, y0, z0), tx);
    const f32 c10 = math::lerp(at(x0, y1, z0), at(x1, y1, z0), tx);
    const f32 c01 = math::lerp(at(x0, y0, z1), at(x1, y0, z1), tx);
    const f32 c11 = math::lerp(at(x0, y1, z1), at(x1, y1, z1), tx);
    return math::lerp(math::lerp(c00, c10, ty), math::lerp(c01, c11, ty), tz);
}

}  // namespace

/// A deterministic cosine-weighted hemisphere sequence. Deterministic because a sky visibility term
/// that changes when nothing changed makes a golden image a coin toss.
Vec3 hemisphere_direction(Vec3 normal, u32 index, u32 count) noexcept {
    // The golden-ratio spiral: uniform in the projected disc, and stable under any count.
    constexpr f32 kGolden = 2.39996323F;
    const f32 offset = (static_cast<f32>(index) + 0.5F) / static_cast<f32>(count);
    const f32 radius = std::sqrt(offset);
    const f32 angle = kGolden * static_cast<f32>(index);
    const f32 x = radius * std::cos(angle);
    const f32 y = radius * std::sin(angle);
    const f32 z = std::sqrt(std::max(0.0F, 1.0F - (x * x) - (y * y)));

    Vec3 tangent = std::abs(normal.y) < 0.99F ? cross(Vec3{0.0F, 1.0F, 0.0F}, normal)
                                              : cross(Vec3{1.0F, 0.0F, 0.0F}, normal);
    tangent = normalized_or(tangent, Vec3{1.0F, 0.0F, 0.0F});
    const Vec3 bitangent = cross(normal, tangent);
    return normalized_or((tangent * x) + (bitangent * y) + (normal * z), normal);
}

f32 box_distance(Vec3 point, Vec3 half_extents) noexcept {
    const Vec3 q{std::abs(point.x) - half_extents.x, std::abs(point.y) - half_extents.y,
                 std::abs(point.z) - half_extents.z};
    const Vec3 outside{std::max(q.x, 0.0F), std::max(q.y, 0.0F), std::max(q.z, 0.0F)};
    const f32 inside = std::min(std::max({q.x, q.y, q.z}), 0.0F);
    return length(outside) + inside;
}

DistanceField::DistanceField() noexcept = default;

void DistanceField::decode_brick_key(u64 key, i32 (&brick)[3]) noexcept {
    brick[0] = static_cast<i32>((key >> 42U) & 0x1FFFFFU) - (1 << 20);
    brick[1] = static_cast<i32>((key >> 21U) & 0x1FFFFFU) - (1 << 20);
    brick[2] = static_cast<i32>(key & 0x1FFFFFU) - (1 << 20);
}

void DistanceField::record_change(const Level& level, i32 bx, i32 by, i32 bz,
                                  const Brick& brick) noexcept {
    FieldBrickChange change;
    change.level = static_cast<u32>(&level - levels_.data());
    change.brick[0] = bx;
    change.brick[1] = by;
    change.brick[2] = bz;
    change.slot = brick.empty ? kEmptySlot : brick.slot;
    (void)changes_.push_back(change);
}

FieldLevelView DistanceField::level_view(u32 level) const noexcept {
    FieldLevelView view;
    if (level >= levels_.size()) {
        return view;
    }
    const Level& source = levels_[level];
    view.voxel_size = source.voxel_size;
    view.brick_size = source.brick_size;
    view.far_distance = source.far_distance;
    view.origin_brick[0] = source.origin_brick[0];
    view.origin_brick[1] = source.origin_brick[1];
    view.origin_brick[2] = source.origin_brick[2];
    return view;
}

Aabb DistanceField::reach_bounds() const noexcept {
    Aabb bounds = Aabb::from_min_max(Vec3{1.0F, 1.0F, 1.0F}, Vec3{-1.0F, -1.0F, -1.0F});
    if (levels_.empty()) {
        return bounds;
    }
    const f32 window = static_cast<f32>(window_bricks());
    for (usize index = 0; index < levels_.size(); ++index) {
        const Level& level = levels_[index];
        const Vec3 lo{static_cast<f32>(level.origin_brick[0]) * level.brick_size,
                      static_cast<f32>(level.origin_brick[1]) * level.brick_size,
                      static_cast<f32>(level.origin_brick[2]) * level.brick_size};
        const Vec3 hi = lo + Vec3{window, window, window} * level.brick_size;
        bounds = index == 0
                     ? Aabb::from_min_max(lo, hi)
                     : Aabb::from_min_max(cwise_min(bounds.min, lo), cwise_max(bounds.max, hi));
    }
    const f32 margin = levels_[levels_.size() - 1].brick_size;
    return Aabb::from_min_max(bounds.min - Vec3{margin, margin, margin},
                              bounds.max + Vec3{margin, margin, margin});
}

Status DistanceField::configure(const ClipmapSettings& settings) noexcept {
    if (settings.levels == 0 || settings.resolution < kBrickEdge ||
        (settings.resolution % kBrickEdge) != 0 || settings.base_extent_metres <= 0.0F) {
        return fail(ErrorCode::InvalidArgument,
                    "DistanceField::configure: levels must be non-zero and the resolution a "
                    "non-zero multiple of the brick edge");
    }
    settings_ = settings;
    window_complete_ = false;
    content_revision_ += 1;
    levels_.clear();
    brick_pool_.clear();
    free_bricks_.clear();
    if (Status reserved = levels_.reserve(settings.levels); !reserved) {
        return reserved;
    }
    for (u32 level = 0; level < settings.levels; ++level) {
        Level fresh;
        const f32 extent = settings.base_extent_metres * static_cast<f32>(1U << level);
        fresh.voxel_size = extent / static_cast<f32>(settings.resolution);
        fresh.brick_size = fresh.voxel_size * static_cast<f32>(kBrickEdge);
        // What a level answers with outside an allocated brick, and it is a CONSERVATIVE step for
        // a sphere trace rather than a true distance. One brick edge, against a sparsity test one
        // brick DIAGONAL plus a voxel: a brick is only freed when every sample in it is further
        // than that, and any point in the brick is within a voxel's half-diagonal of a sample, so
        // the true distance at any point of a freed brick exceeds what this answers. A far value
        // equal to the diagonal would be the tunnelling bug: the step would be up to one voxel
        // longer than the guarantee, and a wall in the next brick would be passed through.
        fresh.far_distance = fresh.brick_size;
        if (Status pushed = levels_.push_back(std::move(fresh)); !pushed) {
            return pushed;
        }
    }
    diagnostics_ = FieldDiagnostics{};
    diagnostics_.levels = settings.levels;
    return ok();
}

u32 DistanceField::find_placement(u64 id) const noexcept {
    for (usize index = 0; index < placements_.size(); ++index) {
        if (placements_[index].live && placements_[index].id == id) {
            return static_cast<u32>(index);
        }
    }
    return ~0U;
}

Status DistanceField::place(u64 id, const AssetDistanceField& field,
                            const Mat4& transform) noexcept {
    if (field.dimension < 2 || field.distances.size() != static_cast<usize>(field.dimension) *
                                                             field.dimension * field.dimension) {
        return fail(ErrorCode::InvalidArgument,
                    "DistanceField::place: the sample count does not match dimension^3");
    }
    Expected<Mat4, Error> inverse = inverse_affine(transform);
    if (!inverse) {
        return make_unexpected(inverse.error());
    }

    u32 slot = find_placement(id);
    if (slot == ~0U) {
        for (usize index = 0; index < placements_.size(); ++index) {
            if (!placements_[index].live) {
                slot = static_cast<u32>(index);
                break;
            }
        }
    }
    if (slot == ~0U) {
        Placement fresh;
        if (Status pushed = placements_.push_back(std::move(fresh)); !pushed) {
            return pushed;
        }
        slot = static_cast<u32>(placements_.size() - 1);
    }

    Placement& placement = placements_[slot];
    placement.id = id;
    placement.live = true;
    placement.transform = transform;
    placement.inverse = inverse.value();
    placement.dimension = field.dimension;
    placement.local_bounds = field.bounds;
    placement.grid_bounds = answered_bounds(field.bounds, field.dimension);
    placement.world_bounds = transformed(field.bounds, transform);
    placement.distances.clear();
    if (Status appended = placement.distances.append(field.distances); !appended) {
        return appended;
    }

    placement.boundary_min = 1.0e6F;
    const u32 last = field.dimension - 1;
    for (u32 z = 0; z < field.dimension; ++z) {
        for (u32 y = 0; y < field.dimension; ++y) {
            for (u32 x = 0; x < field.dimension; ++x) {
                if (x != 0 && y != 0 && z != 0 && x != last && y != last && z != last) {
                    continue;
                }
                const usize index =
                    (((static_cast<usize>(z) * field.dimension) + y) * field.dimension) + x;
                placement.boundary_min = std::min(placement.boundary_min, field.distances[index]);
            }
        }
    }
    placement.boundary_min = std::max(placement.boundary_min, 0.0F);

    (void)invalidate(placement.world_bounds);
    return ok();
}

Status DistanceField::move(u64 id, const Mat4& transform) noexcept {
    const u32 slot = find_placement(id);
    if (slot == ~0U) {
        return fail(ErrorCode::NotFound, "DistanceField::move: no such placement");
    }
    Expected<Mat4, Error> inverse = inverse_affine(transform);
    if (!inverse) {
        return make_unexpected(inverse.error());
    }
    Placement& placement = placements_[slot];
    // The bricks it left and the bricks it enters. Nothing else.
    (void)invalidate(placement.world_bounds);
    placement.transform = transform;
    placement.inverse = inverse.value();
    placement.world_bounds = transformed(placement.local_bounds, transform);
    (void)invalidate(placement.world_bounds);
    return ok();
}

void DistanceField::remove(u64 id) noexcept {
    const u32 slot = find_placement(id);
    if (slot == ~0U) {
        return;
    }
    (void)invalidate(placements_[slot].world_bounds);
    placements_[slot].live = false;
    placements_[slot].distances.clear();
}

Status DistanceField::copy_placement(u64 id, u32& dimension, Aabb& bounds,
                                     Array<f32>& distances) const noexcept {
    const u32 slot = find_placement(id);
    if (slot == ~0U || !placements_[slot].live) {
        return fail(ErrorCode::NotFound, "DistanceField::copy_placement: the id is not placed");
    }
    const Placement& placement = placements_[slot];
    if (Status appended = distances.append(placement.distances.span()); !appended) {
        return appended;
    }
    dimension = placement.dimension;
    bounds = placement.local_bounds;
    return ok();
}

u32 DistanceField::placement_count() const noexcept {
    u32 count = 0;
    for (const Placement& placement : placements_) {
        if (placement.live) {
            count += 1;
        }
    }
    return count;
}

f32 DistanceField::sample_placements(Vec3 point) const noexcept {
    f32 nearest = 1.0e6F;
    for (const Placement& placement : placements_) {
        if (placement.live) {
            nearest = std::min(nearest, sample_placement(placement, point));
        }
    }
    return nearest;
}

f32 DistanceField::sample_placement(const Placement& placement, Vec3 point) noexcept {
    f32 nearest = 1.0e6F;
    {
        const Vec3 local = transform_point(placement.inverse, point);
        const Vec3 size = placement.local_bounds.size();
        if (!placement.grid_bounds.contains(local)) {
            // Outside the asset's own grid. The bound used here is
            //
            //     d(p) >= dist(p, bbox) + min over the grid boundary of d
            //
            // and it is valid because the surface lies inside the box: the segment from p to its
            // nearest surface point crosses the boundary at some x, so |p - s| = |p - x| + |x - s|,
            // the first term is at least dist(p, bbox) and the second at least the boundary
            // minimum. The bbox distance alone is also valid and is what this used to be — it is
            // just so loose that a brick a clear four metres from a small object never reached the
            // sparsity threshold, and the field allocated storage for empty space.
            const Vec3 closest = placement.local_bounds.closest_point(local);
            return std::min(nearest, cy::distance(closest, local) + placement.boundary_min);
        }
        const Vec3 relative = local - placement.local_bounds.min;
        const f32 grid = static_cast<f32>(placement.dimension - 1);
        const auto axis = [&](f32 value, f32 extent) {
            return extent > 0.0F ? math::clamp((value / extent) * grid, 0.0F, grid) : 0.0F;
        };
        const f32 fx = axis(relative.x, size.x);
        const f32 fy = axis(relative.y, size.y);
        const f32 fz = axis(relative.z, size.z);
        const i32 x0 = static_cast<i32>(fx);
        const i32 y0 = static_cast<i32>(fy);
        const i32 z0 = static_cast<i32>(fz);
        const u32 dimension = placement.dimension;
        const auto at = [&](i32 x, i32 y, i32 z) {
            const auto cx = static_cast<usize>(std::min<i32>(x, static_cast<i32>(dimension) - 1));
            const auto cy_index =
                static_cast<usize>(std::min<i32>(y, static_cast<i32>(dimension) - 1));
            const auto cz = static_cast<usize>(std::min<i32>(z, static_cast<i32>(dimension) - 1));
            return placement.distances[(((cz * dimension) + cy_index) * dimension) + cx];
        };
        const f32 tx = fx - static_cast<f32>(x0);
        const f32 ty = fy - static_cast<f32>(y0);
        const f32 tz = fz - static_cast<f32>(z0);
        const f32 c00 = math::lerp(at(x0, y0, z0), at(x0 + 1, y0, z0), tx);
        const f32 c10 = math::lerp(at(x0, y0 + 1, z0), at(x0 + 1, y0 + 1, z0), tx);
        const f32 c01 = math::lerp(at(x0, y0, z0 + 1), at(x0 + 1, y0, z0 + 1), tx);
        const f32 c11 = math::lerp(at(x0, y0 + 1, z0 + 1), at(x0 + 1, y0 + 1, z0 + 1), tx);
        nearest =
            std::min(nearest, math::lerp(math::lerp(c00, c10, ty), math::lerp(c01, c11, ty), tz));
    }
    return nearest;
}

void DistanceField::free_brick(Brick& brick) noexcept {
    if (!brick.empty && brick.slot != kEmptySlot) {
        (void)free_bricks_.push_back(brick.slot);
    }
    brick.slot = kEmptySlot;
    brick.empty = true;
}

namespace {

/// The box the brick from `origin`, `extent` metres a side, covers in a placement's own space: its
/// corners through the inverse transform, a millimetre wider for the rounding of each sample's.
/// The corners are the near one and the three edges' sums, so the box is the near corner moved by
/// each edge's negative parts to its low side and its positive parts to its high one.
[[nodiscard]] Aabb local_box(const Mat4& inverse, Vec3 origin, f32 extent) noexcept {
    const Vec3 near = transform_point(inverse, origin);
    Vec3 low = near;
    Vec3 high = near;
    const Vec3 zero{0.0F, 0.0F, 0.0F};
    for (const Vec3 edge : {transform_direction(inverse, Vec3{extent, 0.0F, 0.0F}),
                            transform_direction(inverse, Vec3{0.0F, extent, 0.0F}),
                            transform_direction(inverse, Vec3{0.0F, 0.0F, extent})}) {
        low = low + cwise_min(edge, zero);
        high = high + cwise_max(edge, zero);
    }
    return Aabb::from_min_max(low, high).expanded(1.0e-3F);
}

/// The least and the largest of a brick's samples so far.
struct SampleRange {
    f32 least = 0.0F;
    f32 largest = 0.0F;
};

[[nodiscard]] SampleRange sample_range(const f32* voxels) noexcept {
    const auto [least, largest] = std::minmax_element(voxels, voxels + kBrickSamples);
    return SampleRange{*least, *largest};
}

}  // namespace

bool DistanceField::brick_reaches(const Placement& placement, const Aabb& box) noexcept {
    // The test `sample_placement` makes for one point, made for the brick's whole box: whether any
    // sample can fall inside the asset's grid and be answered by its distances.
    const Aabb& grid = placement.grid_bounds;
    return box.min.x <= grid.max.x && box.max.x >= grid.min.x && box.min.y <= grid.max.y &&
           box.max.y >= grid.min.y && box.min.z <= grid.max.z && box.max.z >= grid.min.z;
}

f32 DistanceField::brick_lower_bound(const Placement& placement, const Aabb& box) noexcept {
    // Every sample of a brick that does not reach the grid answers `distance(closest, local) +
    // boundary_min` (`sample_placement`), and its local point lies in `local_box`, so that is no
    // less than the distance between the two boxes plus the same term. Lowered by a part in a
    // thousand and a tenth of a millimetre for the rounding the per-sample arithmetic does.
    const Aabb& bounds = placement.local_bounds;
    const Vec3 gap{std::max({bounds.min.x - box.max.x, box.min.x - bounds.max.x, 0.0F}),
                   std::max({bounds.min.y - box.max.y, box.min.y - bounds.max.y, 0.0F}),
                   std::max({bounds.min.z - box.max.z, box.min.z - bounds.max.z, 0.0F})};
    const f32 bound = length(gap) + placement.boundary_min;
    return (bound * 0.999F) - 1.0e-4F;
}

u32 DistanceField::solve_voxels(const Level& level, const PendingBrick& at, f32* voxels,
                                Array<FarPlacement>& far) const noexcept {
    const Vec3 origin{static_cast<f32>(at.brick[0]) * level.brick_size,
                      static_cast<f32>(at.brick[1]) * level.brick_size,
                      static_cast<f32>(at.brick[2]) * level.brick_size};
    // THE PLACEMENTS THAT CAN ANSWER. A brick's value at a sample is the least of every placement's
    // there, and most placements are far from most bricks. One whose grid the brick cannot reach
    // answers every sample with its outside bound, never below the bound for the box of the
    // brick's corners in its own space. So the near placements are sampled, and then the far ones
    // NEAREST FIRST: once a far one's bound is not below the brick's largest value so far, neither
    // it nor any after it can lower a sample; and once its bound and every sample are beyond the
    // sparsity threshold below, the brick is empty whatever the rest answer. The least of what was
    // sampled is the least of all of them: the same values, from fewer evaluations.
    //
    // Until December 2026 the far ones were compared, in the order they were made, against a
    // largest value folded with max from the empty brick's 1e6. It never came down, so every far
    // placement was sampled: a camera stepping over a brick boundary re-solved a slab of the window
    // from forty-four of fifty-three placements a brick, and the third-person game's frame took 10
    // to 25 ms more (render_gi_pipeline's slab case is the regression).
    const f32 extent = level.voxel_size * static_cast<f32>(kBrickSampleEdge - 1U);
    const f32 empty_beyond = empty_threshold(level);
    std::fill(voxels, voxels + kBrickSamples, 1.0e6F);
    u32 sampled = 0;
    const auto sample_into = [&](const Placement& placement) {
        sampled += 1;
        for (u32 z = 0; z < kBrickSampleEdge; ++z) {
            for (u32 y = 0; y < kBrickSampleEdge; ++y) {
                for (u32 x = 0; x < kBrickSampleEdge; ++x) {
                    const Vec3 point = origin + Vec3{static_cast<f32>(x) * level.voxel_size,
                                                     static_cast<f32>(y) * level.voxel_size,
                                                     static_cast<f32>(z) * level.voxel_size};
                    f32& value = voxels[(((z * kBrickSampleEdge) + y) * kBrickSampleEdge) + x];
                    value = std::min(value, sample_placement(placement, point));
                }
            }
        }
    };
    far.clear();
    for (u32 index = 0; index < placements_.size(); ++index) {
        const Placement& placement = placements_[index];
        if (!placement.live) {
            continue;
        }
        const Aabb box = local_box(placement.inverse, origin, extent);
        if (!settings_.cull_far_placements || brick_reaches(placement, box)) {
            sample_into(placement);
        } else {
            (void)far.push_back(FarPlacement{brick_lower_bound(placement, box), index});
        }
    }
    // A heap rather than a sort: the loop usually stops at the first or second, so taking them
    // nearest first one at a time is all the ordering it needs. Ties go to the earlier placement.
    const auto later = [](const FarPlacement& a, const FarPlacement& b) {
        return a.bound > b.bound || (a.bound == b.bound && a.index > b.index);
    };
    std::ranges::make_heap(far.begin(), far.end(), later);
    SampleRange range = sample_range(voxels);
    for (FarPlacement* end = far.end(); end != far.begin(); --end) {
        std::ranges::pop_heap(far.begin(), end, later);
        const FarPlacement& candidate = *(end - 1);
        const bool empty_anyway = candidate.bound >= empty_beyond && range.least >= empty_beyond;
        if (candidate.bound >= range.largest || empty_anyway) {
            break;
        }
        sample_into(placements_[candidate.index]);
        range = sample_range(voxels);
    }
    return sampled;
}

f32 DistanceField::empty_threshold(const Level& level) noexcept {
    // The sparsity rule, with the margin the far value's conservatism depends on: a brick every
    // one of whose samples is beyond a brick diagonal plus a voxel carries no information a
    // constant could not, and is not stored.
    return (level.brick_size * std::numbers::sqrt3_v<f32>)+level.voxel_size;
}

Status DistanceField::store_brick(const Level& level, const f32* voxels, Brick& brick) noexcept {
    const f32* const end = voxels + kBrickSamples;
    if (*std::min_element(voxels, end) >= empty_threshold(level)) {
        free_brick(brick);
        brick.stale = false;
        return ok();
    }
    if (brick.empty || brick.slot == kEmptySlot) {
        if (!free_bricks_.empty()) {
            brick.slot = free_bricks_.back();
            free_bricks_.pop_back();
        } else {
            const usize base = brick_pool_.size();
            if (Status sized = brick_pool_.resize(base + kBrickSamples); !sized) {
                return sized;
            }
            brick.slot = static_cast<u32>(base / kBrickSamples);
        }
        brick.empty = false;
    }
    f32* destination = brick_pool_.data() + (static_cast<usize>(brick.slot) * kBrickSamples);
    for (u32 index = 0; index < kBrickSamples; ++index) {
        destination[index] = voxels[index];
    }
    brick.stale = false;
    return ok();
}

u32 DistanceField::invalidate(const Aabb& region) noexcept {
    (void)pending_invalidations_.push_back(region);
    u32 marked = 0;
    for (Level& level : levels_) {
        const i32 min_x = floor_div(region.min.x, level.brick_size) - 1;
        const i32 min_y = floor_div(region.min.y, level.brick_size) - 1;
        const i32 min_z = floor_div(region.min.z, level.brick_size) - 1;
        const i32 max_x = floor_div(region.max.x, level.brick_size) + 1;
        const i32 max_y = floor_div(region.max.y, level.brick_size) + 1;
        const i32 max_z = floor_div(region.max.z, level.brick_size) + 1;
        for (i32 z = min_z; z <= max_z; ++z) {
            for (i32 y = min_y; y <= max_y; ++y) {
                for (i32 x = min_x; x <= max_x; ++x) {
                    if (Brick* brick = level.bricks.find(brick_key(x, y, z)); brick != nullptr) {
                        brick->stale = true;
                        marked += 1;
                    }
                }
            }
        }
    }
    return marked;
}

/// Free the bricks a level no longer covers. A key that has left the window is storage the level is
/// holding for a region it can no longer answer about.
void DistanceField::retire_departed(Level& level, i32 half, ScrollReport& report) noexcept {
    Array<u64> departed;
    for (const auto& entry : level.bricks) {
        const u64 key = entry.key;
        i32 brick[3] = {0, 0, 0};
        decode_brick_key(key, brick);
        const i32 kx = brick[0];
        const i32 ky = brick[1];
        const i32 kz = brick[2];
        const bool inside =
            kx >= level.origin_brick[0] && kx < level.origin_brick[0] + (half * 2) &&
            ky >= level.origin_brick[1] && ky < level.origin_brick[1] + (half * 2) &&
            kz >= level.origin_brick[2] && kz < level.origin_brick[2] + (half * 2);
        if (!inside) {
            (void)departed.push_back(key);
        }
    }
    for (const u64 key : departed) {
        if (Brick* brick = level.bricks.find(key); brick != nullptr) {
            free_brick(*brick);
            (void)level.bricks.remove(key);
            report.bricks_freed += 1;
        }
    }
}

/// The bricks of level `index`'s window that must be solved, missing or stale, added to
/// `pending_`. The rest are reused — the reuse is the scroll — and counted.
void DistanceField::gather_pending(u32 index, i32 half, ScrollReport& report) noexcept {
    const Level& level = levels_[index];
    for (i32 z = 0; z < half * 2; ++z) {
        for (i32 y = 0; y < half * 2; ++y) {
            for (i32 x = 0; x < half * 2; ++x) {
                const PendingBrick at{{level.origin_brick[0] + x, level.origin_brick[1] + y,
                                       level.origin_brick[2] + z},
                                      index};
                const Brick* existing =
                    level.bricks.find(brick_key(at.brick[0], at.brick[1], at.brick[2]));
                if (existing == nullptr || existing->stale) {
                    (void)pending_.push_back(at);
                    continue;
                }
                // Already solved and still valid. A rebuild would have re-solved it.
                report.bricks_reused += 1;
                report.bricks_empty += existing->empty ? 1U : 0U;
            }
        }
    }
}

/// Every pending brick's samples, every level's in one batch, into `solved_`: on the job system's
/// workers when the field has one, a partition of bricks each. A solve reads the placements and
/// writes only its own brick's samples, so where it runs changes nothing it produces.
void DistanceField::solve_pending() noexcept {
    const usize count = pending_.size();
    if (!solved_.resize(count * kBrickSamples) || !solved_sampled_.resize(count)) {
        pending_
            .clear();  // nothing solved: the window stays incomplete and the next scroll retries
        return;
    }
    auto solve = [this](u64 begin, u64 end) noexcept {
        Array<FarPlacement> far;
        for (u64 index = begin; index < end; ++index) {
            const PendingBrick& at = pending_[index];
            solved_sampled_[index] =
                solve_voxels(levels_[at.level], at, solved_.data() + (index * kBrickSamples), far);
        }
    };
    constexpr u64 kBricksPerTask = 16;
    if (jobs_ != nullptr && count > kBricksPerTask) {
        auto partition = [&solve](const jobs::TaskContext& /*context*/, u64 begin,
                                  u64 end) noexcept { solve(begin, end); };
        if (jobs::parallel_for(*jobs_, count, kBricksPerTask, partition, "gi field bricks")) {
            return;
        }
    }
    solve(0, count);
}

/// The solved bricks of `pending_[begin, end)`, all of `level`'s, stored in the order the window
/// lists them, so the pool's slots are taken as a brick-by-brick solve takes them.
void DistanceField::commit_pending(Level& level, usize begin, usize end,
                                   ScrollReport& report) noexcept {
    for (usize index = begin; index < end; ++index) {
        const PendingBrick& at = pending_[index];
        const u64 key = brick_key(at.brick[0], at.brick[1], at.brick[2]);
        Brick brick;
        if (const Brick* existing = level.bricks.find(key); existing != nullptr) {
            brick = *existing;
        } else {
            brick.slot = kEmptySlot;
            brick.empty = true;
        }
        if (!store_brick(level, solved_.data() + (index * kBrickSamples), brick)) {
            continue;
        }
        if (Expected<Brick*, Error> stored = level.bricks.insert(key, brick); !stored) {
            continue;
        }
        record_change(level, at.brick[0], at.brick[1], at.brick[2], brick);
        report.bricks_solved += 1;
        report.bricks_empty += brick.empty ? 1U : 0U;
        report.placements_sampled += solved_sampled_[index];
    }
}

ScrollReport DistanceField::scroll_to(Vec3 camera, bool full) noexcept {
    ScrollReport report;
    const i32 half = static_cast<i32>(settings_.resolution / kBrickEdge) / 2;
    changes_.clear();
    generation_ += 1;

    // THE STILL WINDOW. Nothing pending and no window moved: every brick a visit would find is
    // there and current, so every visit would reuse it. Report that, and visit nothing — a few
    // thousand hash lookups a frame a game's camera standing still does not need.
    bool moved = false;
    for (const Level& level : levels_) {
        moved = moved || !level.centred ||
                level.origin_brick[0] != floor_div(camera.x, level.brick_size) - half ||
                level.origin_brick[1] != floor_div(camera.y, level.brick_size) - half ||
                level.origin_brick[2] != floor_div(camera.z, level.brick_size) - half;
    }
    if (!full && !moved && window_complete_ && pending_invalidations_.empty()) {
        diagnostics_.last_scroll = steady_;
        return steady_;
    }

    // Every level's bricks to solve, then all of them solved at once, then each level's departed
    // bricks retired and its solved ones stored, level by level. A level's departed bricks are
    // outside its new window and its pending ones inside, so gathering before retiring finds
    // what retiring first would; and the pool sees the frees and the takes of a level-by-level
    // scroll in that scroll's order, so every brick gets the slot it would.
    pending_.clear();
    for (u32 index = 0; index < levels_.size(); ++index) {
        Level& level = levels_[index];
        level.origin_brick[0] = floor_div(camera.x, level.brick_size) - half;
        level.origin_brick[1] = floor_div(camera.y, level.brick_size) - half;
        level.origin_brick[2] = floor_div(camera.z, level.brick_size) - half;
        level.centred = true;
        gather_pending(index, half, report);
    }
    solve_pending();
    usize begin = 0;
    for (u32 index = 0; index < levels_.size(); ++index) {
        Level& level = levels_[index];
        usize end = begin;
        while (end < pending_.size() && pending_[end].level == index) {
            ++end;
        }
        retire_departed(level, half, report);
        commit_pending(level, begin, end, report);
        begin = end;
    }

    pending_invalidations_.clear();
    if (report.bricks_solved != 0 || report.bricks_freed != 0) {
        content_revision_ += 1;
    }
    // A brick whose solve failed is missing, and the next scroll must try it again.
    const u64 window = static_cast<u64>(half) * 2U * static_cast<u64>(half) * 2U *
                       static_cast<u64>(half) * 2U * levels_.size();
    window_complete_ =
        static_cast<u64>(report.bricks_solved) + static_cast<u64>(report.bricks_reused) == window;
    steady_ = ScrollReport{};
    steady_.bricks_reused = report.bricks_solved + report.bricks_reused;
    steady_.bricks_empty = report.bricks_empty;
    diagnostics_.last_scroll = report;
    account();
    return report;
}

void DistanceField::account() noexcept {
    u32 allocated = 0;
    u32 empty = 0;
    for (const Level& level : levels_) {
        for (const auto& entry : level.bricks) {
            if (entry.value.empty) {
                empty += 1;
            } else {
                allocated += 1;
            }
        }
    }
    diagnostics_.allocated_bricks = allocated;
    diagnostics_.empty_bricks = empty;
    diagnostics_.bytes = static_cast<u64>(allocated) * kBrickSamples * sizeof(f32);
}

f32 DistanceField::sample_level(const Level& level, Vec3 point) const noexcept {
    const i32 bx = floor_div(point.x, level.brick_size);
    const i32 by = floor_div(point.y, level.brick_size);
    const i32 bz = floor_div(point.z, level.brick_size);
    const Brick* brick = level.bricks.find(brick_key(bx, by, bz));
    if (brick == nullptr) {
        return level.far_distance;
    }
    if (brick->empty || brick->slot == kEmptySlot) {
        return level.far_distance;
    }
    const Vec3 origin{static_cast<f32>(bx) * level.brick_size,
                      static_cast<f32>(by) * level.brick_size,
                      static_cast<f32>(bz) * level.brick_size};
    const Vec3 local = (point - origin) / level.voxel_size;
    const f32* voxels = brick_pool_.data() + (static_cast<usize>(brick->slot) * kBrickSamples);
    return trilinear(voxels, local.x, local.y, local.z);
}

f32 DistanceField::distance(Vec3 point) const noexcept {
    // The finest level that has an allocated brick answers; a level with none says "far", and the
    // next level out is asked. That is the clipmap read, and it is why level 0's far value is
    // small: an empty fine brick must not claim more emptiness than it covers.
    f32 answer = 1.0e6F;
    for (const Level& level : levels_) {
        const f32 sampled = sample_level(level, point);
        answer = std::min(answer, sampled);
        if (sampled < level.far_distance) {
            return sampled;
        }
    }
    return answer;
}

f32 DistanceField::voxel_size() const noexcept {
    return levels_.empty() ? 0.0F : levels_[0].voxel_size;
}

SphereTraceHit DistanceField::sphere_trace(const Ray& ray, f32 max_distance,
                                           f32 t_min) const noexcept {
    SphereTraceHit hit;
    if (levels_.empty()) {
        return hit;
    }
    const f32 surface = levels_[0].voxel_size * 0.5F;
    f32 t = std::max(t_min, surface);
    // The closest approach is measured over every step EXCEPT the last few, and a ray that hits
    // within those few never got a chance to approach anything, so it starts at "nothing was near".
    //
    // The delay is the whole subtlety. A march that ends in a hit ends by definition with distances
    // below the surface threshold, and the two or three steps before it are the descent onto that
    // surface — folding them in reports every straight-on hit as a graze, which is what the first
    // form did and which put every software hit in the engine at the confidence floor. The delayed
    // window measures whether the ray came near something OTHER than what it hit.
    constexpr u32 kApproachDelay = 3;
    f32 recent[kApproachDelay] = {1.0e6F, 1.0e6F, 1.0e6F};
    u32 recent_slot = 0;
    f32 closest = 1.0e6F;
    constexpr u32 kMaxSteps = 192;
    for (u32 step = 0; step < kMaxSteps; ++step) {
        if (t > max_distance) {
            // A clean miss: every step counts, including the last few, because there was no
            // surface to descend onto.
            for (const f32 value : recent) {
                closest = std::min(closest, value);
            }
            hit.closest_approach_metres = closest;
            return hit;
        }
        const Vec3 position = ray.at(t);
        const f32 d = distance(position);
        if (d < surface) {
            hit.hit = true;
            hit.t = t;
            hit.position = position;
            // The gradient of the field is the surface normal, and central differences over one
            // voxel is the cheapest estimate that is not biased along an axis.
            const f32 h = levels_[0].voxel_size;
            hit.normal = normalized_or(Vec3{distance(position + Vec3{h, 0.0F, 0.0F}) -
                                                distance(position - Vec3{h, 0.0F, 0.0F}),
                                            distance(position + Vec3{0.0F, h, 0.0F}) -
                                                distance(position - Vec3{0.0F, h, 0.0F}),
                                            distance(position + Vec3{0.0F, 0.0F, h}) -
                                                distance(position - Vec3{0.0F, 0.0F, h})},
                                       -ray.direction);
            // The closest approach BEFORE the terminating step. Including it would report every hit
            // as a graze — a ray that hits ends by definition with a distance below the surface
            // threshold — and the confidence built on it would be at its floor for every software
            // hit in the engine. That was the first form and it was wrong.
            hit.closest_approach_metres = closest;
            return hit;
        }
        closest = std::min(closest, recent[recent_slot]);
        recent[recent_slot] = d;
        recent_slot = (recent_slot + 1) % kApproachDelay;
        t += std::max(d, surface);
    }
    hit.exhausted = true;
    for (const f32 value : recent) {
        closest = std::min(closest, value);
    }
    hit.closest_approach_metres = closest;
    return hit;
}

f32 DistanceField::sky_visibility(Vec3 position, Vec3 normal, u32 rays) const noexcept {
    if (rays == 0 || levels_.empty()) {
        return 1.0F;
    }
    f32 open = 0.0F;
    for (u32 index = 0; index < rays; ++index) {
        open += sky_visibility_ray(position, normal, index, rays);
    }
    return open / static_cast<f32>(rays);
}

f32 DistanceField::sky_visibility_ray(Vec3 position, Vec3 normal, u32 index,
                                      u32 count) const noexcept {
    if (count == 0 || levels_.empty()) {
        return 1.0F;
    }
    const f32 reach = settings_.base_extent_metres * static_cast<f32>(1U << (settings_.levels - 1));
    Ray ray;
    ray.origin = position + (normal * (levels_[0].voxel_size * 2.0F));
    ray.direction = hemisphere_direction(normal, index, count);
    const SphereTraceHit hit = sphere_trace(ray, reach);
    if (hit.hit) {
        return 0.0F;
    }
    // A cone that grazed a surface is partly occluded, which is what makes this a soft answer
    // rather than a stair-stepped one. The width the closest approach is measured against is four
    // voxels of the finest level: closer than that and the ray was inside the cone a surface
    // subtends at this resolution.
    return math::clamp(hit.closest_approach_metres / (levels_[0].voxel_size * 4.0F), 0.0F, 1.0F);
}

}  // namespace cy::rendering::gi
