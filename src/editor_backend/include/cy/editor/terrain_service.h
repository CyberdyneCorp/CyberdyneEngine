// SPDX-License-Identifier: MIT
#pragma once
// The engine side of the editor's terrain tools: `terrain.evaluate`. Issue #29, "Terrain (finish)".
//
// The editor records each sculpt, paint and hole stroke as a modifier in its document and sends the
// whole ordered stack after every change — a stroke, an undo, a redo, an enable, a reorder. This
// evaluates it with `cy::terrain` (the modifier stack, meshing and collision), answers with the
// heights, texels and holes the engine computed, and keeps the region for the viewport host to
// draw. Undo therefore needs no inverse here: the editor's history restores the stack, and the same
// stack evaluates to the same bytes.
//
// It also owns the navigation stale flag. Every modifier that appears, disappears or changes marks
// its reach dirty on a `terrain::TerrainNavigation`; the regions accumulate until navigation is
// rebaked. They are the navmesh's one stale flag: the navigation service reports a bake stale while
// they exist and its committed bake clears them (`clear_stale_navigation`).
//
// TERRAIN.EVALUATE REQUEST (schema 1), little-endian:
//   u32 format = 3, u128 terrain, u32 tiles, f32 extent, f32 base_height, u32 modifier_count, then
//   per modifier: u128 identity, u8 kind, u8 enabled, u8 layer (0 is the base; the editor's first
//   layer is 1), and the kind's own record. Positions are normalised over the extent; every length
//   is in metres.
//     0 brush      u8 op (raise, lower, smooth, flatten, paint, hole), f32 radius, f32 strength,
//                  f32 falloff, u32 dab_count, dab_count x (f32 x, f32 z, f32 pressure)
//     1 noise      u64 seed (0 keys it by its place in the stack), f32 amplitude, f32 period,
//                  u32 octaves
//     2 erosion    f32 strength, u32 passes
//     3 crater     f32 x, f32 z, f32 radius, f32 amplitude (negative digs, positive mounds)
//     4 road       f32 width, u8 has_height, f32 height (ignored, and zero, without has_height: the
//                  road then levels to the ground under its first point), u32 point_count,
//                  point_count x (f32 x, f32 z)
//     6 roadbed    f32 width, f32 shoulder, u8 has_height, f32 height, u32 point_count,
//                  point_count x (f32 x, f32 z). A road 4 is level along its centre line only; this
//                  one is level across its width, runs along a smooth curve through its points
//                  (road.h), and without has_height stands on the ground under every one of them.
//     5 heightmap  u8 content[32]: the content hash of a grid `terrain.heightmap.put` delivered
//   Noise, erosion and a heightmap cover the whole terrain.
//   An enabled of 2 is a stroke still being drawn: it is evaluated like an enabled one, and marks
//   no navigation stale, because nothing has been recorded yet. A brush can be one. So can a
//   road being moved, which stands in its recorded place with its recorded identity: the
//   navigation is then left as the recorded road made it.
//
//   Format 2 is format 3 without that state, and is what the editor writes when no stroke is drawn.
//
//   FORMAT 4 is format 3 with a u64 after the format: the generation of the evaluation the caller
//   holds, or zero for none. It lets the reply carry only what changed since.
//
//   FORMAT 1 is still read: the kind byte is absent and the op stands in its place, so every
//   modifier is a brush.
//
// REPLY:
//   u32 format = 1, u64 generation, u32 edge, f32 extent, f32 height_min, f32 height_max,
//   u32 rendered_triangles, u32 rendered_hole_quads, u32 collision_holes, u32 stale_count,
//   stale_count x (f32 min_x, f32 min_z, f32 max_x, f32 max_z) in metres, edge*edge u16 heights,
//   (edge-1)^2 x (u8 layer[4], u8 weight[4]) texels, (edge-1)^2 u8 holes; rows run along x.
//
// REPLY TO FORMAT 4, when a tile of the evaluation the caller holds still stands:
//   u32 format = 2, u64 generation, u64 held (the generation to change), then format 1's fields
//   from edge to the stale regions, u32 tile_count, then per changed tile: u32 index (row-major in
//   z then x), 65*65 u16 heights, 64*64 texels and 64*64 holes, encoded as in format 1. Writing
//   those over the held evaluation gives the bytes a format 1 reply would have carried. When every
//   tile changed, or the caller holds nothing this session evaluated, the reply is format 1.
//
// TERRAIN.HEIGHTMAP.PUT delivers one imported grid, once, so that a stack which stands on it costs
// a hash per evaluation rather than its samples. REQUEST: u32 format = 1, then the cooked terrain
// asset exactly as the importer wrote it (`cy::assets` header and payload); its recorded content
// hash is verified. REPLY: u32 format = 1, u32 count, count x u8 content[32]: every grid the
// session now holds, oldest first. It holds `kMaxTerrainHeightmaps` and drops the oldest. An
// evaluation naming a grid the session does not hold is refused.

#include <cy/core/assets/hash.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/terrain/collision.h>
#include <cy/terrain/region.h>

