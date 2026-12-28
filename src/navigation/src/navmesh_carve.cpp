// SPDX-License-Identifier: MIT
// Cutting the polygons of a mesh along its obstacles. See `NavMesh::set_carving`.
//
// A polygon that an obstacle covers in part is split along the obstacle's sides. That puts new
// corners on edges it shares with others, which get the same corners, in the same tile by the
// edge's name and in the next by where it lies: an edge joins two polygons only when both have all
// of it. Every carving starts from the polygons as they were baked, so an obstacle that is taken
// away leaves nothing behind.

#include <cy/navigation/navmesh.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace cy::navigation {
namespace {

/// How near a corner lies to a line to be on it: nothing is cut off that is thinner.
constexpr f32 kOnLine = 0.005F;
/// How near two tiles' corners are the same: `connect_across` allows a centimetre.
constexpr f32 kSamePlace = 0.009F;
/// How far beside an edge a corner of the next tile is on it. Less than `kOnLine`, or a side that
/// runs along a border just off it would put its corners there.
constexpr f32 kBesideEdge = 0.002F;

/// How far under an obstacle's foot the ground may lie that it stands on.
constexpr f32 kUnderfoot = 0.01F;

/// One side of an obstacle, seen from above: inside is where `x * nx + z * nz <= limit`.
struct Side {
    f32 nx = 0.0F;
    f32 nz = 0.0F;
    f32 limit = 0.0F;

    [[nodiscard]] f32 beyond(Vec3 point) const noexcept {
        const f32 off = (point.x * nx) + (point.z * nz) - limit;
        return std::fabs(off) <= kOnLine ? 0.0F : off;
    }
};

struct Outline {
    Side sides[8];
    u32 count = 0;
};

/// A box's four sides, and eight round a cylinder.
[[nodiscard]] Outline outline_of(const NavObstacleShape& shape) noexcept {
    const Aabb box = shape.extent();
    Outline out;
    out.sides[0] = {1.0F, 0.0F, box.max.x};
    out.sides[1] = {-1.0F, 0.0F, -box.min.x};
    out.sides[2] = {0.0F, 1.0F, box.max.z};
    out.sides[3] = {0.0F, -1.0F, -box.min.z};
    out.count = 4;
    if (shape.radius > 0.0F) {
        constexpr f32 kDiagonal = 0.70710678F;
        for (const f32 x : {-kDiagonal, kDiagonal}) {
            for (const f32 z : {-kDiagonal, kDiagonal}) {
                out.sides[out.count++] = {
                    x, z, (shape.centre.x * x) + (shape.centre.z * z) + shape.radius};
            }
        }
    }
    return out;
}

/// The polygons of one tile while they are cut.
class Cutter {
public:
    explicit Cutter(Allocator& allocator) noexcept
        : allocator_(&allocator), corners_(allocator), loops_(allocator), splits_(allocator) {}

    void start(Span<const Vec3> vertices, Span<const NavPoly> polys, Span<const u32> corners) {
        Array<u32> loop(*allocator_);
        keep(corners_.append(vertices));
        for (const NavPoly& poly : polys) {
            loop.clear();
            keep(loop.append(corners.subspan(poly.first_corner, poly.corner_count)));
            add(loop, poly);
        }
        baked_ = loops_.size();
        baked_corners_ = corners_.size();
    }

    void cut(const NavObstacleShape& shape) {
        const Outline outline = outline_of(shape);
        const Aabb box = shape.extent().expanded(kUnderfoot);
        const usize before = loops_.size();
        for (usize index = 0; index < before; ++index) {
            if (bounds_of(loops_[index].corners).intersects(box)) {
                cut(index, outline);
            }
        }
    }

    /// Corners of the tiles beside this one, which edges on the border take too.
    void take_corners(Span<const Vec3> beside) {
        const Aabb whole = bounds_of(corners_).expanded(kSamePlace);
        Array<Vec3> shared(*allocator_);
        for (const Vec3 place : beside) {
            if (within(whole, place)) {
                keep(shared.push_back(place));
            }
        }
        for (const Loop& loop : loops_.span()) {
            const Aabb near = bounds_of(loop.corners).expanded(kSamePlace);
            for (const Vec3 place : shared) {
                if (within(near, place)) {
                    split_at(loop.corners, place);
                }
            }
        }
    }

