// SPDX-License-Identifier: MIT
// The detail hierarchy over a terrain lattice, and the choice of tiles for a camera.

#include <cy/terrain/detail.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace cy::terrain {
namespace {

[[nodiscard]] constexpr u32 vertex_at(u32 i, u32 j) noexcept {
    return (j * kTileVerts) + i;
}

/// A vertex of one level-0 tile.
[[nodiscard]] const Vec3& fine(Span<const Vec3> stream, u32 tile, u32 i, u32 j) noexcept {
    return stream[(static_cast<usize>(tile) * kDetailTileVertices) + vertex_at(i, j)];
}

/// The height at (i, j) of the surface whose quads are `stride` fine quads wide, cut from corner
/// (0, 1) to corner (1, 0) as `mesh_tile()` cuts them. Its diagonals lie along the fine ones, so
/// the two surfaces are furthest apart at a fine vertex.
[[nodiscard]] f32 coarse_height(Span<const Vec3> positions, u32 tile, u32 i, u32 j,
                                u32 stride) noexcept {
    const u32 left = std::min(i / stride, (kTileQuads / stride) - 1) * stride;
    const u32 down = std::min(j / stride, (kTileQuads / stride) - 1) * stride;
    const f32 u = static_cast<f32>(i - left) / static_cast<f32>(stride);
    const f32 v = static_cast<f32>(j - down) / static_cast<f32>(stride);
    const f32 right_low = fine(positions, tile, left + stride, down).y;
    const f32 left_high = fine(positions, tile, left, down + stride).y;
    if (u + v <= 1.0F) {
        const f32 corner = fine(positions, tile, left, down).y;
        return corner + (u * (right_low - corner)) + (v * (left_high - corner));
    }
    const f32 corner = fine(positions, tile, left + stride, down + stride).y;
    return corner + ((1.0F - u) * (left_high - corner)) + ((1.0F - v) * (right_low - corner));
}

[[nodiscard]] f32 worst_error(Span<const Vec3> positions, u32 tile, u32 stride) noexcept {
    f32 worst = 0.0F;
    for (u32 j = 0; j < kTileVerts; ++j) {
        for (u32 i = 0; i < kTileVerts; ++i) {
            const f32 drawn = coarse_height(positions, tile, i, j, stride);
            worst = std::max(worst, std::fabs(drawn - fine(positions, tile, i, j).y));
        }
    }
    return worst;
}

[[nodiscard]] Aabb tile_box(Span<const Vec3> positions, u32 tile) noexcept {
    Aabb box = Aabb::empty();
    const usize first = static_cast<usize>(tile) * kDetailTileVertices;
    for (const Vec3& at : positions.subspan(first, kDetailTileVertices)) {
        box.min =
            Vec3{std::min(box.min.x, at.x), std::min(box.min.y, at.y), std::min(box.min.z, at.z)};
        box.max =
            Vec3{std::max(box.max.x, at.x), std::max(box.max.y, at.y), std::max(box.max.z, at.z)};
    }
    return box;
}

[[nodiscard]] f32 distance_to(const Aabb& box, Vec3 eye) noexcept {
    const Vec3 nearest{std::clamp(eye.x, box.min.x, box.max.x),
                       std::clamp(eye.y, box.min.y, box.max.y),
                       std::clamp(eye.z, box.min.z, box.max.z)};
    return length(eye - nearest);
}

/// Whether a node is too coarse for a camera. `was_split` narrows the limits.
[[nodiscard]] bool too_coarse(const DetailNode& node, const DetailView& view,
                              const DetailPolicy& policy, bool was_split) noexcept {
    if (!node.whole) {
        return true;
    }
    const f32 keep = was_split ? 1.0F - policy.hysteresis : 1.0F;
    // `metres / distance * pixels_per_radian > limit`, without dividing by a distance of zero.
    const f32 reach = distance_to(node.bounds, view.eye) * keep;
    if (node.error * view.pixels_per_radian > policy.max_error_pixels * reach) {
        return true;
    }
    return policy.max_quad_pixels > 0.0F &&
           node.quad_metres * view.pixels_per_radian > policy.max_quad_pixels * reach;
}

/// The vertex a triangle uses for (i, j): on an edge that meets a coarser tile, the even one
/// before an odd one.
[[nodiscard]] u32 snapped(u32 i, u32 j, u32 coarser) noexcept {
    const auto meets = [&](TileEdge edge) noexcept {
        return (coarser & (1U << static_cast<u32>(edge))) != 0U;
    };
    if ((i == 0 && meets(TileEdge::NegativeX)) || (i == kTileQuads && meets(TileEdge::PositiveX))) {
        j &= ~1U;
    }
    if ((j == 0 && meets(TileEdge::NegativeZ)) || (j == kTileQuads && meets(TileEdge::PositiveZ))) {
        i &= ~1U;
    }
    return vertex_at(i, j);
}

[[nodiscard]] Status append_quad(u32 i, u32 j, u32 coarser, Array<u32>& out) noexcept {
    const u32 corner = snapped(i, j, coarser);
    const u32 above = snapped(i, j + 1, coarser);
    const u32 right = snapped(i + 1, j, coarser);
    const u32 opposite = snapped(i + 1, j + 1, coarser);
    const u32 indices[6] = {corner, above, right, right, above, opposite};
    return out.append({indices, 6});
}

[[nodiscard]] TileCoord across(const TileCoord& coord, TileEdge edge) noexcept {
    TileCoord next = coord;
    switch (edge) {
        case TileEdge::NegativeX:
            --next.x;
            break;
        case TileEdge::PositiveX:
            ++next.x;
            break;
        case TileEdge::NegativeZ:
            --next.z;
            break;
        case TileEdge::PositiveZ:
            ++next.z;
            break;
        case TileEdge::kCount:
            break;
    }
    return next;
}

[[nodiscard]] TileCoord parent(const TileCoord& coord) noexcept {
    return TileCoord{coord.x / 2, coord.z / 2, static_cast<u8>(coord.level + 1)};
}

[[nodiscard]] u32 tiles_along(u32 tiles, u32 level) noexcept {
    return (tiles + (1U << level) - 1) >> level;
}

}  // namespace