namespace cy::editor {

/// The newest request format; the earlier ones are read as well.
inline constexpr u32 kTerrainRequestFormat = 4;
/// The format of a `terrain.evaluate` reply that carries the whole region.
inline constexpr u32 kTerrainReplyFormat = 1;
/// The format of one that carries the tiles that changed, which only request format 4 is given.
inline constexpr u32 kTerrainTilesReplyFormat = 2;
/// The format of a `terrain.heightmap.put` request and its reply.
inline constexpr u32 kTerrainHeightmapFormat = 1;
/// The most modifiers one request may carry.
inline constexpr u32 kMaxTerrainModifiers = 4096;
/// The most brush dabs one stroke may carry. The frame limit bounds their sum.
inline constexpr u32 kMaxTerrainDabs = 1U << 20U;
/// The most points an author may give one road. This and the two limits below bound what one record
/// can make the engine compute.
inline constexpr u32 kMaxTerrainRoadPoints = 256;
/// The most octaves one noise may sum.
inline constexpr u32 kMaxTerrainOctaves = 12;
/// The most passes one erosion may run, which also keeps its halo within a tile.
inline constexpr u32 kMaxTerrainErosionPasses = 64;
/// The imported grids one session holds.
inline constexpr usize kMaxTerrainHeightmaps = 8;

/// One session's terrain preview: the last evaluated region and the navigation it made stale.
class TerrainPreview {
public:
    explicit TerrainPreview(Allocator& allocator) noexcept;

    TerrainPreview(const TerrainPreview&) = delete;
    TerrainPreview& operator=(const TerrainPreview&) = delete;

    /// Decode, evaluate and encode one `terrain.evaluate`. On a refusal nothing changes and the
    /// error names the problem.
    [[nodiscard]] Status evaluate(Span<const u8> request, Array<u8>& reply) noexcept;

    /// Keep one imported grid for later evaluations and answer with every grid held. Delivering one
    /// the session already holds makes it the newest.
    [[nodiscard]] Status put_heightmap(Span<const u8> request, Array<u8>& reply) noexcept;

    /// The last evaluated region, or null before the first. For the viewport host.
    [[nodiscard]] const terrain::RegionSnapshot* snapshot() const noexcept {
        return has_snapshot_ ? &snapshot_ : nullptr;
    }
    [[nodiscard]] const terrain::RegionDescription& region() const noexcept { return region_; }
    /// The document identity of the terrain the region is of.
    [[nodiscard]] u64 terrain_low() const noexcept { return terrain_low_; }
    [[nodiscard]] u64 terrain_high() const noexcept { return terrain_high_; }
    /// A digest of what the author made the region's surface from: its size and every enabled
    /// modifier that shapes it, as they were sent and not as they were evaluated. Paint is no part
    /// of it. The same on every machine, where the last bit of an evaluated height is not.
    [[nodiscard]] u64 authored() const noexcept { return authored_; }
    /// Increments on every successful evaluation, so a host knows when to rebuild what it draws.
    [[nodiscard]] u64 generation() const noexcept { return snapshot_.revision; }
    /// Regions whose navigation is stale, in metres over the region.
    [[nodiscard]] Span<const terrain::TerrainBounds> stale_navigation() const noexcept {
        return navigation_.dirty();
    }
    /// Navigation was rebaked over the regions `stale_navigation()` named: they are no longer
    /// stale. The modifiers already seen stay seen, so only a later change marks a region again.
    void clear_stale_navigation() noexcept { navigation_.clear_dirty(); }

private:
    struct Seen {
        u64 identity_low = 0;
        u64 identity_high = 0;
        u64 digest = 0;
        terrain::TerrainBounds reach;
    };

    /// The ground a flatten or a road was levelled to, and what it was read from. Reading it costs
    /// a tile's evaluation, and most edits leave it as it was.
    struct Ground {
        u64 key = 0;
        u32 i = 0;
        u32 j = 0;
        f32 height = 0.0F;
    };

    struct Heightmap {
        assets::ContentHash content;
        Array<u8> payload;

        explicit Heightmap(Allocator& allocator) noexcept : payload(allocator) {}
    };

    /// The ground under each position as the stack so far leaves it, noting them in `current`. A
    /// tile is evaluated once however many of the positions stand on it.
    [[nodiscard]] Status grounds_under(const terrain::ModifierStack& stack,
                                       const terrain::RegionDescription& region,
                                       Span<const terrain::TerrainPoint> at, Array<f32>& heights,
                                       Array<Ground>& current) const noexcept;
    [[nodiscard]] Status mark_changes(Span<const Seen> current) noexcept;
    [[nodiscard]] Status mark_all() noexcept;
    [[nodiscard]] const Heightmap* find_heightmap(
        const assets::ContentHash& content) const noexcept;
    [[nodiscard]] Status attach_heightmap(terrain::ModifierStack& stack, u32 index,
                                          const assets::ContentHash& content) const noexcept;

    Allocator* allocator_;
    terrain::RegionDescription region_;
    terrain::RegionSnapshot snapshot_;
    terrain::TerrainNavigation navigation_;
    Array<Seen> seen_;
    Array<Ground> grounds_;        ///< of the last evaluation
    Array<Heightmap> heightmaps_;  ///< oldest first
    u64 terrain_low_ = 0;
    u64 terrain_high_ = 0;
    u64 authored_ = 0;
    bool has_snapshot_ = false;
};

}  // namespace cy::editor
