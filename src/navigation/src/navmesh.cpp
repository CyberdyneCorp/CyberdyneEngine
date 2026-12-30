// The navigation mesh. See cy/navigation/navmesh.h for the argument; this file is the tiling, the
// adjacency and the point queries every other file in this module is written against.

#include <cy/core/base/assert.h>
#include <cy/navigation/navmesh.h>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace cy::navigation {

using detail::TileEdge;

namespace {

constexpr f32 kEdgeEpsilon = 0.01f;  ///< a centimetre: two tiles' border vertices are cooked apart

/// Whether two tiles' border vertices are one corner of the ground. A tile takes a corner's height
/// from its own cells only, so on a slope its neighbour's differs; what an agent steps over is no
/// edge.
[[nodiscard]] bool same_corner(Vec3 a, Vec3 b, f32 climb) noexcept {
    const f32 dx = a.x - b.x;
    const f32 dz = a.z - b.z;
    return (dx * dx) + (dz * dz) <= (kEdgeEpsilon * kEdgeEpsilon) &&
           std::fabs(a.y - b.y) <= std::fmax(climb, kEdgeEpsilon);
}

/// Whether `place` is within `bounds`, seen from above.
[[nodiscard]] bool above(const Aabb& bounds, Vec3 place) noexcept {
    return place.x >= bounds.min.x && place.x <= bounds.max.x && place.z >= bounds.min.z &&
           place.z <= bounds.max.z;
}

/// The closest point to `p` on the triangle `a b c`. The standard Voronoi-region form: it never
/// divides by a degenerate area, which matters because a cooked mesh does contain slivers.
[[nodiscard]] Vec3 closest_on_triangle(Vec3 a, Vec3 b, Vec3 c, Vec3 p) noexcept {
    const Vec3 ab = b - a;
    const Vec3 ac = c - a;
    const Vec3 ap = p - a;
    const f32 d1 = dot(ab, ap);
    const f32 d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        return a;
    }
    const Vec3 bp = p - b;
    const f32 d3 = dot(ab, bp);
    const f32 d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) {
        return b;
    }
    const f32 vc = (d1 * d4) - (d3 * d2);
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const f32 denominator = d1 - d3;
        const f32 v = (denominator != 0.0f) ? (d1 / denominator) : 0.0f;
        return a + (ab * v);
    }
    const Vec3 cp = p - c;
    const f32 d5 = dot(ab, cp);
    const f32 d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) {
        return c;
    }
    const f32 vb = (d5 * d2) - (d1 * d6);
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const f32 denominator = d2 - d6;
        const f32 w = (denominator != 0.0f) ? (d2 / denominator) : 0.0f;
        return a + (ac * w);
    }
    const f32 va = (d3 * d6) - (d5 * d4);
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const f32 denominator = (d4 - d3) + (d5 - d6);
        const f32 w = (denominator != 0.0f) ? ((d4 - d3) / denominator) : 0.0f;
        return b + ((c - b) * w);
    }
    const f32 denominator = va + vb + vc;
    if (denominator == 0.0f) {
        return a;
    }
    const f32 v = vb / denominator;
    const f32 w = vc / denominator;
    return a + (ab * v) + (ac * w);
}

/// The closest place to `p` on the triangle `a b c`, seen from above: how high either is does not
/// count.
[[nodiscard]] Vec3 closest_from_above(Vec3 a, Vec3 b, Vec3 c, Vec3 p) noexcept {
    const auto flat = [](Vec3 v) noexcept { return Vec3{v.x, 0.0F, v.z}; };
    Vec3 on = closest_on_triangle(flat(a), flat(b), flat(c), flat(p));
    const Vec3 up = cross(b - a, c - a);
    // A triangle that is a line from above has no plane to be on.
    const f32 rise = up.y != 0.0F ? ((up.x * (a.x - on.x)) + (up.z * (a.z - on.z))) / up.y : 0.0F;
    on.y = std::clamp(a.y + rise, std::min({a.y, b.y, c.y}), std::max({a.y, b.y, c.y}));
    return on;
}

/// Is `p` inside the convex polygon, seen from above? Winding-agnostic: it accepts a point that is
/// on the same side of every edge, whichever side that is.
[[nodiscard]] bool inside_xz(const Vec3* verts, u32 count, Vec3 p) noexcept {
    bool positive = false;
    bool negative = false;
    for (u32 index = 0; index < count; ++index) {
        const Vec3 a = verts[index];
        const Vec3 b = verts[(index + 1) % count];
        const f32 side = ((b.x - a.x) * (p.z - a.z)) - ((b.z - a.z) * (p.x - a.x));
        if (side > 1e-5f) {
            positive = true;
        } else if (side < -1e-5f) {
            negative = true;
        }
        if (positive && negative) {
            return false;
        }
    }
    return true;
}

}  // namespace

NavAreaCosts NavAreaCosts::uniform() noexcept {
    NavAreaCosts costs;
    for (f32& value : costs.multiplier) {
        value = 1.0f;
    }
    return costs;
}