    /// The tile's polygons, with every corner that was put on their edges.
    void finish(NavTileData& out) {
        Array<u32> whole(*allocator_);
        for (const Loop& loop : loops_.span()) {
            follow_all(loop.corners, whole);
            if (whole.size() <= kMaxPolyVertices) {
                emit(whole.span(), loop.like, out);
            } else {
                fan(whole, loop.like, out);
            }
        }
        keep(out.vertices().append(corners_.span()));
    }

    [[nodiscard]] Span<const Vec3> corners() const noexcept { return corners_.span(); }
    [[nodiscard]] bool complete() const noexcept { return complete_; }
    /// Whether it has a new corner on the edge of a tile of those bounds.
    [[nodiscard]] bool reaches(const Aabb& tile) const noexcept {
        const Aabb near = tile.expanded(kSamePlace);
        return std::ranges::any_of(corners_.span().subspan(baked_corners_),
                                   [&](Vec3 place) { return within(near, place); });
    }
    /// Whether the polygons are others than they were. One cut from corner to corner has no more
    /// corners than before.
    [[nodiscard]] bool changed() const noexcept {
        return !splits_.empty() || loops_.size() != baked_;
    }

private:
    struct Loop {
        Array<u32> corners;
        NavPoly like;
    };
    /// The corner put on the edge between `low` and `high`, whose halves may be split again.
    struct Split {
        u32 low = 0;
        u32 high = 0;
        u32 corner = 0;
    };

    void keep(const Status& status) noexcept { complete_ = complete_ && status.has_value(); }

    /// Seen from above.
    [[nodiscard]] static bool within(const Aabb& bounds, Vec3 place) noexcept {
        return place.x >= bounds.min.x && place.x <= bounds.max.x && place.z >= bounds.min.z &&
               place.z <= bounds.max.z;
    }

    template <class T>
    static void shorten(Array<T>& array, usize size) noexcept {
        while (array.size() > size) {
            array.pop_back();
        }
    }

    void add(const Array<u32>& corners, const NavPoly& like) {
        Loop loop{Array<u32>(*allocator_), like};
        keep(loop.corners.append(corners.span()));
        keep(loops_.push_back(std::move(loop)));
    }

    [[nodiscard]] static Aabb bounds_of(const Array<Vec3>& places) noexcept {
        Aabb bounds = Aabb::empty();
        for (const Vec3 place : places) {
            bounds.grow(place);
        }
        return bounds;
    }

    [[nodiscard]] Aabb bounds_of(const Array<u32>& loop) const noexcept {
        Aabb bounds = Aabb::empty();
        for (const u32 corner : loop.span()) {
            bounds.grow(corners_[corner]);
        }
        return bounds;
    }

    /// Splits one polygon along the sides, one after another: what is beyond a side is done, and
    /// the rest goes on to the next. A polygon that has nothing inside them all stays whole.
    void cut(usize index, const Outline& outline) {
        const NavPoly like = loops_[index].like;
        const usize before = loops_.size();
        const usize corners = corners_.size();
        const usize splits = splits_.size();
        Array<u32> rest(*allocator_);
        Array<u32> inside(*allocator_);
        Array<u32> outside(*allocator_);
        // With what others put on its edges, so that no edge is ever split at two places.
        follow_all(loops_[index].corners, rest);
        for (u32 side = 0; side < outline.count; ++side) {
            divide(rest, outline.sides[side], inside, outside);
            if (inside.size() < 3U) {
                // Nobody has seen the corners it made, and nobody may find them later.
                shorten(loops_, before);
                shorten(corners_, corners);
                shorten(splits_, splits);
                return;
            }
            if (outside.size() >= 3U) {
                add(outside, like);
            }
            std::swap(rest, inside);
        }
        std::swap(loops_[index].corners, rest);
    }

    /// Splits `loop` in two along `side`. The two share the corners at which it goes over the line,
    /// and no others: of a run that lies on it the last, the rest being of the part it comes from.
    void divide(const Array<u32>& loop, const Side& side, Array<u32>& inside, Array<u32>& outside) {
        inside.clear();
        outside.clear();
        f32 last = last_beyond(loop, side);
        for (usize edge = 0; edge < loop.size() && last != 0.0F; ++edge) {
            const u32 from = loop[edge];
            const u32 to = loop[(edge + 1U) % loop.size()];
            const f32 here = side.beyond(corners_[from]);
            const f32 there = side.beyond(corners_[to]);
            last = here != 0.0F ? here : last;
            const bool over = last * there < 0.0F;
            Array<u32>& part = last < 0.0F ? inside : outside;
            Array<u32>& other = last < 0.0F ? outside : inside;
            keep(part.push_back(from));
            if (over && here == 0.0F) {
                keep(other.push_back(from));
            } else if (over) {
                const u32 between = split(from, to, side);
                keep(part.push_back(between));
                keep(other.push_back(between));
            }
        }
    }