f32 pixels_per_radian(u32 height_pixels, f32 fov_y_radians) noexcept {
    return static_cast<f32>(height_pixels) / (2.0F * std::tan(fov_y_radians * 0.5F));
}

DetailMesh::DetailMesh(Allocator& allocator) noexcept
    : nodes_(allocator),
      tile_errors_(allocator),
      positions_(allocator),
      normals_(allocator),
      open_indices_(allocator) {}

Status DetailMesh::size(const DetailLattice& lattice) noexcept {
    const usize tiles = static_cast<usize>(lattice.tiles_x) * lattice.tiles_z;
    const usize vertices = tiles * kDetailTileVertices;
    if (tiles == 0 || lattice.positions.size() != vertices || lattice.normals.size() != vertices) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a detail lattice needs a position and a normal for every vertex");
    }
    if (!lattice.holes.empty() && lattice.holes.size() != tiles * kTileQuads * kTileQuads) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a detail lattice's holes are one flag per quad");
    }
    tiles_x_ = lattice.tiles_x;
    tiles_z_ = lattice.tiles_z;
    levels_ = 1;
    while (levels_ <= kMaxDetailLevel && (std::max(tiles_x_, tiles_z_) >> levels_) != 0) {
        ++levels_;
    }
    nodes_.clear();
    for (u8 level = 0; level < levels_; ++level) {
        level_first_[level] = static_cast<u32>(nodes_.size());
        const u32 wide = tiles_along(tiles_x_, level);
        const u32 count = wide * tiles_along(tiles_z_, level);
        for (u32 at = 0; at < count; ++at) {
            DetailNode node;
            node.coord = TileCoord{static_cast<i32>(at % wide), static_cast<i32>(at / wide), level};
            const u32 span = 1U << level;
            node.whole =
                ((at % wide) + 1) * span <= tiles_x_ && ((at / wide) + 1) * span <= tiles_z_;
            if (Status pushed = nodes_.push_back(node); !pushed) {
                return pushed;
            }
        }
    }
    const usize coarse = nodes_.size() - tiles;
    Status sized = tile_errors_.resize(tiles * (levels_ - 1U));
    sized = sized ? positions_.resize(coarse * kDetailTileVertices) : sized;
    return sized ? normals_.resize(coarse * kDetailTileVertices) : sized;
}