bool NavObstacleShape::contains(Vec3 point) const noexcept {
    if (radius > 0.0f) {
        const f32 dx = point.x - centre.x;
        const f32 dz = point.z - centre.z;
        if (((dx * dx) + (dz * dz)) > (radius * radius)) {
            return false;
        }
        if (height <= 0.0f) {
            return true;
        }
        return point.y >= (centre.y - 0.01f) && point.y <= (centre.y + height);
    }
    return point.x >= bounds.min.x && point.x <= bounds.max.x && point.y >= bounds.min.y &&
           point.y <= bounds.max.y && point.z >= bounds.min.z && point.z <= bounds.max.z;
}

Aabb NavObstacleShape::extent() const noexcept {
    if (radius > 0.0f) {
        return Aabb::from_min_max(Vec3{centre.x - radius, centre.y, centre.z - radius},
                                  Vec3{centre.x + radius, centre.y + height, centre.z + radius});
    }
    return bounds;
}

void NavTileData::finalise() noexcept {
    bounds = Aabb::empty();
    for (const Vec3& vertex : vertices_.span()) {
        bounds.grow(vertex);
    }
    for (NavPoly& poly : polys_.span()) {
        Vec3 sum;
        u32 counted = 0;
        for (u32 corner = 0; corner < poly.corner_count; ++corner) {
            const u32 index = corners_[poly.first_corner + corner];
            if (index < vertices_.size()) {
                sum = sum + vertices_[index];
                ++counted;
            }
        }
        poly.centre = (counted != 0) ? (sum * (1.0f / static_cast<f32>(counted))) : Vec3{};
    }
}

// --- Construction
// ---------------------------------------------------------------------------------

NavMesh::NavMesh(Allocator& allocator, Name name, f32 tile_size) noexcept
    : name_(name),
      tile_size_((tile_size > 0.0f) ? tile_size : 32.0f),
      tiles_(allocator),
      tile_coords_(allocator),
      obstacles_(allocator),
      links_(allocator),
      changes_(allocator) {}

// --- What changed
// ------------------------------------------------------------------------------------------

Aabb NavMesh::whole_bounds() const noexcept {
    Aabb bounds = Aabb::empty();
    for (const Tile& tile : tiles_.span()) {
        if (tile.resident) {
            bounds.grow(tile.bounds);
        }
    }
    return bounds;
}

Aabb NavMesh::all_extents() const noexcept {
    Aabb bounds = Aabb::empty();
    for (const ObstacleEntry& entry : obstacles_) {
        if (entry.live) {
            bounds.grow(entry.shape.extent());
        }
    }
    return bounds;
}

Aabb NavMesh::footprint_of(const NavObstacleShape& shape) const noexcept {
    Aabb bounds = shape.extent();
    for (const Tile& tile : tiles_.span()) {
        if (!tile.resident || !tile.bounds.intersects(shape.extent())) {
            continue;
        }
        for (usize index = 0; index < tile.polys.size(); ++index) {
            // It marks the whole of a polygon whose centre it covers.
            if (shape.contains(tile.polys[index].centre)) {
                bounds.grow(tile.poly_bounds[index]);
            }
        }
    }
    return bounds;
}

void NavMesh::changed(const Aabb& where) noexcept {
    ++version_;
    if (changes_.size() == kChangesKept) {
        changes_.erase(0);
    }
    if (!changes_.push_back(Change{version_, where})) {
        changes_.clear();  // it cannot say, so `changed_since` answers with all of it
    }
}

Aabb NavMesh::changed_since(u32 version) const noexcept {
    if (version == version_) {
        return Aabb::empty();
    }
    if (changes_.empty() || changes_[0].version > version + 1U) {
        return whole_bounds();
    }
    Aabb bounds = Aabb::empty();
    for (const Change& change : changes_.span()) {
        if (change.version > version) {
            bounds.grow(change.where);
        }
    }
    return bounds;
}

// --- Tiles
// ------------------------------------------------------------------------------------------

u32 NavMesh::tile_slot(TileCoord coord) const noexcept {
    for (usize index = 0; index < tile_coords_.size(); ++index) {
        if (tiles_[index].resident && tile_coords_[index] == coord) {
            return static_cast<u32>(index);
        }
    }
    return 0xFFFFFFFFu;
}

bool NavMesh::tile_resident(TileCoord coord) const noexcept {
    return tile_slot(coord) != 0xFFFFFFFFu;
}

TileCoord NavMesh::tile_coord(u32 slot) const noexcept {
    return (slot < tile_coords_.size()) ? tile_coords_[slot] : TileCoord{};
}

Aabb NavMesh::tile_bounds(u32 slot) const noexcept {
    const Tile* tile = resident_tile(slot);
    return (tile != nullptr) ? tile->bounds : Aabb::empty();
}

TileCoord NavMesh::coord_of(Vec3 position) const noexcept {
    return TileCoord{static_cast<i32>(std::floor(position.x / tile_size_)),
                     static_cast<i32>(std::floor(position.z / tile_size_)), 0};
}