    /// How far beyond `side` the last corner of `loop` is that is not on it. 0 when all are.
    [[nodiscard]] f32 last_beyond(const Array<u32>& loop, const Side& side) const noexcept {
        for (usize back = loop.size(); back > 0; --back) {
            if (const f32 off = side.beyond(corners_[loop[back - 1U]]); off != 0.0F) {
                return off;
            }
        }
        return 0.0F;
    }

    /// A new corner where `side` crosses an edge that nobody has split.
    [[nodiscard]] u32 split(u32 a, u32 b, const Side& side) {
        const u32 low = std::min(a, b);
        const u32 high = std::max(a, b);
        const Vec3 from = corners_[low];
        const Vec3 to = corners_[high];
        const f32 start = side.beyond(from);
        const f32 share = start / (start - side.beyond(to));
        return put(low, high, from + ((to - from) * share));
    }

    [[nodiscard]] u32 put(u32 low, u32 high, Vec3 place) {
        const u32 corner = static_cast<u32>(corners_.size());
        keep(corners_.push_back(place));
        keep(splits_.push_back(Split{low, high, corner}));
        return complete_ ? corner : low;
    }

    [[nodiscard]] const Split* find(u32 low, u32 high) const noexcept {
        const auto* const found = std::ranges::find_if(
            splits_, [&](const Split& split) { return split.low == low && split.high == high; });
        return found == splits_.end() ? nullptr : found;
    }

    /// Puts a corner at `place` on the edge of `loop` that it lies on, if any and not at its end.
    void split_at(const Array<u32>& loop, Vec3 place) {
        for (usize edge = 0; edge < loop.size(); ++edge) {
            u32 low = std::min(loop[edge], loop[(edge + 1U) % loop.size()]);
            u32 high = std::max(loop[edge], loop[(edge + 1U) % loop.size()]);
            f32 share = 0.0F;
            while (lies_on(low, high, place, share)) {
                const Split* known = find(low, high);
                if (known == nullptr) {
                    (void)put(low, high,
                              corners_[low] + ((corners_[high] - corners_[low]) * share));
                    return;
                }
                // Into the half that it is in, whose own ends are where it may already be.
                const u32 middle = known->corner;
                f32 unused = 0.0F;
                const bool first =
                    lies_on(std::min(low, middle), std::max(low, middle), place, unused);
                const u32 end = first ? low : high;
                low = std::min(end, middle);
                high = std::max(end, middle);
            }
        }
    }

    /// Whether `place` is on the edge, seen from above, and farther than a corner from both ends.
    [[nodiscard]] bool lies_on(u32 low, u32 high, Vec3 place, f32& share) const noexcept {
        const Vec3 from = corners_[low];
        const f32 dx = corners_[high].x - from.x;
        const f32 dz = corners_[high].z - from.z;
        const f32 length = std::sqrt((dx * dx) + (dz * dz));
        if (length <= 2.0F * kSamePlace) {
            return false;
        }
        const f32 along = (((place.x - from.x) * dx) + ((place.z - from.z) * dz)) / length;
        const f32 aside = (((place.x - from.x) * dz) - ((place.z - from.z) * dx)) / length;
        share = along / length;
        return std::fabs(aside) <= kBesideEdge && along > kSamePlace && along < length - kSamePlace;
    }

    /// `loop` with every corner that was put on its edges.
    void follow_all(const Array<u32>& loop, Array<u32>& out) {
        out.clear();
        for (usize edge = 0; edge < loop.size(); ++edge) {
            keep(out.push_back(loop[edge]));
            follow(loop[edge], loop[(edge + 1U) % loop.size()], out);
        }
    }

    /// Adds the corners put between `from` and `to`, in that order.
    void follow(u32 from, u32 to, Array<u32>& out) {
        const Split* known = find(std::min(from, to), std::max(from, to));
        if (known == nullptr) {
            return;
        }
        const u32 corner = known->corner;
        follow(from, corner, out);
        keep(out.push_back(corner));
        follow(corner, to, out);
    }

    void emit(Span<const u32> corners, const NavPoly& like, NavTileData& out) {
        NavPoly poly = like;
        poly.first_corner = static_cast<u32>(out.corners().size());
        poly.corner_count = static_cast<u8>(corners.size());
        keep(out.corners().append(corners));
        keep(out.polys().push_back(poly));
    }