u32 DetailMesh::node_at(const TileCoord& coord) const noexcept {
    if (coord.level >= levels_ || coord.x < 0 || coord.z < 0) {
        return kNoDetailNode;
    }
    const u32 wide = tiles_along(tiles_x_, coord.level);
    const auto x = static_cast<u32>(coord.x);
    const auto z = static_cast<u32>(coord.z);
    if (x >= wide || z >= tiles_along(tiles_z_, coord.level)) {
        return kNoDetailNode;
    }
    return level_first_[coord.level] + (z * wide) + x;
}

u32 DetailMesh::source_vertex(u32 node, u32 i, u32 j) const noexcept {
    const TileCoord& coord = nodes_[node].coord;
    const u32 stride = 1U << coord.level;
    // The line two tiles share is the later one's, except at this node's own far edge.
    const u32 along_x = std::min((i * stride) / kTileQuads, stride - 1);
    const u32 along_z = std::min((j * stride) / kTileQuads, stride - 1);
    const u32 tile = ((((static_cast<u32>(coord.z) * stride) + along_z) * tiles_x_) +
                      (static_cast<u32>(coord.x) * stride) + along_x);
    return (tile * kDetailTileVertices) +
           vertex_at((i * stride) - (along_x * kTileQuads), (j * stride) - (along_z * kTileQuads));
}

/// Write the vertices one level-0 tile gives a coarse one. The line two tiles share is the later
/// tile's, except at the coarse tile's own far edge, so the order tiles are written in cannot show.
void DetailMesh::copy_to_ancestor(const DetailLattice& lattice, u32 tile, u32 node) noexcept {
    const TileCoord& coarse = nodes_[node].coord;
    const u32 stride = 1U << coarse.level;
    const u32 samples = kTileQuads / stride;
    const u32 along_x = (tile % tiles_x_) - (static_cast<u32>(coarse.x) * stride);
    const u32 along_z = (tile / tiles_x_) - (static_cast<u32>(coarse.z) * stride);
    const u32 last_i = along_x == stride - 1 ? samples : samples - 1;
    const u32 last_j = along_z == stride - 1 ? samples : samples - 1;
    const usize block = static_cast<usize>(node - level_zero_count()) * kDetailTileVertices;
    for (u32 j = 0; j <= last_j; ++j) {
        for (u32 i = 0; i <= last_i; ++i) {
            const usize to = block + vertex_at((along_x * samples) + i, (along_z * samples) + j);
            positions_[to] = fine(lattice.positions, tile, i * stride, j * stride);
            normals_[to] = fine(lattice.normals, tile, i * stride, j * stride);
        }
    }
}

void DetailMesh::absorb_tile(const DetailLattice& lattice, u32 tile) noexcept {
    nodes_[tile].bounds = tile_box(lattice.positions, tile);
    TileCoord above = nodes_[tile].coord;
    for (u32 level = 1; level < levels_; ++level) {
        above = parent(above);
        tile_errors_[(static_cast<usize>(level - 1) * level_zero_count()) + tile] =
            worst_error(lattice.positions, tile, 1U << level);
        const u32 node = node_at(above);
        if (nodes_[node].whole) {
            copy_to_ancestor(lattice, tile, node);
        }
    }
}

/// Every node's box, error and quad size from the level-0 tiles' own.
void DetailMesh::refresh_nodes(const DetailLattice& lattice) noexcept {
    const f32 quad = lattice.positions[1].x - lattice.positions[0].x;
    for (DetailNode& node : nodes_) {
        node.quad_metres = quad * static_cast<f32>(1U << node.coord.level);
        node.error = 0.0F;
        if (node.coord.level != 0) {
            node.bounds = Aabb::empty();
        }
    }
    for (u32 tile = 0; tile < level_zero_count(); ++tile) {
        const Aabb box = nodes_[tile].bounds;
        TileCoord above = nodes_[tile].coord;
        f32 error = 0.0F;
        for (u32 level = 1; level < levels_; ++level) {
            above = parent(above);
            DetailNode& node = nodes_[node_at(above)];
            error = std::max(
                error, tile_errors_[(static_cast<usize>(level - 1) * level_zero_count()) + tile]);
            node.error = std::max(node.error, error);
            node.bounds.min =
                Vec3{std::min(node.bounds.min.x, box.min.x), std::min(node.bounds.min.y, box.min.y),
                     std::min(node.bounds.min.z, box.min.z)};
            node.bounds.max =
                Vec3{std::max(node.bounds.max.x, box.max.x), std::max(node.bounds.max.y, box.max.y),
                     std::max(node.bounds.max.z, box.max.z)};
        }
    }
}