const NavMesh::Tile* NavMesh::resident_tile(u32 slot) const noexcept {
    if (slot >= tiles_.size() || !tiles_[slot].resident) {
        return nullptr;
    }
    return &tiles_[slot];
}

Expected<u32, Error> NavMesh::acquire_slot(TileCoord coord) noexcept {
    const u32 existing = tile_slot(coord);
    if (existing != 0xFFFFFFFFu) {
        return existing;
    }
    for (usize index = 0; index < tiles_.size(); ++index) {
        if (!tiles_[index].resident) {
            tile_coords_[index] = coord;
            return static_cast<u32>(index);
        }
    }
    if (tiles_.size() >= 0xFFFFFu) {
        return fail(ErrorCode::OutOfRange, "a navigation mesh holds at most 2^20 tiles");
    }
    if (Expected<Tile*, Error> slot = tiles_.emplace_back(allocator()); !slot) {
        return make_unexpected(slot.error());
    }
    if (Status pushed = tile_coords_.push_back(coord); !pushed) {
        tiles_.pop_back();
        return make_unexpected(pushed.error());
    }
    return static_cast<u32>(tiles_.size() - 1);
}

std::array<u32, 4> NavMesh::slots_beside(u32 slot) const noexcept {
    const TileCoord at = tile_coords_[slot];
    return {tile_slot({at.x - 1, at.z, at.layer}), tile_slot({at.x + 1, at.z, at.layer}),
            tile_slot({at.x, at.z - 1, at.layer}), tile_slot({at.x, at.z + 1, at.layer})};
}

void NavMesh::disconnect_tile(u32 slot) noexcept {
    // Every neighbour entry that names this slot, cleared. Only a rim leads out of its tile, and
    // only to those beside it.
    for (const u32 other : slots_beside(slot)) {
        if (other == detail::kNobody) {
            continue;
        }
        for (const TileEdge& edge : tiles_[other].rim.span()) {
            PolyRef& neighbour = tiles_[other].neighbours[edge.at];
            if (neighbour.valid() && neighbour.tile() == slot) {
                neighbour = kInvalidPoly;
            }
        }
    }
}

/// Adjacency WITHIN one tile. Two polygons share an edge when they name the same pair of vertex
/// indices in OPPOSITE ORDER — the cooked mesh welds its vertices, so this is an integer comparison
/// and not a geometric one, and the winding is what distinguishes a shared edge from two edges that
/// happen to run the same way.
///
/// `edges` are those not joined yet. Of several that could be joined, the first by position are.
/// Those that join nobody are the tile's rim.
Status NavMesh::connect_within(u32 slot, Array<TileEdge>& edges, u32& matched) noexcept {
    Tile& tile = tiles_[slot];
    std::ranges::sort(edges, [](const TileEdge& a, const TileEdge& b) {
        return std::tuple(std::min(a.from, a.to), std::max(a.from, a.to), a.at) <
               std::tuple(std::min(b.from, b.to), std::max(b.from, b.to), b.at);
    });
    const auto together = [](const TileEdge& a, const TileEdge& b) {
        return std::minmax(a.from, a.to) == std::minmax(b.from, b.to);
    };
    matched = 0;
    for (usize index = 0; index < edges.size(); ++index) {
        const TileEdge& edge = edges[index];
        for (usize next = index + 1U; next < edges.size() && together(edge, edges[next]) &&
                                      !tile.neighbours[edge.at].valid();
             ++next) {
            const TileEdge& other = edges[next];
            if (other.poly == edge.poly || other.from != edge.to ||
                tile.neighbours[other.at].valid()) {
                continue;
            }
            tile.neighbours[edge.at] = PolyRef::make(slot, tile.salt, other.poly);
            tile.neighbours[other.at] = PolyRef::make(slot, tile.salt, edge.poly);
            ++matched;
        }
    }
    tile.rim.clear();
    for (const TileEdge& edge : edges.span()) {
        if (tile.neighbours[edge.at].valid()) {
            continue;
        }
        if (Status pushed = tile.rim.push_back(edge); !pushed) {
            return pushed;
        }
    }
    std::ranges::sort(tile.rim, {}, &TileEdge::at);
    return ok();
}

Status NavMesh::edges_of(u32 slot, Array<TileEdge>& out) const noexcept {
    const Tile& tile = tiles_[slot];
    for (usize index = 0; index < tile.polys.size(); ++index) {
        const NavPoly& poly = tile.polys[index];
        for (u32 edge = 0; edge < poly.corner_count; ++edge) {
            const u32 at = poly.first_corner + edge;
            const u32 next = poly.first_corner + ((edge + 1U) % poly.corner_count);
            if (Status pushed = out.push_back(
                    TileEdge{tile.corners[at], tile.corners[next], static_cast<u32>(index), at});
                !pushed) {
                return pushed;
            }
        }
    }
    return ok();
}

