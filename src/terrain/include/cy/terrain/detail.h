// SPDX-License-Identifier: MIT
#pragma once
// Which tiles of a terrain to draw, at which level, for one camera.
//
// The tile hierarchy (tile.h) already says what a coarse tile is: the fine samples, decimated. This
// file turns a grid of level-0 tiles into that hierarchy's vertices, measures what each coarse tile
// gets wrong, and picks for a camera the coarsest tiles whose error stays under a stated number of
// pixels. A drawn tile is a vertex block and an index range, so a renderer draws it like any mesh.
//
// NO MORPH. `terrain` forbids a terrain-specific morphing scheme. A tile changes level only while
// the surface it moves is within `DetailPolicy::max_error_pixels`, which is the rule virtual
// geometry's clusters switch by.
//
// NO CRACK, AND NO SKIRT. Neighbouring picks are at most one level apart. The finer one leaves out
// every second vertex of the edge they share, so both draw the same vertices along it: `detail`
// moves no vertex, and a tile's block is the same whatever its neighbours are. A tile with a hole
// has its own triangles and is never the finer side of such an edge.
//
// Collision, navigation, queries and brush picking read level 0 and do not come here.

#include <cy/core/base/expected.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/terrain/meshing.h>
#include <cy/terrain/tile.h>

namespace cy::terrain {

/// Vertices one drawn tile has, at every level.
inline constexpr u32 kDetailTileVertices = kTileVerts * kTileVerts;
/// Every combination of edges that may meet a coarser tile, as a mask of `1 << TileEdge`.
inline constexpr u32 kEdgePatterns = 1U << kTileEdgeCount;
/// Indices in one edge pattern's list. The same for every pattern: a collapsed triangle is kept.
inline constexpr u32 kPatternIndices = kTileQuads * kTileQuads * 6;
/// The coarsest level a detail tree has: past it one coarse quad would span two level-0 tiles.
inline constexpr u8 kMaxDetailLevel = 6;
/// No node.
inline constexpr u32 kNoDetailNode = ~0U;

/// How much a drawn tile may differ from the full-detail surface.
struct DetailPolicy {
    /// The furthest a drawn surface may be from the full-detail one, in pixels at the middle of the
    /// view.
    f32 max_error_pixels = 1.0F;
    /// The widest a quad may be, in pixels, whatever its error: what bounds the change in values
    /// interpolated between vertices, which the height error does not measure. Zero is no bound.
    f32 max_quad_pixels = 16.0F;
    /// A tile that was split stays split until its error is this fraction under the limit.
    f32 hysteresis = 0.15F;
};

/// The camera a selection is made for, in the coordinates of the lattice's positions.
struct DetailView {
    Vec3 eye;
    /// Pixels one radian covers at the middle of the view: `pixels_per_radian()`.
    f32 pixels_per_radian = 1000.0F;
};

/// `height / (2 tan(fov / 2))`.
[[nodiscard]] f32 pixels_per_radian(u32 height_pixels, f32 fov_y_radians) noexcept;

/// One tile of the tree.
struct DetailNode {
    TileCoord coord;
    Aabb bounds;
    /// The furthest its surface is from the full-detail one, in metres. Never under a child's.
    f32 error = 0.0F;
    /// Metres along one of its quads.
    f32 quad_metres = 0.0F;
    /// False when part of it lies outside the terrain: such a node is always split.
    bool whole = true;
    /// It has a hole, so it has a triangle list of its own.
    bool open = false;
    /// Its own triangles in `DetailMesh::open_indices()`, when it is open.
    u32 first_index = 0;
    u32 index_count = 0;
};

/// One tile to draw.
struct DetailPick {
    u32 node = 0;
    /// The edges that meet a coarser tile, as `1 << TileEdge`: which index pattern draws it.
    u8 coarser_edges = 0;
};

/// The full-detail lattice a tree is made over: `tiles_x * tiles_z` level-0 tiles in rows, each
/// `kDetailTileVertices` vertices in rows, as `mesh_tile()` emits them.
struct DetailLattice {
    u32 tiles_x = 0;
    u32 tiles_z = 0;
    Span<const Vec3> positions;
    Span<const Vec3> normals;
    /// One flag per quad of the whole lattice in rows, set where the surface is cut away. Empty
    /// when nothing is.
    Span<const u8> holes;
};

/// The hierarchy over a lattice: its nodes, the coarse tiles' vertices and the open tiles'
/// triangles.
///
/// The level-0 nodes come first and in the lattice's own order, so node `n`'s vertices are the
/// block at `n * kDetailTileVertices` once `positions()` is appended to the lattice's.
class DetailMesh {
public:
    explicit DetailMesh(Allocator& allocator) noexcept;

