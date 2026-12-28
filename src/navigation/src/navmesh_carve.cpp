// SPDX-License-Identifier: MIT
// Cutting the polygons of a mesh along its obstacles. See `NavMesh::set_carving`.
//
// A polygon that an obstacle covers in part is split along the obstacle's sides. That puts new
// corners on edges it shares with others, which get the same corners, in the same tile by the
// edge's name and in the next by where it lies: an edge joins two polygons only when both have all
// of it. Every carving starts from the polygons as they were baked, so an obstacle that is taken
// away leaves nothing behind.
//
// A tile has some thousand polygons, and the sides of a house go through a hundred. Only those are
// taken apart, with those beside them that get a corner: the rest are copied as they were baked,
// joined as they were then.

#include <cy/navigation/navmesh.h>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace cy::navigation {
namespace detail {

/// What a cut tile is made of. An edge is in `loose` when the cutting may have changed who is
/// across it, and otherwise `beside` says who.
struct CutTile {
    Array<Vec3> vertices;
    Array<NavPoly> polys;
    Array<Aabb> bounds;
    Array<u32> corners;
    Array<u32> beside;
    Array<TileEdge> loose;

    explicit CutTile(Allocator& allocator) noexcept
        : vertices(allocator),
          polys(allocator),
          bounds(allocator),
          corners(allocator),
          beside(allocator),
          loose(allocator) {}
};

}  // namespace detail

namespace {

using detail::CutTile;
using detail::kNobody;
using detail::TileEdge;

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

/// Whether a side goes through `box`, or may: no side does through what is all inside, or all
/// beyond one of them.
[[nodiscard]] bool goes_through(const Outline& outline, const Aabb& box) noexcept {
    bool all_inside = true;
    for (u32 index = 0; index < outline.count; ++index) {
        const Side& side = outline.sides[index];
        const Vec3 nearest{side.nx > 0.0F ? box.min.x : box.max.x, 0.0F,
                           side.nz > 0.0F ? box.min.z : box.max.z};
        const Vec3 farthest{side.nx > 0.0F ? box.max.x : box.min.x, 0.0F,
                            side.nz > 0.0F ? box.max.z : box.min.z};
        if (side.beyond(nearest) >= 0.0F) {
            return false;
        }
        all_inside = all_inside && side.beyond(farthest) <= 0.0F;
    }
    return !all_inside;
}

/// The polygons of one tile while they are cut.
class Cutter {
public:
    Cutter(Allocator& allocator, const detail::BakedTile& baked) noexcept
        : allocator_(&allocator),
          baked_(&baked),
          corners_(allocator),
          loops_(allocator),
          whole_(allocator),
          loop_of_(allocator),
          splits_(allocator) {
        keep(corners_.append(baked.data.vertices()));
        keep(loop_of_.resize(baked.data.polys().size()));
        std::ranges::fill(loop_of_, kNobody);
        own_ = corners_.size();
    }

    void cut(const NavObstacleShape& shape) {
        const Outline outline = outline_of(shape);
        const Aabb box = shape.extent().expanded(kUnderfoot);
        const auto meets = [&](const Aabb& bounds) {
            return bounds.intersects(box) && goes_through(outline, bounds);
        };
        for (u32 poly = 0; poly < loop_of_.size(); ++poly) {
            if (loop_of_[poly] == kNobody && meets(baked_->bounds[poly])) {
                take_apart(poly);
            }
        }
        const usize before = loops_.size();
        for (usize index = 0; index < before; ++index) {
            if (meets(bounds_of(loops_[index].corners))) {
                cut(index, outline);
            }
        }
        own_ = corners_.size();
    }

    /// Corners of the tiles beside this one, which edges on the border take too.
    void take_corners(Array<Vec3>& beside) {
        // In an order of their own, whichever tile was cut first.
        std::ranges::sort(beside, [](Vec3 a, Vec3 b) {
            return std::tuple(a.x, a.z, a.y) < std::tuple(b.x, b.z, b.y);
        });
        for (const TileEdge& edge : baked_->rim.span()) {
            Aabb near = Aabb::empty();
            near.grow(corners_[edge.from]);
            near.grow(corners_[edge.to]);
            near = near.expanded(kSamePlace);
            for (const Vec3 place : beside) {
                if (within(near, place)) {
                    split_at(edge.from, edge.to, place);
                }
            }
        }
    }