/// Give every node with a hole its own triangles. A coarse quad is open where the fine quad at its
/// corner is, as `derive_coarse()` decides it, which moves the hole's rim by up to a coarse quad:
/// that is part of the node's error.
Status DetailMesh::cut_open_nodes(const DetailLattice& lattice) noexcept {
    open_indices_.clear();
    for (DetailNode& node : nodes_.span()) {
        node.open = false;
        node.first_index = 0;
        node.index_count = 0;
    }
    if (lattice.holes.empty()) {
        return ok();
    }
    const usize row = static_cast<usize>(tiles_x_) * kTileQuads;
    for (u32 tile = 0; tile < level_zero_count(); ++tile) {
        const usize corner = (static_cast<usize>(tile / tiles_x_) * kTileQuads * row) +
                             (static_cast<usize>(tile % tiles_x_) * kTileQuads);
        bool open = false;
        for (usize j = 0; j < kTileQuads && !open; ++j) {
            open = std::ranges::any_of(lattice.holes.subspan(corner + (j * row), kTileQuads),
                                       [](u8 hole) { return hole != 0; });
        }
        TileCoord at = nodes_[tile].coord;
        for (u32 node = tile; open && node != kNoDetailNode; node = node_at(at)) {
            nodes_[node].open = true;
            if (at.level != 0) {
                nodes_[node].error = std::max(nodes_[node].error, nodes_[node].quad_metres);
            }
            at = parent(at);
        }
    }
    for (DetailNode& node : nodes_.span()) {
        if (!node.open || !node.whole) {
            continue;
        }
        const usize stride = usize{1} << node.coord.level;
        const usize first =
            ((static_cast<usize>(node.coord.z) * row) + static_cast<usize>(node.coord.x)) *
            kTileQuads * stride;
        node.first_index = static_cast<u32>(open_indices_.size());
        for (u32 j = 0; j < kTileQuads; ++j) {
            for (u32 i = 0; i < kTileQuads; ++i) {
                if (lattice.holes[first + (j * stride * row) + (i * stride)] != 0) {
                    continue;
                }
                if (Status added = append_quad(i, j, 0, open_indices_); !added) {
                    return added;
                }
            }
        }
        node.index_count = static_cast<u32>(open_indices_.size()) - node.first_index;
    }
    return ok();
}

Status DetailMesh::build(const DetailLattice& lattice) noexcept {
    if (Status sized = size(lattice); !sized) {
        return sized;
    }
    for (u32 tile = 0; tile < level_zero_count(); ++tile) {
        absorb_tile(lattice, tile);
    }
    refresh_nodes(lattice);
    return cut_open_nodes(lattice);
}

Status DetailMesh::update(const DetailLattice& lattice, Span<const u32> tiles,
                          Array<u32>& touched) noexcept {
    touched.clear();
    const usize vertices = static_cast<usize>(level_zero_count()) * kDetailTileVertices;
    if (lattice.tiles_x != tiles_x_ || lattice.tiles_z != tiles_z_ ||
        lattice.positions.size() != vertices || lattice.normals.size() != vertices) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a detail update needs a lattice of the size it was built over");
    }
    for (const u32 tile : tiles) {
        if (tile >= level_zero_count()) {
            return fail(ErrorCode::OutOfRange, "terrain: a detail update names no such tile");
        }
        absorb_tile(lattice, tile);
        for (u32 node = node_at(parent(nodes_[tile].coord)); node != kNoDetailNode;
             node = node_at(parent(nodes_[node].coord))) {
            const bool known = std::ranges::find(touched.span(), node) != touched.span().end();
            if (nodes_[node].whole && !known) {
                if (Status pushed = touched.push_back(node); !pushed) {
                    return pushed;
                }
            }
        }
    }
    refresh_nodes(lattice);
    return cut_open_nodes(lattice);
}