    /// Make the whole hierarchy.
    [[nodiscard]] Status build(const DetailLattice& lattice) noexcept;
    /// Bring it up to date with a lattice of the same size of which only these level-0 tiles
    /// changed. Every array ends as `build()` would have made it. `touched` gets the coarse nodes
    /// whose vertices were written, each once.
    [[nodiscard]] Status update(const DetailLattice& lattice, Span<const u32> tiles,
                                Array<u32>& touched) noexcept;

    /// The lattice vertex a node's vertex (i, j) is a copy of, as an index into the lattice's
    /// streams. For a `whole` node.
    [[nodiscard]] u32 source_vertex(u32 node, u32 i, u32 j) const noexcept;

    [[nodiscard]] Span<const DetailNode> nodes() const noexcept { return nodes_.span(); }
    [[nodiscard]] u32 level_zero_count() const noexcept { return tiles_x_ * tiles_z_; }
    [[nodiscard]] u8 levels() const noexcept { return levels_; }
    /// The node at a coordinate, or `kNoDetailNode` outside the terrain.
    [[nodiscard]] u32 node_at(const TileCoord& coord) const noexcept;

    /// The coarse nodes' vertices, `kDetailTileVertices` each, from node `level_zero_count()` on.
    [[nodiscard]] Span<const Vec3> positions() const noexcept { return positions_.span(); }
    [[nodiscard]] Span<const Vec3> normals() const noexcept { return normals_.span(); }
    /// The open nodes' triangles, indexing their own block.
    [[nodiscard]] Span<const u32> open_indices() const noexcept { return open_indices_.span(); }

private:
    [[nodiscard]] Status size(const DetailLattice& lattice) noexcept;
    void absorb_tile(const DetailLattice& lattice, u32 tile) noexcept;
    void copy_to_ancestor(const DetailLattice& lattice, u32 tile, u32 node) noexcept;
    void refresh_nodes(const DetailLattice& lattice) noexcept;
    [[nodiscard]] Status cut_open_nodes(const DetailLattice& lattice) noexcept;

    Array<DetailNode> nodes_;
    /// How far each level-0 tile is from each coarse level's surface: `[level - 1][tile]`.
    Array<f32> tile_errors_;
    Array<Vec3> positions_;
    Array<Vec3> normals_;
    Array<u32> open_indices_;
    u32 level_first_[kMaxDetailLevel + 1] = {};
    u32 tiles_x_ = 0;
    u32 tiles_z_ = 0;
    u8 levels_ = 0;
};

/// Picks tiles for one camera, and remembers which were split so that a camera resting at a limit
/// does not make a tile alternate. One per view that has its own camera.
class DetailSelection {
public:
    explicit DetailSelection(Allocator& allocator) noexcept
        : split_(allocator), wanted_(allocator) {}

    /// The tiles to draw: they cover the terrain once, in node order, on screen or not. A caller
    /// culls them for the camera and for each shadow view, so that a hill behind the camera casts
    /// the shadow of the surface it is drawn with.
    [[nodiscard]] Status select(const DetailMesh& mesh, const DetailView& view,
                                const DetailPolicy& policy, Array<DetailPick>& out) noexcept;
    /// Forget the last camera.
    void reset() noexcept { wanted_.clear(); }

private:
    [[nodiscard]] bool drawn(const DetailMesh& mesh, u32 node) const noexcept;
    [[nodiscard]] u32 drawn_across(const DetailMesh& mesh, u32 node, TileEdge edge) const noexcept;
    [[nodiscard]] bool balance(const DetailMesh& mesh) noexcept;

    Array<u8> split_;
    Array<u8> wanted_;
};

/// The triangles of a tile whose edges in `coarser_edges` meet a coarser one, indexing its own
/// block. With no edge set they are `mesh_tile()`'s. `out` is appended to.
[[nodiscard]] Status append_edge_pattern(u32 coarser_edges, Array<u32>& out) noexcept;

}  // namespace cy::terrain
