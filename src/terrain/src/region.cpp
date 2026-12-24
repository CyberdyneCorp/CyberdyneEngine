// SPDX-License-Identifier: MIT
// An author's terrain region: evaluated from the modifier stack, stitched, meshed and collided.
// Issue #29, "Terrain (finish)".

#include <cy/terrain/collision.h>
#include <cy/terrain/deform.h>
#include <cy/terrain/meshing.h>
#include <cy/terrain/region.h>
#include <cy/terrain/surface.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace cy::terrain {
namespace {

[[nodiscard]] MeshOptions same_level_mesh() noexcept {
    MeshOptions options;
    for (u8& level : options.neighbour_level) {
        level = 0;
    }
    options.include_visual = false;
    return options;
}

/// Copy one tile's heights, texels and holes into the stitched lattice. A shared boundary sample
/// is written by both tiles with the same value, so the order does not matter.
/// Answers whether a texel changed.
bool stitch(const TerrainTile& tile, u32 tile_x, u32 tile_z, RegionSnapshot& out) noexcept {
    const u32 edge = out.edge;
    const u32 quads = edge - 1;
    for (u32 j = 0; j < kTileVerts; ++j) {
        for (u32 i = 0; i < kTileVerts; ++i) {
            const u32 x = (tile_x * kTileQuads) + i;
            const u32 z = (tile_z * kTileQuads) + j;
            out.heights[(static_cast<usize>(z) * edge) + x] = tile.stored(i, j);
        }
    }
    bool repainted = false;
    for (u32 j = 0; j < kTileTexels; ++j) {
        for (u32 i = 0; i < kTileTexels; ++i) {
            const usize at = (static_cast<usize>((tile_z * kTileQuads) + j) * quads) +
                             (static_cast<usize>(tile_x) * kTileQuads) + i;
            repainted = repainted || out.texels[at] != tile.texel(i, j);
            out.texels[at] = tile.texel(i, j);
            out.holes[at] = tile.hole(i, j) ? 1U : 0U;
        }
    }
    return repainted;
}

/// One tile made again: its mesh, and what its collision left open.
struct RemadeTile {
    u32 slot = 0;
    u64 key = 0;
    u32 collision_holes = 0;
    u32 hole_quads = 0;
    TerrainMesh mesh;

    explicit RemadeTile(Allocator& allocator) noexcept : mesh(allocator) {}
};

/// The tiles an update makes again, held apart until every one of them has succeeded.
struct Remade {
    TerrainStore store;
    Array<RemadeTile> tiles;