/// Whether a node is one of the chosen tiles: it is not split and every tile above it is.
bool DetailSelection::drawn(const DetailMesh& mesh, u32 node) const noexcept {
    if (split_[node] != 0) {
        return false;
    }
    const u32 above = mesh.node_at(parent(mesh.nodes()[node].coord));
    return above == kNoDetailNode || split_[above] != 0;
}

/// The chosen tile across an edge when it is this size or larger. `kNoDetailNode` at the terrain's
/// edge, and where the tiles across are smaller: they yield to this one.
u32 DetailSelection::drawn_across(const DetailMesh& mesh, u32 node, TileEdge edge) const noexcept {
    u32 at = mesh.node_at(across(mesh.nodes()[node].coord, edge));
    while (at != kNoDetailNode && !drawn(mesh, at)) {
        if (split_[at] != 0) {
            return kNoDetailNode;
        }
        at = mesh.node_at(parent(mesh.nodes()[at].coord));
    }
    return at;
}

/// Split each tile that is two levels coarser than a neighbour, or coarser at all than an open one.
/// Answers whether it split any.
bool DetailSelection::balance(const DetailMesh& mesh) noexcept {
    const Span<const DetailNode> nodes = mesh.nodes();
    bool changed = false;
    for (u32 node = 0; node < nodes.size(); ++node) {
        if (!drawn(mesh, node)) {
            continue;
        }
        const u32 allowed = nodes[node].coord.level + (nodes[node].open ? 0U : 1U);
        for (u32 edge = 0; edge < kTileEdgeCount; ++edge) {
            const u32 other = drawn_across(mesh, node, static_cast<TileEdge>(edge));
            if (other != kNoDetailNode && nodes[other].coord.level > allowed) {
                split_[other] = 1;
                changed = true;
            }
        }
    }
    return changed;
}

Status DetailSelection::select(const DetailMesh& mesh, const DetailView& view,
                               const DetailPolicy& policy, Array<DetailPick>& out) noexcept {
    out.clear();
    const Span<const DetailNode> nodes = mesh.nodes();
    const bool remembered = wanted_.size() == nodes.size();
    if (Status sized = wanted_.resize(nodes.size()); !sized) {
        return sized;
    }
    if (Status sized = split_.resize(nodes.size()); !sized) {
        return sized;
    }
    // From the coarsest level down, so a tile is split only under one that is.
    for (usize at = nodes.size(); at-- > 0;) {
        const u32 above = mesh.node_at(parent(nodes[at].coord));
        const bool reached = above == kNoDetailNode || split_[above] != 0;
        const bool was = remembered && wanted_[at] != 0;
        const bool coarse = nodes[at].coord.level != 0 && too_coarse(nodes[at], view, policy, was);
        wanted_[at] = coarse ? 1 : 0;
        split_[at] = (coarse && reached) ? 1 : 0;
    }
    while (balance(mesh)) {
    }
    for (u32 node = 0; node < nodes.size(); ++node) {
        if (!drawn(mesh, node)) {
            continue;
        }
        DetailPick pick;
        pick.node = node;
        for (u32 edge = 0; edge < kTileEdgeCount; ++edge) {
            const u32 other = drawn_across(mesh, node, static_cast<TileEdge>(edge));
            if (other != kNoDetailNode && nodes[other].coord.level > nodes[node].coord.level) {
                pick.coarser_edges = static_cast<u8>(pick.coarser_edges | (1U << edge));
            }
        }
        if (Status pushed = out.push_back(pick); !pushed) {
            return pushed;
        }
    }
    return ok();
}

Status append_edge_pattern(u32 coarser_edges, Array<u32>& out) noexcept {
    for (u32 j = 0; j < kTileQuads; ++j) {
        for (u32 i = 0; i < kTileQuads; ++i) {
            if (Status added = append_quad(i, j, coarser_edges, out); !added) {
                return added;
            }
        }
    }
    return ok();
}

}  // namespace cy::terrain