/// The unmatched border edges of `slot`, against those of `other_slot`.
///
/// Two tiles cooked separately do not share vertex INDICES, so the match is geometric and over
/// border edges only. `navigation` requires a rebuilt tile to have "neighbouring tiles' adjacency
/// updated", and this is that update seen from the tile being published.
Status NavMesh::connect_across(u32 slot, u32 other_slot, u32& matched) noexcept {
    Tile& tile = tiles_[slot];
    Tile& other = tiles_[other_slot];
    // Those of either that lie along the other tile: the rest of a rim is round holes.
    const auto along = [](const Tile& owner, const Tile& far, Array<TileEdge>& out) -> Status {
        const Aabb near = far.bounds.expanded(kEdgeEpsilon);
        for (const TileEdge& edge : owner.rim.span()) {
            if (owner.neighbours[edge.at].valid() || !above(near, owner.vertices[edge.from]) ||
                !above(near, owner.vertices[edge.to])) {
                continue;
            }
            if (Status pushed = out.push_back(edge); !pushed) {
                return pushed;
            }
        }
        return ok();
    };
    Array<TileEdge> ours(allocator());
    Array<TileEdge> theirs(allocator());
    if (Status listed = along(tile, other, ours); !listed) {
        return listed;
    }
    if (Status listed = along(other, tile, theirs); !listed) {
        return listed;
    }
    for (const TileEdge& edge : ours.span()) {
        const Vec3 from = tile.vertices[edge.from];
        const Vec3 to = tile.vertices[edge.to];
        const auto* const facing = std::ranges::find_if(theirs, [&](const TileEdge& there) {
            return !other.neighbours[there.at].valid() &&
                   same_corner(from, other.vertices[there.to], profile_.max_climb) &&
                   same_corner(to, other.vertices[there.from], profile_.max_climb);
        });
        if (facing == theirs.end()) {
            continue;
        }
        // BOTH SIDES, here. An adjacency written one way is not an adjacency: a search from the
        // far tile would not find its way back, and the asymmetry would only show up in a path
        // that happened to start on the other side of the seam.
        tile.neighbours[edge.at] = PolyRef::make(other_slot, other.salt, facing->poly);
        other.neighbours[facing->at] = PolyRef::make(slot, tile.salt, edge.poly);
        ++matched;
    }
    return ok();
}

Expected<TileChange, Error> NavMesh::add_tile(NavTileData&& data) noexcept {
    data.finalise();

    const Expected<u32, Error> slot = acquire_slot(data.coord);
    if (!slot) {
        return make_unexpected(slot.error());
    }
    // What was there and what is.
    Aabb replaced = data.bounds;
    if (tiles_[*slot].resident) {
        replaced.grow(tiles_[*slot].bounds);
        ++tile_removals_;
    }
    Expected<TileChange, Error> change = publish(*slot, data);
    if (!change) {
        return change;
    }
    ++tile_builds_;
    if (carves_) {
        if (Status kept = keep_baked(*slot, std::move(data)); !kept) {
            return make_unexpected(kept.error());
        }
        if (Status carved = carve(replaced); !carved) {
            return make_unexpected(carved.error());
        }
    }
    changed(replaced);
    return change;
}

Expected<TileChange, Error> NavMesh::publish(u32 index, const NavTileData& data) noexcept {
    TileChange change;
    change.coord = data.coord;
    change.tile = index;
    change.replaced_existing = tiles_[index].resident;

    retire(index);

    Tile& tile = tiles_[index];
    tile.coord = data.coord;
    tile.bounds = data.bounds;
    tile.vertices.clear();
    tile.polys.clear();
    tile.poly_bounds.clear();
    tile.corners.clear();
    tile.neighbours.clear();

    if (Status appended = tile.vertices.append(data.vertices()); !appended) {
        return make_unexpected(appended.error());
    }
    if (Status appended = tile.polys.append(data.polys()); !appended) {
        return make_unexpected(appended.error());
    }
    if (Status appended = tile.corners.append(data.corners()); !appended) {
        return make_unexpected(appended.error());
    }
    if (Status bounded = bound_polys(tile); !bounded) {
        return make_unexpected(bounded.error());
    }
    if (Status sized = tile.neighbours.resize(tile.corners.size()); !sized) {
        return make_unexpected(sized.error());
    }
    for (PolyRef& neighbour : tile.neighbours.span()) {
        neighbour = kInvalidPoly;
    }
    Array<TileEdge> edges(allocator());
    if (Status listed = edges_of(index, edges); !listed) {
        return make_unexpected(listed.error());
    }
    tile_coords_[index] = data.coord;
    if (Status settled = settle(index, edges, change); !settled) {
        return make_unexpected(settled.error());
    }
    return change;
}

// Before anything of the new one is visible: the salt advances, so every corridor that named the
// tile stops resolving, and every neighbour's edge into it is cleared so nothing walks into freed
// storage.
void NavMesh::retire(u32 index) noexcept {
    Tile& tile = tiles_[index];
    if (!tile.resident) {
        return;
    }
    disconnect_tile(index);
    tile.salt = (tile.salt + 1) & 0xFFFFFu;
    if (tile.salt == 0) {
        tile.salt = 1;
    }
    tile.resident = false;
    --live_tiles_;
}