    Remade(Allocator& allocator, const TileLayout& layout) noexcept
        : store(allocator, layout), tiles(allocator) {}
};

[[nodiscard]] TileCoord coord_of(u32 slot, u32 tiles) noexcept {
    return TileCoord{static_cast<i32>(slot % tiles), static_cast<i32>(slot / tiles), 0};
}

/// Mesh and collide one tile.
[[nodiscard]] Status build_tile(Allocator& allocator, TerrainTile&& tile, u32 slot, u64 key,
                                Remade& out) noexcept {
    const TileCoord coord = tile.coord;
    if (Status inserted = out.store.insert(std::move(tile)); !inserted) {
        return inserted;
    }
    const HeightfieldSource heights(out.store, nullptr);
    MeshReport report;
    Expected<TerrainMesh, Error> mesh =
        mesh_tile(allocator, out.store, heights, nullptr, coord, same_level_mesh(), report);
    if (!mesh) {
        return make_unexpected(mesh.error());
    }
    const Expected<CollisionTile, Error> collision =
        build_collision(allocator, out.store, heights, coord, CollisionConfig{});
    if (!collision) {
        return make_unexpected(collision.error());
    }
    RemadeTile made(allocator);
    made.slot = slot;
    made.key = key;
    made.collision_holes = collision.value().holes;
    made.hole_quads = report.hole_quads;
    made.mesh = std::move(mesh.value());
    return out.tiles.push_back(std::move(made));
}

/// Size a snapshot for a region whose every tile is still to be made.
[[nodiscard]] Status size_snapshot(const RegionDescription& region, RegionSnapshot& out) noexcept {
    const usize tiles = static_cast<usize>(region.tiles) * region.tiles;
    out.edge = (region.tiles * kTileQuads) + 1;
    const usize quads = static_cast<usize>(out.edge - 1) * (out.edge - 1);
    Status sized = out.heights.resize(static_cast<usize>(out.edge) * out.edge);
    sized = sized ? out.texels.resize(quads) : sized;
    sized = sized ? out.holes.resize(quads) : sized;
    sized = sized ? out.positions.resize(tiles * kRegionTileVertices) : sized;
    sized = sized ? out.normals.resize(tiles * kRegionTileVertices) : sized;
    return sized ? out.tiles.resize(tiles) : sized;
}

/// The region's triangles with the remade tiles' in place of their old ones. Which triangles a tile
/// has depends on its holes alone, so most edits change none: answers whether `out` was filled.
[[nodiscard]] Expected<bool, Error> join_indices(const RegionSnapshot& snapshot,
                                                 Span<const RemadeTile> remade,
                                                 Array<u32>& out) noexcept {
    const auto same = [&](const RemadeTile& made) noexcept {
        const RegionTile& was = snapshot.tiles[made.slot];
        const Span<const u32> now = made.mesh.indices.span();
        const u32 base = made.slot * kRegionTileVertices;
        const Span<const u32> old =
            snapshot.indices.span().subspan(was.first_index, was.index_count);
        return was.revision != 0 &&
               std::ranges::equal(now, old, {}, [&](u32 index) { return index + base; });
    };
    if (std::ranges::all_of(remade, same)) {
        return false;
    }
    usize total = snapshot.indices.size();
    for (const RemadeTile& made : remade) {
        total += made.mesh.indices.size();
        total -= snapshot.tiles[made.slot].index_count;
    }
    if (Status reserved = out.reserve(total); !reserved) {
        return make_unexpected(reserved.error());
    }
    usize next = 0;
    for (u32 slot = 0; slot < snapshot.tiles.size(); ++slot) {
        if (next == remade.size() || remade[next].slot != slot) {
            const RegionTile& kept = snapshot.tiles[slot];
            if (Status copied =
                    out.append(snapshot.indices.span().subspan(kept.first_index, kept.index_count));
                !copied) {
                return make_unexpected(copied.error());
            }
            continue;
        }
        for (const u32 index : remade[next].mesh.indices.span()) {
            if (Status pushed = out.push_back(index + (slot * kRegionTileVertices)); !pushed) {
                return make_unexpected(pushed.error());
            }
        }
        ++next;
    }
    return true;
}

/// Put one remade tile in its place. Everything it writes has been sized, so it cannot fail.
void place(const RemadeTile& made, const TerrainStore& store, u32 tiles,
           RegionSnapshot& out) noexcept {
    const TileCoord coord = coord_of(made.slot, tiles);
    RegionTile& tile = out.tiles[made.slot];
    const bool repainted =
        stitch(*store.find(coord), static_cast<u32>(coord.x), static_cast<u32>(coord.z), out);
    if (repainted || tile.revision == 0) {
        out.texel_revision = out.revision;
    }
    tile.key = made.key;
    tile.revision = out.revision;
    tile.index_count = static_cast<u32>(made.mesh.indices.size());
    tile.hole_quads = made.hole_quads;
    tile.collision_holes = made.collision_holes;
    // Tile-local positions become region positions.
    const Vec3 origin{static_cast<f32>(made.mesh.bounds.min_x), 0.0F,
                      static_cast<f32>(made.mesh.bounds.min_z)};
    const usize first = static_cast<usize>(made.slot) * kRegionTileVertices;
    tile.low = made.mesh.positions[0].y;
    tile.high = tile.low;
    for (usize vertex = 0; vertex < kRegionTileVertices; ++vertex) {
        const Vec3 at = made.mesh.positions[vertex] + origin;
        out.positions[first + vertex] = at;
        out.normals[first + vertex] = made.mesh.normals[vertex];
        tile.low = std::min(tile.low, at.y);
        tile.high = std::max(tile.high, at.y);
    }
}

/// The counts over every tile, and where each tile's triangles start.
void total(RegionSnapshot& out) noexcept {
    u32 indices = 0;
    out.rendered_hole_quads = 0;
    out.collision_holes = 0;
    for (RegionTile& tile : out.tiles.span()) {
        tile.first_index = indices;
        indices += tile.index_count;
        out.rendered_hole_quads += tile.hole_quads;
        out.collision_holes += tile.collision_holes;
    }
    out.rendered_triangles = indices / 3;
}

/// Put the remade tiles into a sized snapshot. On a failure it is unchanged.
[[nodiscard]] Status commit(Allocator& allocator, const Remade& remade, u32 tiles,
                            RegionSnapshot& snapshot) noexcept {
    Array<u32> indices(allocator);
    const Expected<bool, Error> joined = join_indices(snapshot, remade.tiles.span(), indices);
    if (!joined) {
        return make_unexpected(joined.error());
    }
    ++snapshot.revision;
    for (const RemadeTile& made : remade.tiles.span()) {
        place(made, remade.store, tiles, snapshot);
    }
    if (joined.value()) {
        snapshot.indices = std::move(indices);
        snapshot.index_revision = snapshot.revision;
    }
    total(snapshot);
    return ok();
}

/// Evaluate the tiles of a sized snapshot whose keys changed, then put them all in place.
[[nodiscard]] Status refresh(Allocator& allocator, const ModifierStack& stack,
                             const RegionDescription& region, RegionSnapshot& snapshot) noexcept {
    Remade remade(allocator, region_layout(region));
    for (u32 slot = 0; slot < snapshot.tiles.size(); ++slot) {
        const TileCoord coord = coord_of(slot, region.tiles);
        const Expected<u64, Error> key = stack.evaluation_key(allocator, coord);
        if (!key) {
            return make_unexpected(key.error());
        }
        const RegionTile& was = snapshot.tiles[slot];
        if (was.revision != 0 && was.key == key.value()) {
            continue;
        }
        Expected<TerrainTile, Error> tile = stack.evaluate(allocator, coord);
        if (!tile) {
            return make_unexpected(tile.error());
        }
        if (Status made = build_tile(allocator, std::move(tile.value()), slot, key.value(), remade);
            !made) {
            return made;
        }
    }
    return commit(allocator, remade, region.tiles, snapshot);
}

/// One tile of a lattice: `stitch` the other way.
void cut(const RegionSamples& samples, u32 edge, TerrainTile& tile) noexcept {
    const usize quads = edge - 1;
    const usize left = static_cast<usize>(tile.coord.x) * kTileQuads;
    const usize top = static_cast<usize>(tile.coord.z) * kTileQuads;
    for (u32 j = 0; j < kTileVerts; ++j) {
        for (u32 i = 0; i < kTileVerts; ++i) {
            tile.set_stored(i, j, samples.heights[((top + j) * edge) + left + i]);
        }
    }
    for (u32 j = 0; j < kTileTexels; ++j) {
        for (u32 i = 0; i < kTileTexels; ++i) {
            const usize at = ((top + j) * quads) + left + i;
            tile.texel(i, j) = samples.texels[at];
            tile.set_hole(i, j, samples.holes[at] != 0);
        }
    }
}

}  // namespace