    /// Triangles round a new corner in the middle, for one with more corners than a polygon has.
    void fan(const Array<u32>& loop, const NavPoly& like, NavTileData& out) {
        Vec3 sum;
        for (const u32 corner : loop.span()) {
            sum = sum + corners_[corner];
        }
        const u32 middle = static_cast<u32>(corners_.size());
        keep(corners_.push_back(sum * (1.0F / static_cast<f32>(loop.size()))));
        for (usize edge = 0; edge < loop.size(); ++edge) {
            const u32 triangle[3] = {middle, loop[edge], loop[(edge + 1U) % loop.size()]};
            emit({triangle, 3U}, like, out);
        }
    }

    Allocator* allocator_;
    Array<Vec3> corners_;
    Array<Loop> loops_;
    Array<Split> splits_;
    usize baked_ = 0;
    usize baked_corners_ = 0;
    bool complete_ = true;
};

[[nodiscard]] bool beside(TileCoord a, TileCoord b) noexcept {
    return a.layer == b.layer && std::abs(a.x - b.x) + std::abs(a.z - b.z) == 1;
}

}  // namespace

bool NavObstacleShape::outlines(Vec3 point) const noexcept {
    const Aabb box = extent().expanded(kUnderfoot);
    const Outline outline = outline_of(*this);
    const bool any_height = radius > 0.0F && height <= 0.0F;
    return (any_height || (point.y >= box.min.y && point.y <= box.max.y)) &&
           std::all_of(outline.sides, outline.sides + outline.count,
                       [&](const Side& side) { return side.beyond(point) <= 0.0F; });
}

Status NavMesh::carve(const Aabb& where) noexcept {
    Array<u32> slots(allocator());
    Array<Cutter> cutters(allocator());
    const auto prepare = [&](u32 slot) -> Status {
        const Tile& tile = tiles_[slot];
        Cutter cutter(allocator());
        cutter.start(tile.baked.vertices(), tile.baked.polys(), tile.baked.corners());
        for (const ObstacleEntry& entry : obstacles_.span()) {
            if (entry.live && tile.bounds.intersects(entry.shape.extent())) {
                cutter.cut(entry.shape);
            }
        }
        if (Status pushed = cutters.push_back(std::move(cutter)); !pushed) {
            return pushed;
        }
        return slots.push_back(slot);
    };
    // The tiles under it. Then those beside them whose edges get a corner, or had one.
    for (u32 slot = 0; slot < tiles_.size(); ++slot) {
        if (tiles_[slot].resident && tiles_[slot].bounds.intersects(where)) {
            if (Status ready = prepare(slot); !ready) {
                return ready;
            }
        }
    }
    const usize under = slots.size();
    const auto shares = [&](u32 slot) {
        for (usize index = 0; index < under; ++index) {
            if (beside(tile_coords_[slot], tile_coords_[slots[index]]) &&
                (tiles_[slot].cut || cutters[index].reaches(tiles_[slot].bounds))) {
                return true;
            }
        }
        return false;
    };
    for (u32 slot = 0; slot < tiles_.size(); ++slot) {
        if (tiles_[slot].resident && std::ranges::find(slots, slot) == slots.end() &&
            shares(slot)) {
            if (Status ready = prepare(slot); !ready) {
                return ready;
            }
        }
    }
    for (usize index = 0; index < slots.size(); ++index) {
        for (u32 other = 0; other < tiles_.size(); ++other) {
            if (!tiles_[other].resident ||
                !beside(tile_coords_[slots[index]], tile_coords_[other])) {
                continue;
            }
            const auto* const cut = std::ranges::find(slots, other);
            cutters[index].take_corners(
                cut == slots.end() ? tiles_[other].vertices.span()
                                   : cutters[static_cast<usize>(cut - slots.begin())].corners());
        }
    }
    for (usize index = 0; index < slots.size(); ++index) {
        Cutter& cutter = cutters[index];
        Tile& tile = tiles_[slots[index]];
        if (cutter.complete() && !cutter.changed() && !tile.cut) {
            reapply_obstacles(slots[index]);
            continue;
        }
        tile.cut = cutter.changed();
        NavTileData data(allocator());
        data.coord = tile_coords_[slots[index]];
        cutter.finish(data);
        if (!cutter.complete()) {
            return fail(ErrorCode::OutOfMemory, "cutting a navigation tile along its obstacles");
        }
        data.finalise();
        if (const auto published = publish(slots[index], data); !published) {
            return make_unexpected(published.error());
        }
    }
    return ok();
}

}  // namespace cy::navigation