Status NavMesh::settle(u32 index, Array<TileEdge>& edges, TileChange& change) noexcept {
    Tile& tile = tiles_[index];
    if (Status sized = tile.obstacle_area.resize(tile.polys.size()); !sized) {
        return sized;
    }
    tile.resident = true;
    ++live_tiles_;
    if (Status within = connect_within(index, edges, change.internal_edges); !within) {
        return within;
    }
    for (const u32 other : slots_beside(index)) {
        if (other == detail::kNobody) {
            continue;
        }
        if (Status across = connect_across(index, other, change.border_edges); !across) {
            return across;
        }
    }
    if (Status linked = rebuild_links(index); !linked) {
        return linked;
    }
    reapply_obstacles(index);
    change.salt = tile.salt;
    change.polys = static_cast<u32>(tile.polys.size());
    return ok();
}

Status NavMesh::keep_baked(u32 index, NavTileData&& data) noexcept {
    Tile& tile = tiles_[index];
    detail::BakedTile& baked = tile.baked;
    baked.data = std::move(data);
    baked.bounds.clear();
    baked.beside.clear();
    baked.rim.clear();
    tile.cut = false;
    for (const PolyRef neighbour : tile.neighbours.span()) {
        const bool within = neighbour.valid() && neighbour.tile() == index;
        if (Status kept = baked.beside.push_back(within ? neighbour.poly() : detail::kNobody);
            !kept) {
            return kept;
        }
    }
    if (Status kept = baked.bounds.append(tile.poly_bounds.span()); !kept) {
        return kept;
    }
    return baked.rim.append(tile.rim.span());
}

Status NavMesh::bound_polys(Tile& tile) noexcept {
    if (Status sized = tile.poly_bounds.resize(tile.polys.size()); !sized) {
        return sized;
    }
    for (usize index = 0; index < tile.polys.size(); ++index) {
        const NavPoly& poly = tile.polys[index];
        Aabb bounds;
        for (u32 corner = 0; corner < poly.corner_count; ++corner) {
            bounds.grow(tile.vertices[tile.corners[poly.first_corner + corner]]);
        }
        tile.poly_bounds[index] = bounds;
    }
    return ok();
}

Status NavMesh::remove_tile(TileCoord coord) noexcept {
    const u32 slot = tile_slot(coord);
    if (slot == 0xFFFFFFFFu) {
        return fail(ErrorCode::NotFound, "no tile at that coordinate");
    }
    retire(slot);
    Tile& tile = tiles_[slot];
    tile.vertices.clear();
    tile.polys.clear();
    tile.poly_bounds.clear();
    tile.corners.clear();
    tile.neighbours.clear();
    tile.links.clear();
    tile.link_starts.clear();
    tile.obstacle_area.clear();
    tile.rim.clear();
    tile.baked = detail::BakedTile(allocator());
    tile.cut = false;
    ++tile_removals_;
    changed(tile.bounds);
    return ok();
}

// --- Polygons
// --------------------------------------------------------------------------------------

const NavPoly* NavMesh::poly(PolyRef ref) const noexcept {
    if (!ref.valid()) {
        return nullptr;
    }
    const Tile* tile = resident_tile(ref.tile());
    if (tile == nullptr || tile->salt != ref.salt() || ref.poly() >= tile->polys.size()) {
        return nullptr;
    }
    return &tile->polys[ref.poly()];
}

Span<const u32> NavMesh::poly_corners(PolyRef ref) const noexcept {
    const NavPoly* found = poly(ref);
    if (found == nullptr) {
        return {};
    }
    const Tile& tile = tiles_[ref.tile()];
    return {tile.corners.data() + found->first_corner, found->corner_count};
}

Span<const PolyRef> NavMesh::poly_neighbours(PolyRef ref) const noexcept {
    const NavPoly* found = poly(ref);
    if (found == nullptr) {
        return {};
    }
    const Tile& tile = tiles_[ref.tile()];
    return {tile.neighbours.data() + found->first_corner, found->corner_count};
}

Span<const Vec3> NavMesh::tile_vertices(u32 slot) const noexcept {
    const Tile* tile = resident_tile(slot);
    return (tile != nullptr) ? tile->vertices.span() : Span<const Vec3>{};
}

Span<const u32> NavMesh::tile_corners(u32 slot) const noexcept {
    const Tile* tile = resident_tile(slot);
    return (tile != nullptr) ? tile->corners.span() : Span<const u32>{};
}

u32 NavMesh::tile_poly_count(u32 slot) const noexcept {
    const Tile* tile = resident_tile(slot);
    return (tile != nullptr) ? static_cast<u32>(tile->polys.size()) : 0;
}

PolyRef NavMesh::tile_poly(u32 slot, u32 index) const noexcept {
    const Tile* tile = resident_tile(slot);
    if (tile == nullptr || index >= tile->polys.size()) {
        return kInvalidPoly;
    }
    return PolyRef::make(slot, tile->salt, index);
}