TileLayout region_layout(const RegionDescription& region) noexcept {
    TileLayout layout;
    layout.scheme = CoordinateScheme::PlanarGrid;
    layout.terrain = region.terrain;
    layout.tile_metres = region.extent / static_cast<f32>((region.tiles == 0) ? 1 : region.tiles);
    layout.levels = 1;
    layout.level_ratio = 2;
    layout.height_min = -512.0F;
    layout.height_max = 1536.0F;
    return layout;
}

Status validate_region(const RegionDescription& region) noexcept {
    if (region.tiles == 0 || region.tiles > kMaxRegionTiles) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a region is between one and sixteen tiles along an edge");
    }
    if (!std::isfinite(region.extent) || !(region.extent > 0.0F) || region.extent > 65536.0F) {
        return fail(ErrorCode::InvalidArgument,
                    "terrain: a region needs a finite extent between zero and 65536 metres");
    }
    return ok();
}

Expected<RegionSnapshot, Error> evaluate_region(Allocator& allocator, const ModifierStack& stack,
                                                const RegionDescription& region) noexcept {
    RegionSnapshot out(allocator);
    if (Status updated = update_region(allocator, stack, region, out); !updated) {
        return make_unexpected(updated.error());
    }
    return out;
}

Status update_region(Allocator& allocator, const ModifierStack& stack,
                     const RegionDescription& region, RegionSnapshot& snapshot) noexcept {
    if (Status valid = validate_region(region); !valid) {
        return valid;
    }
    if (snapshot.tiles.size() == static_cast<usize>(region.tiles) * region.tiles) {
        return refresh(allocator, stack, region, snapshot);
    }
    RegionSnapshot whole(allocator);
    whole.revision = snapshot.revision;
    if (Status sized = size_snapshot(region, whole); !sized) {
        return sized;
    }
    if (Status made = refresh(allocator, stack, region, whole); !made) {
        return made;
    }
    snapshot = std::move(whole);
    return ok();
}

