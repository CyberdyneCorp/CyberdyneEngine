// SPDX-License-Identifier: MIT
#pragma once
// A bounded, square terrain region evaluated from a modifier stack for an author: what an editor
// previews while it sculpts, paints and cuts holes. Issue #29, "Terrain (finish)".
//
// The editor is a client. It records brush strokes as modifiers in its document and sends the
// stack; this is where they become terrain — the same `ModifierStack::evaluate()` a cook runs, the
// same `mesh_tile()` rendering takes and the same `build_collision()` physics takes — so the
// heights, weights and holes an author sees are the engine's, and a hole the preview shows open is
// one collision and rendering both left open.
//
// The region is `tiles` x `tiles` level-0 tiles over `extent` metres from the origin, stitched into
// one lattice: tiles share their boundary samples exactly (tile.h, decision 5), so the stitched
// grid has `tiles * kTileQuads + 1` samples along an edge and takes each shared sample from either
// tile.
//
// --- WHAT ONE EDIT COSTS
//
// A brush dab reaches a tile or four of a region that may have 256, and an author waits for it. A
// tile is a pure function of what the stack puts within its reach (`ModifierStack::evaluate`), and
// its triangles, normals and collision are a function of the tile alone, so `update_region()` keeps
// each tile whose `evaluation_key()` is the one it was made from and makes the others again. That
// needs no list of what an edit is: an undo, a reorder, an abandoned stroke or a modifier that
// covers the whole terrain all come down to which keys changed. The result is the bytes
// `evaluate_region()` gives for the same stack.

#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/terrain/stack.h>
#include <cy/terrain/tile.h>

namespace cy::terrain {

/// The most tiles along a region edge. Sixteen 64-quad tiles is a 1025-sample lattice, two MiB of
/// heights, which bounds what one request can make the engine evaluate.
inline constexpr u32 kMaxRegionTiles = 16;

/// What an author's region is: its size and its tiling. The unedited surface is the stack's
/// generator.
struct RegionDescription {
    /// Distinguishes this preview's tile identities from a runtime terrain's
    /// (`TileLayout::terrain`).
    u32 terrain = 0;
    /// Tiles along each edge, 1 to `kMaxRegionTiles`.
    u32 tiles = 2;
    /// Metres along each edge. Sample spacing is `extent / (tiles * kTileQuads)`.
    f32 extent = 128.0F;
};

/// The layout a region's tiles use. Heights are quantised over [-512, 1536] metres.
[[nodiscard]] TileLayout region_layout(const RegionDescription& region) noexcept;

/// Refuses a region with no tiles, too many, or a non-finite or non-positive extent.
[[nodiscard]] Status validate_region(const RegionDescription& region) noexcept;

/// Vertices one tile contributes to the region's mesh, holes or not.
inline constexpr u32 kRegionTileVertices = kTileVerts * kTileVerts;

/// One tile of a region: what it was made from, and its share of the region's arrays.
struct RegionTile {
    /// The `ModifierStack::evaluation_key()` it was evaluated for.
    u64 key = 0;
    /// The `RegionSnapshot::revision` that made it. Zero before it has been.
    u64 revision = 0;
    /// Its triangles in `RegionSnapshot::indices`. Its vertices are the `kRegionTileVertices` from
    /// its own place times that.
    u32 first_index = 0;
    u32 index_count = 0;
    u32 hole_quads = 0;
    u32 collision_holes = 0;
    /// The extent of its vertices' heights, in metres.
    f32 low = 0.0F;
    f32 high = 0.0F;
};

/// A region evaluated, stitched and measured.
struct RegionSnapshot {
    /// Samples along an edge: `tiles * kTileQuads + 1`.
    u32 edge = 0;
    /// `edge * edge` stored heights, row-major in z then x, quantised against `region_layout()`.
    Array<u16> heights;
    /// `(edge - 1)^2` material texels, one per quad, row-major in z then x.
    Array<MaterialTexel> texels;
    /// `(edge - 1)^2` flags, one per quad: one where the surface is cut away.
    Array<u8> holes;
    /// Triangles `mesh_tile()` emitted for rendering over every tile, and the quads it left open.
    u32 rendered_triangles = 0;
    u32 rendered_hole_quads = 0;
    /// Collision samples `build_collision()` marked `physics::kHeightFieldHole`, over every tile.
    u32 collision_holes = 0;
    /// What `mesh_tile()` emitted for every tile, joined into one mesh in region metres: the
    /// geometry a viewport draws, holes already left out.
    Array<Vec3> positions;
    Array<Vec3> normals;
    Array<u32> indices;
    /// Row-major in z then x.
    Array<RegionTile> tiles;
    /// Counts the updates. A tile whose `revision` is later than the one a consumer last copied is
    /// a tile to copy again, and so are the indices when `index_revision` is, and the texels when
    /// `texel_revision` is: most edits change neither.
    u64 revision = 0;
    u64 index_revision = 0;
    u64 texel_revision = 0;

    explicit RegionSnapshot(Allocator& allocator) noexcept
        : heights(allocator),
          texels(allocator),
          holes(allocator),
          positions(allocator),
          normals(allocator),
          indices(allocator),
          tiles(allocator) {}
};

/// Evaluate every tile of the region from the stack, then mesh and collide each one. The stack's
/// layout must be `region_layout(region)`.
[[nodiscard]] Expected<RegionSnapshot, Error> evaluate_region(
    Allocator& allocator, const ModifierStack& stack, const RegionDescription& region) noexcept;

/// Bring a snapshot of the same region up to date with the stack, evaluating only the tiles whose
/// `evaluation_key()` changed. A snapshot of another size, or an empty one, is evaluated whole.
/// Every array ends as `evaluate_region()` would have made it. On a refusal the snapshot is
/// unchanged.
[[nodiscard]] Status update_region(Allocator& allocator, const ModifierStack& stack,
                                   const RegionDescription& region,
                                   RegionSnapshot& snapshot) noexcept;

/// A region's lattice without its mesh, laid out as `RegionSnapshot`'s arrays of the same names.
struct RegionSamples {
    Span<const u16> heights;
    Span<const MaterialTexel> texels;
    Span<const u8> holes;
};

/// The region those samples are of, meshed as `evaluate_region()` meshes it. Its tiles have no
/// evaluation key, so `update_region()` would make every one again.
[[nodiscard]] Expected<RegionSnapshot, Error> mesh_region(Allocator& allocator,
                                                          const RegionDescription& region,
                                                          const RegionSamples& samples) noexcept;

/// The tile whose lattice holds the sample nearest to a position, and the sample within it.
struct RegionSample {
    TileCoord tile;
    u32 i = 0;
    u32 j = 0;
};

/// The lattice sample a height is read from at a position. A position outside the region gives the
/// nearest sample on its edge.
[[nodiscard]] RegionSample nearest_sample(const RegionDescription& region, f64 x, f64 z) noexcept;

/// The stack's surface height at a position, from the lattice sample nearest to it. What a flatten
/// brush levels toward: the ground under its first dab as the modifiers beneath it leave it.
[[nodiscard]] Expected<f32, Error> region_height_at(Allocator& allocator,
                                                    const ModifierStack& stack,
                                                    const RegionDescription& region, f64 x,
                                                    f64 z) noexcept;

}  // namespace cy::terrain