u32 NavMesh::poly_vertices(PolyRef ref, Vec3* out, u32 capacity) const noexcept {
    const NavPoly* found = poly(ref);
    if (found == nullptr || out == nullptr) {
        return 0;
    }
    const Tile& tile = tiles_[ref.tile()];
    const u32 count = (found->corner_count < capacity) ? found->corner_count : capacity;
    for (u32 index = 0; index < count; ++index) {
        out[index] = tile.vertices[tile.corners[found->first_corner + index]];
    }
    return count;
}

bool NavMesh::portal(PolyRef from, PolyRef to, Vec3& left, Vec3& right) const noexcept {
    const NavPoly* source = poly(from);
    if (source == nullptr || !to.valid()) {
        return false;
    }
    const Tile& tile = tiles_[from.tile()];
    for (u32 edge = 0; edge < source->corner_count; ++edge) {
        const usize corner = source->first_corner + edge;
        if (tile.neighbours[corner] != to) {
            continue;
        }
        left = tile.vertices[tile.corners[corner]];
        right =
            tile.vertices[tile.corners[source->first_corner + ((edge + 1) % source->corner_count)]];
        return true;
    }
    return false;
}

bool NavMesh::contains_point(PolyRef ref, Vec3 point, f32 vertical_tolerance,
                             Vec3& on_poly) const noexcept {
    Vec3 verts[kMaxPolyVertices];
    const u32 count = poly_vertices(ref, verts, kMaxPolyVertices);
    if (count < 3) {
        return false;
    }
    if (!inside_xz(verts, count, point)) {
        return false;
    }
    Vec3 best = verts[0];
    f32 best_distance = math::kInfinity;
    for (u32 index = 1; index + 1 < count; ++index) {
        const Vec3 candidate = closest_on_triangle(verts[0], verts[index], verts[index + 1], point);
        const f32 distance = length_squared(candidate - point);
        if (distance < best_distance) {
            best_distance = distance;
            best = candidate;
        }
    }
    on_poly = Vec3{point.x, best.y, point.z};
    return std::fabs(best.y - point.y) <= vertical_tolerance;
}

PolyRef NavMesh::find_nearest(Vec3 point, Vec3 extents, AreaMask areas,
                              Vec3& nearest) const noexcept {
    return find_by(point, extents, areas, &closest_on_triangle, 1.0F, nearest);
}

PolyRef NavMesh::find_under(Vec3 point, Vec3 extents, AreaMask areas, Vec3& under) const noexcept {
    // Height is there to choose between floors over one another.
    constexpr f32 kHeightCounts = 1e-4F;
    return find_by(point, extents, areas, &closest_from_above, kHeightCounts, under);
}

PolyRef NavMesh::find_by(Vec3 point, Vec3 extents, AreaMask areas,
                         Vec3 (*closest)(Vec3, Vec3, Vec3, Vec3) noexcept, f32 height_counts,
                         Vec3& nearest) const noexcept {
    const Aabb search = Aabb::from_center_extents(point, extents);
    PolyRef best = kInvalidPoly;
    f32 best_distance = math::kInfinity;
    nearest = point;

    for (usize slot = 0; slot < tiles_.size(); ++slot) {
        const Tile& tile = tiles_[slot];
        if (!tile.resident || !tile.bounds.intersects(search)) {
            continue;
        }
        for (usize poly_index = 0; poly_index < tile.polys.size(); ++poly_index) {
            if (!tile.poly_bounds[poly_index].intersects(search)) {
                continue;
            }
            const PolyRef ref =
                PolyRef::make(static_cast<u32>(slot), tile.salt, static_cast<u32>(poly_index));
            if ((area_bit(effective_area(ref)) & areas) == 0) {
                continue;
            }
            Vec3 verts[kMaxPolyVertices];
            const u32 count = poly_vertices(ref, verts, kMaxPolyVertices);
            if (count < 3) {
                continue;
            }
            for (u32 index = 1; index + 1 < count; ++index) {
                const Vec3 candidate = closest(verts[0], verts[index], verts[index + 1], point);
                // THE CANDIDATE ITSELF MUST BE WITHIN `extents`, not merely in a tile that overlaps
                // them. Rejecting only whole tiles made this function answer "the nearest polygon
                // in the tile" however far away it was, which is not what its declaration says and
                // is not what its callers can survive: `add_link` would snap a jump's endpoint to
                // the far side of a hole rather than refusing it, `find_path` would silently start
                // a search from somewhere the agent is not, and a query over a hole would report
                // ground. `tests/test_build.cpp`'s erosion case is the regression.
                if (!search.contains(candidate)) {
                    continue;
                }
                const Vec3 off = candidate - point;
                const f32 distance =
                    (off.x * off.x) + (off.y * off.y * height_counts) + (off.z * off.z);
                if (distance < best_distance) {
                    best_distance = distance;
                    best = ref;
                    nearest = candidate;
                }
            }
        }
    }
    return best;
}