Expected<RegionSnapshot, Error> mesh_region(Allocator& allocator, const RegionDescription& region,
                                            const RegionSamples& samples) noexcept {
    if (Status valid = validate_region(region); !valid) {
        return make_unexpected(valid.error());
    }
    const u32 edge = (region.tiles * kTileQuads) + 1;
    const usize quads = static_cast<usize>(edge - 1) * (edge - 1);
    if (samples.heights.size() != static_cast<usize>(edge) * edge ||
        samples.texels.size() != quads || samples.holes.size() != quads) {
        return fail(ErrorCode::InvalidArgument, "terrain: the samples are not the region's size");
    }
    RegionSnapshot out(allocator);
    if (Status sized = size_snapshot(region, out); !sized) {
        return make_unexpected(sized.error());
    }
    const TileLayout layout = region_layout(region);
    Remade remade(allocator, layout);
    for (u32 slot = 0; slot < out.tiles.size(); ++slot) {
        Expected<TerrainTile, Error> tile =
            TerrainTile::create(allocator, layout, coord_of(slot, region.tiles), 0.0F);
        if (!tile) {
            return make_unexpected(tile.error());
        }
        cut(samples, edge, tile.value());
        tile->refresh_extent(layout);
        if (Status made = build_tile(allocator, std::move(tile.value()), slot, 0, remade); !made) {
            return make_unexpected(made.error());
        }
    }
    if (Status put = commit(allocator, remade, region.tiles, out); !put) {
        return make_unexpected(put.error());
    }
    return out;
}

RegionSample nearest_sample(const RegionDescription& region, f64 x, f64 z) noexcept {
    const auto spacing = static_cast<f64>(region_layout(region).sample_metres(0));
    const u32 last = region.tiles * kTileQuads;
    const auto along = [&](f64 metres) noexcept {
        return static_cast<u32>(
            std::clamp(std::round(metres / spacing), 0.0, static_cast<f64>(last)));
    };
    const u32 sample_x = along(x);
    const u32 sample_z = along(z);
    // The last lattice line belongs to the previous tile's far edge, which holds the same value.
    const u32 tile_x = std::min(sample_x / kTileQuads, region.tiles - 1);
    const u32 tile_z = std::min(sample_z / kTileQuads, region.tiles - 1);
    return RegionSample{TileCoord{static_cast<i32>(tile_x), static_cast<i32>(tile_z), 0},
                        sample_x - (tile_x * kTileQuads), sample_z - (tile_z * kTileQuads)};
}

Expected<f32, Error> region_height_at(Allocator& allocator, const ModifierStack& stack,
                                      const RegionDescription& region, f64 x, f64 z) noexcept {
    if (Status valid = validate_region(region); !valid) {
        return make_unexpected(valid.error());
    }
    const RegionSample at = nearest_sample(region, x, z);
    const Expected<TerrainTile, Error> tile = stack.evaluate(allocator, at.tile);
    if (!tile) {
        return make_unexpected(tile.error());
    }
    return dequantise_height(region_layout(region), tile.value().stored(at.i, at.j));
}

}  // namespace cy::terrain