    /// The tile's polygons, with every corner that was put on their edges.
    void finish(CutTile& out) {
        take_apart_neighbours();
        Array<u32> loop(*allocator_);
        Array<Fan> fans(*allocator_);
        const Span<const NavPoly> polys = baked_->data.polys();
        for (u32 poly = 0; poly < polys.size(); ++poly) {
            if (loop_of_[poly] == kNobody) {
                copy(poly, out);
            } else {
                emit(loops_[loop_of_[poly]], loop, fans, out);
            }
        }
        for (const Loop& piece : loops_.span()) {
            if (piece.poly == kNobody) {
                emit(piece, loop, fans, out);
            }
        }
        // The first triangle of a fan is where its polygon was, so that each keeps its number.
        for (const Fan& fan : fans.span()) {
            emit({fan.corners, 3U}, fan.like, out);
        }
        out.vertices = std::move(corners_);
    }

    /// The corners that obstacles put on edges, without those taken from other tiles.
    [[nodiscard]] Span<const Vec3> new_corners() const noexcept {
        const usize baked = baked_->data.vertices().size();
        return corners_.span().subspan(baked, own_ - baked);
    }
    [[nodiscard]] bool complete() const noexcept { return complete_; }
    /// Whether it has a new corner on the edge of a tile of those bounds.
    [[nodiscard]] bool reaches(const Aabb& tile) const noexcept {
        const Aabb near = tile.expanded(kSamePlace);
        return std::ranges::any_of(new_corners(), [&](Vec3 place) { return within(near, place); });
    }
    /// Whether the polygons are others than they were. One cut from corner to corner has no more
    /// corners than before.
    [[nodiscard]] bool changed() const noexcept {
        return !splits_.empty() || loops_.size() != whole_.size();
    }

    /// Seen from above.
    [[nodiscard]] static bool within(const Aabb& bounds, Vec3 place) noexcept {
        return place.x >= bounds.min.x && place.x <= bounds.max.x && place.z >= bounds.min.z &&
               place.z <= bounds.max.z;
    }

private:
    struct Loop {
        Array<u32> corners;
        NavPoly like;
        /// The baked polygon whose place it has. `kNobody` for what was cut off one.
        u32 poly = kNobody;
    };
    struct Fan {
        u32 corners[3] = {};
        NavPoly like;
    };
    /// The corner put on the edge between `low` and `high`, whose halves may be split again.
    struct Split {
        u32 low = 0;
        u32 high = 0;
        u32 corner = 0;
    };

    void keep(const Status& status) noexcept { complete_ = complete_ && status.has_value(); }

    template <class T>
    static void shorten(Array<T>& array, usize size) noexcept {
        while (array.size() > size) {
            array.pop_back();
        }
    }

    void add(Span<const u32> corners, const NavPoly& like, u32 poly = kNobody) {
        Loop loop{Array<u32>(*allocator_), like, poly};
        keep(loop.corners.append(corners));
        keep(loops_.push_back(std::move(loop)));
    }

    [[nodiscard]] Span<const u32> corners_of(const NavPoly& poly) const noexcept {
        return baked_->data.corners().subspan(poly.first_corner, poly.corner_count);
    }

    /// Makes a loop of a baked polygon, to cut or to put corners on.
    void take_apart(u32 poly) {
        if (loop_of_[poly] != kNobody) {
            return;
        }
        loop_of_[poly] = static_cast<u32>(loops_.size());
        const NavPoly& like = baked_->data.polys()[poly];
        add(corners_of(like), like, poly);
        keep(whole_.push_back(poly));
    }