// --- Obstacles
// ---------------------------------------------------------------------------------------

void NavMesh::reapply_obstacles(u32 slot) noexcept {
    Tile* tile = (slot < tiles_.size() && tiles_[slot].resident) ? &tiles_[slot] : nullptr;
    if (tile == nullptr) {
        return;
    }
    for (u8& area : tile->obstacle_area.span()) {
        area = static_cast<u8>(kAreaCount);
    }
    for (const ObstacleEntry& entry : obstacles_.span()) {
        if (!entry.live || !tile->bounds.intersects(entry.shape.extent())) {
            continue;
        }
        const Aabb reach = entry.shape.extent().expanded(kEdgeEpsilon);
        for (usize poly_index = 0; poly_index < tile->polys.size(); ++poly_index) {
            const Vec3 centre = tile->polys[poly_index].centre;
            if (!above(reach, centre)) {
                continue;
            }
            if (carves_ ? entry.shape.outlines(centre) : entry.shape.contains(centre)) {
                tile->obstacle_area[poly_index] = entry.shape.area;
            }
        }
    }
}

Expected<ObstacleId, Error> NavMesh::add_obstacle(const NavObstacleShape& shape) noexcept {
    ObstacleId id = kInvalidObstacle;
    for (usize index = 0; index < obstacles_.size(); ++index) {
        if (!obstacles_[index].live) {
            id = static_cast<ObstacleId>(index);
            break;
        }
    }
    if (id == kInvalidObstacle) {
        ObstacleEntry entry;
        entry.id = static_cast<ObstacleId>(obstacles_.size());
        if (Status pushed = obstacles_.push_back(entry); !pushed) {
            return make_unexpected(pushed.error());
        }
        id = entry.id;
    }
    obstacles_[id].shape = shape;
    obstacles_[id].id = id;
    obstacles_[id].live = true;
    if (Status marked = remark(footprint_of(shape)); !marked) {
        return make_unexpected(marked.error());
    }
    return id;
}

Status NavMesh::remark(const Aabb& where) noexcept {
    if (carves_) {
        if (Status carved = carve(where); !carved) {
            return carved;
        }
    }
    for (usize slot = 0; slot < tiles_.size() && !carves_; ++slot) {
        reapply_obstacles(static_cast<u32>(slot));
    }
    changed(where);
    return ok();
}

Status NavMesh::remove_obstacle(ObstacleId id) noexcept {
    if (id >= obstacles_.size() || !obstacles_[id].live) {
        return fail(ErrorCode::NotFound, "no such navigation obstacle");
    }
    obstacles_[id].live = false;
    return remark(footprint_of(obstacles_[id].shape));
}

u32 NavMesh::obstacle_count() const noexcept {
    u32 count = 0;
    for (const ObstacleEntry& entry : obstacles_.span()) {
        count += entry.live ? 1u : 0u;
    }
    return count;
}

const NavObstacleShape* NavMesh::obstacle(ObstacleId id) const noexcept {
    return id < obstacles_.size() && obstacles_[id].live ? &obstacles_[id].shape : nullptr;
}

AreaType NavMesh::effective_area(PolyRef ref) const noexcept {
    const NavPoly* found = poly(ref);
    if (found == nullptr) {
        return kAreaNull;
    }
    const u8 imposed = tiles_[ref.tile()].obstacle_area[ref.poly()];
    return (imposed < kAreaCount) ? static_cast<AreaType>(imposed) : found->area;
}

// --- Links
// ---------------------------------------------------------------------------------------------

Status NavMesh::rebuild_links(u32 slot) noexcept {
    Tile& tile = tiles_[slot];
    tile.links.clear();
    tile.link_starts.clear();

    // Re-snap first: a rebuilt tile has new polygon references, and a link that ended on the old
    // ones would be dropped silently. This is what makes a door that opens twice still a door.
    for (LinkEntry& entry : links_.span()) {
        if (!entry.live) {
            continue;
        }
        if (poly(entry.link.from_poly) == nullptr) {
            Vec3 nearest;
            entry.link.from_poly = find_nearest(entry.link.from, entry.snap, kAllAreas, nearest);
        }
        if (poly(entry.link.to_poly) == nullptr) {
            Vec3 nearest;
            entry.link.to_poly = find_nearest(entry.link.to, entry.snap, kAllAreas, nearest);
        }
    }

    if (Status sized = tile.link_starts.resize(tile.polys.size() + 1); !sized) {
        return sized;
    }
    for (u32& start : tile.link_starts.span()) {
        start = 0;
    }
    // Counting sort by polygon, so `links_from` is a span and not a filtered walk.
    for (const LinkEntry& entry : links_.span()) {
        if (!entry.live) {
            continue;
        }
        if (entry.link.from_poly.valid() && entry.link.from_poly.tile() == slot &&
            entry.link.from_poly.poly() < tile.polys.size()) {
            ++tile.link_starts[entry.link.from_poly.poly() + 1];
        }
        if (entry.link.bidirectional && entry.link.to_poly.valid() &&
            entry.link.to_poly.tile() == slot && entry.link.to_poly.poly() < tile.polys.size()) {
            ++tile.link_starts[entry.link.to_poly.poly() + 1];
        }
    }
    for (usize index = 1; index < tile.link_starts.size(); ++index) {
        tile.link_starts[index] += tile.link_starts[index - 1];
    }
    if (Status sized = tile.links.resize(tile.link_starts[tile.link_starts.size() - 1]); !sized) {
        return sized;
    }
    Array<u32> cursor(allocator());
    if (Status sized = cursor.resize(tile.polys.size()); !sized) {
        return sized;
    }
    for (usize index = 0; index < cursor.size(); ++index) {
        cursor[index] = tile.link_starts[index];
    }
    for (usize index = 0; index < links_.size(); ++index) {
        const LinkEntry& entry = links_[index];
        if (!entry.live) {
            continue;
        }
        if (entry.link.from_poly.valid() && entry.link.from_poly.tile() == slot &&
            entry.link.from_poly.poly() < tile.polys.size()) {
            tile.links[cursor[entry.link.from_poly.poly()]++] = static_cast<LinkId>(index);
        }
        if (entry.link.bidirectional && entry.link.to_poly.valid() &&
            entry.link.to_poly.tile() == slot && entry.link.to_poly.poly() < tile.polys.size()) {
            tile.links[cursor[entry.link.to_poly.poly()]++] = static_cast<LinkId>(index);
        }
    }
    return ok();
}

Expected<LinkId, Error> NavMesh::add_link(const NavLink& link, Vec3 snap) noexcept {
    LinkEntry entry;
    entry.link = link;
    entry.snap = snap;
    entry.live = true;

    Vec3 nearest;
    entry.link.from_poly = find_nearest(link.from, snap, kAllAreas, nearest);
    entry.link.to_poly = find_nearest(link.to, snap, kAllAreas, nearest);
    if (!entry.link.from_poly.valid() || !entry.link.to_poly.valid()) {
        return fail(ErrorCode::InvalidArgument,
                    "an off-mesh link's endpoints must both land on the navigation mesh");
    }

    LinkId id = kInvalidLink;
    for (usize index = 0; index < links_.size(); ++index) {
        if (!links_[index].live) {
            id = static_cast<LinkId>(index);
            break;
        }
    }
    if (id == kInvalidLink) {
        if (Status pushed = links_.push_back(entry); !pushed) {
            return make_unexpected(pushed.error());
        }
        id = static_cast<LinkId>(links_.size() - 1);
    } else {
        links_[id] = entry;
    }
    for (usize slot = 0; slot < tiles_.size(); ++slot) {
        if (tiles_[slot].resident) {
            if (Status rebuilt = rebuild_links(static_cast<u32>(slot)); !rebuilt) {
                return make_unexpected(rebuilt.error());
            }
        }
    }
    changed(whole_bounds());
    return id;
}

Status NavMesh::remove_link(LinkId id) noexcept {
    if (id >= links_.size() || !links_[id].live) {
        return fail(ErrorCode::NotFound, "no such off-mesh link");
    }
    links_[id].live = false;
    for (usize slot = 0; slot < tiles_.size(); ++slot) {
        if (tiles_[slot].resident) {
            if (Status rebuilt = rebuild_links(static_cast<u32>(slot)); !rebuilt) {
                return rebuilt;
            }
        }
    }
    changed(whole_bounds());
    return ok();
}

const NavLink* NavMesh::link(LinkId id) const noexcept {
    if (id >= links_.size() || !links_[id].live) {
        return nullptr;
    }
    return &links_[id].link;
}

Span<const LinkId> NavMesh::links_from(PolyRef ref) const noexcept {
    const NavPoly* found = poly(ref);
    if (found == nullptr) {
        return {};
    }
    const Tile& tile = tiles_[ref.tile()];
    if (tile.link_starts.size() <= ref.poly() + 1) {
        return {};
    }
    const u32 first = tile.link_starts[ref.poly()];
    const u32 last = tile.link_starts[ref.poly() + 1];
    return {tile.links.data() + first, last - first};
}

NavMesh::Stats NavMesh::stats() const noexcept {
    Stats result;
    result.tiles = live_tiles_;
    result.tile_builds = tile_builds_;
    result.tile_removals = tile_removals_;
    result.obstacles = obstacle_count();
    for (const Tile& tile : tiles_.span()) {
        if (!tile.resident) {
            continue;
        }
        result.polys += static_cast<u32>(tile.polys.size());
        result.vertices += static_cast<u32>(tile.vertices.size());
        for (const PolyRef& neighbour : tile.neighbours.span()) {
            if (!neighbour.valid()) {
                ++result.border_edges;
            }
        }
    }
    for (const LinkEntry& entry : links_.span()) {
        result.links += entry.live ? 1u : 0u;
    }
    return result;
}

}  // namespace cy::navigation