    /// Takes apart every polygon with a new corner on an edge: those on the rim, and those beside
    /// one that was cut.
    void take_apart_neighbours() {
        for (const TileEdge& edge : baked_->rim.span()) {
            if (find(std::min(edge.from, edge.to), std::max(edge.from, edge.to)) != nullptr) {
                take_apart(edge.poly);
            }
        }
        const usize cut = whole_.size();
        for (usize index = 0; index < cut; ++index) {
            const NavPoly& poly = baked_->data.polys()[whole_[index]];
            const Span<const u32> loop = corners_of(poly);
            for (u32 edge = 0; edge < loop.size(); ++edge) {
                const u32 other = baked_->beside[poly.first_corner + edge];
                const auto [low, high] = std::minmax(loop[edge], loop[(edge + 1U) % loop.size()]);
                if (other != kNobody && find(low, high) != nullptr) {
                    take_apart(other);
                }
            }
        }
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
                add(outside.span(), like);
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

    /// Puts a corner at `place` on the edge between `a` and `b`, if it lies on it and not at its
    /// end.
    void split_at(u32 a, u32 b, Vec3 place) {
        u32 low = std::min(a, b);
        u32 high = std::max(a, b);
        f32 share = 0.0F;
        while (lies_on(low, high, place, share)) {
            const Split* known = find(low, high);
            if (known == nullptr) {
                (void)put(low, high, corners_[low] + ((corners_[high] - corners_[low]) * share));
                return;
            }
            // Into the half that it is in, whose own ends are where it may already be.
            const u32 middle = known->corner;
            f32 unused = 0.0F;
            const bool first = lies_on(std::min(low, middle), std::max(low, middle), place, unused);
            const u32 end = first ? low : high;
            low = std::min(end, middle);
            high = std::max(end, middle);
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

    void copy(u32 index, CutTile& out) {
        NavPoly poly = baked_->data.polys()[index];
        const Span<const u32> loop = corners_of(poly);
        const Span<const u32> beside =
            baked_->beside.span().subspan(poly.first_corner, loop.size());
        poly.first_corner = static_cast<u32>(out.corners.size());
        for (u32 edge = 0; edge < loop.size(); ++edge) {
            const bool same = beside[edge] != kNobody && loop_of_[beside[edge]] == kNobody;
            if (!same) {
                keep(out.loose.push_back(TileEdge{loop[edge], loop[(edge + 1U) % loop.size()],
                                                  index, poly.first_corner + edge}));
            }
            keep(out.beside.push_back(same ? beside[edge] : kNobody));
        }
        keep(out.corners.append(loop));
        keep(out.bounds.push_back(baked_->bounds[index]));
        keep(out.polys.push_back(poly));
    }

    void emit(const Loop& loop, Array<u32>& whole, Array<Fan>& fans, CutTile& out) {
        follow_all(loop.corners, whole);
        if (whole.size() > kMaxPolyVertices) {
            fan(whole, loop.like, fans);
        }
        emit(whole.span(), loop.like, out);
    }

    void emit(Span<const u32> corners, const NavPoly& like, CutTile& out) {
        NavPoly poly = like;
        poly.first_corner = static_cast<u32>(out.corners.size());
        poly.corner_count = static_cast<u8>(corners.size());
        const auto index = static_cast<u32>(out.polys.size());
        Aabb bounds;
        Vec3 sum;
        for (u32 edge = 0; edge < corners.size(); ++edge) {
            bounds.grow(corners_[corners[edge]]);
            sum = sum + corners_[corners[edge]];
            keep(out.loose.push_back(TileEdge{corners[edge], corners[(edge + 1U) % corners.size()],
                                              index, poly.first_corner + edge}));
            keep(out.beside.push_back(kNobody));
        }
        poly.centre = sum * (1.0F / static_cast<f32>(corners.size()));
        keep(out.corners.append(corners));
        keep(out.bounds.push_back(bounds));
        keep(out.polys.push_back(poly));
    }

    /// Triangles round a new corner in the middle, for one with more corners than a polygon has:
    /// the first in `loop`, and the others in `fans`.
    void fan(Array<u32>& loop, const NavPoly& like, Array<Fan>& fans) {
        Vec3 sum;
        for (const u32 corner : loop.span()) {
            sum = sum + corners_[corner];
        }
        const u32 middle = static_cast<u32>(corners_.size());
        keep(corners_.push_back(sum * (1.0F / static_cast<f32>(loop.size()))));
        for (usize edge = 1; edge < loop.size(); ++edge) {
            keep(fans.push_back(Fan{{middle, loop[edge], loop[(edge + 1U) % loop.size()]}, like}));
        }
        const u32 first[3] = {middle, loop[0], loop[1]};
        loop.clear();
        keep(loop.append({first, 3U}));
    }

    Allocator* allocator_;
    const detail::BakedTile* baked_;
    Array<Vec3> corners_;
    Array<Loop> loops_;
    /// The baked polygons that were taken apart, and which loop each became.
    Array<u32> whole_;
    Array<u32> loop_of_;
    Array<Split> splits_;
    usize own_ = 0;
    bool complete_ = true;
};

/// Those of `places` within `near`, added to `out`.
[[nodiscard]] Status add_near(Span<const Vec3> places, const Aabb& near, Array<Vec3>& out) {
    Status added = ok();
    for (const Vec3 place : places) {
        added = added && Cutter::within(near, place) ? out.push_back(place) : added;
    }
    return added;
}

/// The corners of a tile's border within `near`: each begins an edge of its rim.
[[nodiscard]] Status add_rim(Span<const TileEdge> rim, Span<const Vec3> corners, const Aabb& near,
                             Array<Vec3>& out) {
    Status added = ok();
    for (const TileEdge& edge : rim) {
        added = added ? add_near({&corners[edge.from], 1U}, near, out) : added;
    }
    return added;
}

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
        Cutter cutter(allocator(), tile.baked);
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
    Array<Vec3> places(allocator());
    for (usize index = 0; index < slots.size(); ++index) {
        places.clear();
        const Aabb near = tiles_[slots[index]].bounds.expanded(kSamePlace);
        for (const u32 other : slots_beside(slots[index])) {
            if (other == kNobody) {
                continue;
            }
            const Tile& tile = tiles_[other];
            const auto* const cut = std::ranges::find(slots, other);
            Status listed = ok();
            if (cut == slots.end()) {
                listed = add_rim(tile.rim.span(), tile.vertices.span(), near, places);
            } else {
                const Cutter& cutter = cutters[static_cast<usize>(cut - slots.begin())];
                listed = add_rim(tile.baked.rim.span(), tile.baked.data.vertices(), near, places);
                listed = listed ? add_near(cutter.new_corners(), near, places) : listed;
            }
            if (!listed) {
                return listed;
            }
        }
        cutters[index].take_corners(places);
    }
    for (usize index = 0; index < slots.size(); ++index) {
        Cutter& cutter = cutters[index];
        Tile& tile = tiles_[slots[index]];
        if (cutter.complete() && !cutter.changed() && !tile.cut) {
            reapply_obstacles(slots[index]);
            continue;
        }
        const bool cut = cutter.changed();
        CutTile data(allocator());
        cutter.finish(data);
        if (!cutter.complete()) {
            return fail(ErrorCode::OutOfMemory, "cutting a navigation tile along its obstacles");
        }
        if (Status laid = lay(slots[index], data); !laid) {
            return laid;
        }
        tile.cut = cut;
    }
    return ok();
}

Status NavMesh::lay(u32 slot, CutTile& cut) noexcept {
    retire(slot);
    Tile& tile = tiles_[slot];
    tile.vertices = std::move(cut.vertices);
    tile.polys = std::move(cut.polys);
    tile.poly_bounds = std::move(cut.bounds);
    tile.corners = std::move(cut.corners);
    if (Status sized = tile.neighbours.resize(cut.beside.size()); !sized) {
        return sized;
    }
    for (usize edge = 0; edge < cut.beside.size(); ++edge) {
        const u32 other = cut.beside[edge];
        tile.neighbours[edge] =
            other == kNobody ? kInvalidPoly : PolyRef::make(slot, tile.salt, other);
    }
    TileChange change;
    return settle(slot, cut.loose, change);
}

}  // namespace cy::navigation
