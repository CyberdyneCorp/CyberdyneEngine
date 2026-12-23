// The modifier stack: determinism, a sculpt that survives an insertion beneath it, the derivation
// key, the scoped re-evaluation of one edit, the halo that keeps a tile independent of its
// neighbours, and the cook that flattens the stack away. M10 task 2.2.
//
// HOW THIS SUITE WAS SHOWN TO BE ABLE TO FAIL, AND WHAT THAT EXPOSED IN THE SUITE ITSELF.
//
// `ModifierStack::halo_samples()` was changed to return zero. The halo case AS FIRST WRITTEN —
// comparing two adjacent tiles' shared boundary column — STILL PASSED, because an erosion pass
// never writes a tile's outermost sample and the two neighbours therefore agree there whether the
// halo is six samples or none. That is the trap this project has paid for before: a test whose
// scene cannot contend.
//
// The case was rewritten to compare the same piece of world under two layouts whose origins differ
// by half a tile — a sample one step inside one layout's tile edge is thirty-two steps inside the
// other's — and the same mutation then went red on the first sample, by tens of centimetres. The
// halo was restored and the case went green. Both halves are reported in this milestone's
// `verified_failing`.

#include <cy/test/test.h>

#include <vector>

#include "fixtures.h"

namespace test = cy::terrain::test;
using namespace cy::terrain;

namespace {

[[nodiscard]] Modifier noise_modifier() noexcept {
    Modifier modifier;
    modifier.kind = ModifierKind::Noise;
    modifier.name = "ridges";
    modifier.bounds = TerrainBounds{-10000.0, -10000.0, 10000.0, 10000.0};
    modifier.amplitude = 12.0F;
    modifier.period = 64.0F;
    modifier.iterations = 3;
    return modifier;
}

[[nodiscard]] TerrainGenerator generator() noexcept {
    TerrainGenerator value;
    value.period = 512.0F;
    value.amplitude = 90.0F;
    value.octaves = 4;
    value.base_height = 120.0F;
    return value;
}

}  // namespace

CY_TEST_CASE("evaluation is deterministic: the same stack and tile produce the same bytes") {
    const TileLayout shape = test::layout();
    ModifierStack stack(test::allocator(), shape, 0xC0FFEE);
    stack.set_generator(generator());
    CY_REQUIRE(stack.add(noise_modifier()).has_value());

    cy::Expected<TerrainTile, cy::Error> first =
        stack.evaluate(test::allocator(), TileCoord{2, -3, 0});
    cy::Expected<TerrainTile, cy::Error> second =
        stack.evaluate(test::allocator(), TileCoord{2, -3, 0});
    CY_REQUIRE(first.has_value());
    CY_REQUIRE(second.has_value());
    for (cy::usize index = 0; index < kTileHeights; ++index) {
        CY_REQUIRE_EQ(first.value().heights[index], second.value().heights[index]);
    }
    CY_CHECK_EQ(first.value().derivation_key, second.value().derivation_key);
    CY_CHECK_NE(first.value().derivation_key, stack.derivation_key(TileCoord{3, -3, 0}));
}

CY_TEST_CASE("inserting erosion beneath a sculpt preserves the sculpt and reapplies it above") {
    const TileLayout shape = test::layout();
    ModifierStack stack(test::allocator(), shape, 7);
    stack.set_generator(generator());

    Modifier sculpt;
    sculpt.kind = ModifierKind::Sculpt;
    sculpt.name = "the artist's hill";
    sculpt.bounds = TerrainBounds{64.0, 64.0, 128.0, 128.0};
    sculpt.amplitude = 1.0F;
    cy::Expected<cy::u32, cy::Error> sculpt_index = stack.add(sculpt);
    CY_REQUIRE(sculpt_index.has_value());

    cy::f32 offsets[25];
    for (cy::f32& offset : offsets) {
        offset = 30.0F;
    }
    CY_REQUIRE(stack.add_sculpt(sculpt_index.value(), 5, cy::Span<const cy::f32>(offsets, 25))
                   .has_value());

    // The sculpt's contribution is measured AGAINST THE SAME TILE WITH THE SCULPT DISABLED, not
    // against another position: the generator is noise, so two positions differ for reasons that
    // have nothing to do with the sculpt.
    CY_REQUIRE(stack.set_enabled(sculpt_index.value(), false).has_value());
    cy::Expected<TerrainTile, cy::Error> without =
        stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
    CY_REQUIRE(stack.set_enabled(sculpt_index.value(), true).has_value());
    cy::Expected<TerrainTile, cy::Error> with =
        stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
    CY_REQUIRE(without.has_value());
    CY_REQUIRE(with.has_value());
    // Sample (24, 24) is at x = z = 96 m, inside the sculpt, and the stamp is thirty metres.
    CY_CHECK_NEAR(
        tile_height(shape, with.value(), 24, 24) - tile_height(shape, without.value(), 24, 24),
        30.0F, 0.01F);

    // The author inserts an erosion pass BENEATH the sculpt, which is the scenario's own operation.
    Modifier erosion;
    erosion.kind = ModifierKind::Erosion;
    erosion.name = "thermal";
    erosion.bounds = TerrainBounds{-10000.0, -10000.0, 10000.0, 10000.0};
    erosion.amplitude = 0.5F;
    erosion.iterations = 4;
    CY_REQUIRE(stack.insert_at(0, erosion).has_value());
    CY_REQUIRE_EQ(stack.modifiers()[0].kind, ModifierKind::Erosion);
    CY_REQUIRE_EQ(stack.modifiers()[1].kind, ModifierKind::Sculpt);

    CY_REQUIRE(stack.set_enabled(1, false).has_value());
    cy::Expected<TerrainTile, cy::Error> eroded_without =
        stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
    CY_REQUIRE(stack.set_enabled(1, true).has_value());
    cy::Expected<TerrainTile, cy::Error> eroded_with =
        stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
    CY_REQUIRE(eroded_without.has_value());
    CY_REQUIRE(eroded_with.has_value());

    // Erosion changed the ground — the terrain beneath the sculpt is not what it was — and the
    // sculpt is still exactly thirty metres above whatever is now underneath it. A sculpt baked
    // into the heightfield would have been smoothed away with the ground.
    CY_CHECK_NE(tile_height(shape, eroded_without.value(), 5, 5),
                tile_height(shape, without.value(), 5, 5));
    CY_CHECK_NEAR(tile_height(shape, eroded_with.value(), 24, 24) -
                      tile_height(shape, eroded_without.value(), 24, 24),
                  30.0F, 0.01F);
}

CY_TEST_CASE("reordering, disabling and editing all change the derivation key") {
    const TileLayout shape = test::layout();
    ModifierStack stack(test::allocator(), shape, 11);
    stack.set_generator(generator());

    Modifier flatten;
    flatten.kind = ModifierKind::Flatten;
    flatten.name = "build site";
    flatten.bounds = TerrainBounds{0.0, 0.0, 64.0, 64.0};
    flatten.height = 100.0F;
    CY_REQUIRE(stack.add(noise_modifier()).has_value());
    CY_REQUIRE(stack.add(flatten).has_value());

    const TileCoord coord{0, 0, 0};
    const cy::u64 original = stack.derivation_key(coord);

    CY_REQUIRE(stack.move(0, 1).has_value());
    const cy::u64 reordered = stack.derivation_key(coord);
    CY_CHECK_NE(original, reordered);
    CY_REQUIRE(stack.move(1, 0).has_value());
    CY_CHECK_EQ(stack.derivation_key(coord), original);

    CY_REQUIRE(stack.set_enabled(1, false).has_value());
    CY_CHECK_NE(stack.derivation_key(coord), original);
    CY_REQUIRE(stack.set_enabled(1, true).has_value());
    CY_CHECK_EQ(stack.derivation_key(coord), original);

    // A disabled modifier contributes nothing, which is what "disabled" has to mean for a
    // non-destructive stack.
    CY_REQUIRE(stack.set_enabled(1, false).has_value());
    cy::Expected<TerrainTile, cy::Error> without = stack.evaluate(test::allocator(), coord);
    CY_REQUIRE(stack.set_enabled(1, true).has_value());
    cy::Expected<TerrainTile, cy::Error> with = stack.evaluate(test::allocator(), coord);
    CY_REQUIRE(without.has_value());
    CY_REQUIRE(with.has_value());
    CY_CHECK_NE(with.value().stored(4, 4), without.value().stored(4, 4));
}

CY_TEST_CASE("one road edit is scoped to the tiles its stamp and declared radius reach") {
    const TileLayout shape = test::layout();
    ModifierStack stack(test::allocator(), shape, 3);
    stack.set_generator(generator());

    Modifier road;
    road.kind = ModifierKind::RoadSpline;
    road.name = "the valley road";
    road.bounds = TerrainBounds{100.0, 100.0, 400.0, 140.0};
    road.radius = 20.0F;
    road.period = 12.0F;
    road.height = 110.0F;
    road.layer = 9;
    road.suppresses_foliage = true;
    cy::Expected<cy::u32, cy::Error> index = stack.add(road);
    CY_REQUIRE(index.has_value());
    const TerrainPoint points[3] = {{110.0, 120.0}, {250.0, 120.0}, {390.0, 120.0}};
    CY_REQUIRE(
        stack.add_spline(index.value(), cy::Span<const TerrainPoint>(points, 3)).has_value());
    CY_REQUIRE(stack.declare_decoration(9, true).has_value());

    cy::Array<TileCoord> dirty(test::allocator());
    CY_REQUIRE(stack.dirty_tiles(index.value(), 0, dirty).has_value());
    // Bounds plus twenty metres, over 256 m tiles: x from 80 to 420 and z from 80 to 160, which is
    // tiles 0 and 1 in x and tile 0 in z.
    CY_REQUIRE_EQ(dirty.size(), 2U);
    for (const TileCoord& coord : dirty.span()) {
        CY_CHECK(tile_bounds(shape, coord).overlaps(modifier_reach(stack.modifiers()[0])));
    }

    // A tile the road does not reach is untouched by moving it, which is what "only the regions its
    // stamp and declared radius reach SHALL be re-evaluated" buys.
    const TileCoord far{5, 5, 0};
    cy::Expected<TerrainTile, cy::Error> before = stack.evaluate(test::allocator(), far);
    CY_REQUIRE(before.has_value());
    const TerrainPoint moved[3] = {{110.0, 130.0}, {250.0, 130.0}, {390.0, 130.0}};
    CY_REQUIRE(stack.add_spline(index.value(), cy::Span<const TerrainPoint>(moved, 3)).has_value());
    cy::Expected<TerrainTile, cy::Error> after = stack.evaluate(test::allocator(), far);
    CY_REQUIRE(after.has_value());
    for (cy::usize sample = 0; sample < kTileHeights; ++sample) {
        CY_REQUIRE_EQ(before.value().heights[sample], after.value().heights[sample]);
    }
}

CY_TEST_CASE("a road blends into the material and suppresses foliage along its width") {
    const TileLayout shape = test::layout();
    ModifierStack stack(test::allocator(), shape, 3);
    stack.set_generator(generator());

    Modifier road;
    road.kind = ModifierKind::RoadSpline;
    road.name = "the forest road";
    road.bounds = TerrainBounds{0.0, 100.0, 256.0, 140.0};
    road.period = 16.0F;
    road.height = 120.0F;
    road.layer = 9;
    cy::Expected<cy::u32, cy::Error> index = stack.add(road);
    CY_REQUIRE(index.has_value());
    const TerrainPoint points[2] = {{0.0, 120.0}, {256.0, 120.0}};
    CY_REQUIRE(
        stack.add_spline(index.value(), cy::Span<const TerrainPoint>(points, 2)).has_value());
    CY_REQUIRE(stack.declare_decoration(9, true).has_value());

    cy::Expected<TerrainTile, cy::Error> tile =
        stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
    CY_REQUIRE(tile.has_value());

    // Texel 30 is z in [120, 124), on the road; texel 5 is z in [20, 24), off it.
    CY_CHECK_EQ(tile.value().texel(10, 30).dominant(), 9U);
    CY_CHECK_NE(tile.value().texel(10, 5).dominant(), 9U);
    CY_CHECK(stack.suppresses_foliage(9));
    CY_CHECK_FALSE(stack.suppresses_foliage(0));
    // And the surface was levelled toward the spline's height along its width.
    CY_CHECK_NEAR(tile_height(shape, tile.value(), 10, 30), 120.0F, 2.0F);
}

CY_TEST_CASE("an erosion pass reads its declared halo, so the tiling does not show") {
    // THE TEST THAT ACTUALLY CONTENDS. Comparing two adjacent tiles' shared column proves nothing
    // about a halo: an erosion pass never writes a tile's outermost sample, so two neighbours agree
    // there whether the halo is six samples or none. What a missing halo changes is the samples
    // JUST INSIDE the boundary, and the only thing to compare them against is the same piece of
    // world evaluated where it is NOT near a boundary.
    //
    // So the same terrain is evaluated under two layouts whose origins differ by half a tile. The
    // generator is a function of world position, so a correct evaluation is too; a sample one step
    // inside one layout's tile edge is thirty-two steps inside the other's, and the two must agree.
    const TileLayout shape = test::layout();
    TileLayout shifted = shape;
    shifted.origin_x = -128.0;

    ModifierStack stack(test::allocator(), shape, 42);
    ModifierStack offset(test::allocator(), shifted, 42);
    Modifier erosion;
    erosion.kind = ModifierKind::Erosion;
    erosion.name = "thermal";
    erosion.bounds = TerrainBounds{-10000.0, -10000.0, 10000.0, 10000.0};
    erosion.amplitude = 0.6F;
    erosion.iterations = 6;
    stack.set_generator(generator());
    offset.set_generator(generator());
    CY_REQUIRE(stack.add(erosion).has_value());
    CY_REQUIRE(offset.add(erosion).has_value());

    cy::Expected<TerrainTile, cy::Error> aligned =
        stack.evaluate(test::allocator(), TileCoord{1, 0, 0});
    cy::Expected<TerrainTile, cy::Error> interior =
        offset.evaluate(test::allocator(), TileCoord{1, 0, 0});
    CY_REQUIRE(aligned.has_value());
    CY_REQUIRE(interior.has_value());

    // Sample i of the aligned tile is at x = (64 + i) * 4; the shifted layout puts that same point
    // at -128 + (64 + k) * 4, so k = i + 32. The first eight samples inside the edge are the ones a
    // zero halo gets wrong, and they are the ones compared.
    for (cy::u32 i = 0; i < 8; ++i) {
        for (cy::u32 j = 0; j < kTileVerts; ++j) {
            CY_REQUIRE_EQ(aligned.value().stored(i, j), interior.value().stored(i + 32, j));
        }
    }

    // And two adjacent tiles still share their boundary column exactly, which is the property the
    // meshing suite then rests on.
    cy::Expected<TerrainTile, cy::Error> left =
        stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
    CY_REQUIRE(left.has_value());
    for (cy::u32 j = 0; j < kTileVerts; ++j) {
        CY_REQUIRE_EQ(left.value().stored(kTileQuads, j), aligned.value().stored(0, j));
    }
}

CY_TEST_CASE("two adjacent tiles agree on their shared edge under erosion, once and stacked") {
    // Each tile evaluates its own padded grid, so the shared column agrees only when a pass reads
    // the previous pass alone (an in-place sweep carries the scan's origin along with it) and the
    // halo covers EVERY neighbourhood pass in the stack rather than the widest modifier's.
    // Steep single-octave ground and full strength, so an error is not lost in the quantisation.
    const TileLayout shape = test::layout();
    TerrainGenerator steep;
    steep.period = 16.0F;
    steep.amplitude = 200.0F;
    steep.octaves = 1;
    steep.base_height = 400.0F;
    for (const cy::u32 stacked : {1U, 3U}) {
        ModifierStack stack(test::allocator(), shape, 42);
        stack.set_generator(steep);
        for (cy::u32 count = 0; count < stacked; ++count) {
            Modifier erosion;
            erosion.kind = ModifierKind::Erosion;
            erosion.bounds = TerrainBounds{-10000.0, -10000.0, 10000.0, 10000.0};
            erosion.amplitude = 1.0F;
            erosion.iterations = 4;
            CY_REQUIRE(stack.add(erosion).has_value());
        }
        cy::Expected<TerrainTile, cy::Error> left =
            stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
        cy::Expected<TerrainTile, cy::Error> right =
            stack.evaluate(test::allocator(), TileCoord{1, 0, 0});
        CY_REQUIRE(left.has_value());
        CY_REQUIRE(right.has_value());
        cy::u32 disagreements = 0;
        for (cy::u32 j = 0; j < kTileVerts; ++j) {
            disagreements +=
                (left.value().stored(kTileQuads, j) == right.value().stored(0, j)) ? 0U : 1U;
        }
        CY_CHECK_EQ(disagreements, 0U);
    }
}

CY_TEST_CASE("erosion changes nothing outside its bounds and declared radius") {
    const TileLayout shape = test::layout();
    ModifierStack stack(test::allocator(), shape, 42);
    stack.set_generator(generator());
    cy::Expected<TerrainTile, cy::Error> before =
        stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
    Modifier erosion;
    erosion.kind = ModifierKind::Erosion;
    erosion.bounds = TerrainBounds{80.0, 80.0, 160.0, 160.0};
    erosion.amplitude = 1.0F;
    erosion.iterations = 6;
    CY_REQUIRE(stack.add(erosion).has_value());
    cy::Expected<TerrainTile, cy::Error> after =
        stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
    CY_REQUIRE(before.has_value());
    CY_REQUIRE(after.has_value());
    cy::u32 changed_inside = 0;
    cy::u32 changed_outside = 0;
    for (cy::u32 j = 0; j < kTileVerts; ++j) {
        for (cy::u32 i = 0; i < kTileVerts; ++i) {
            if (before.value().stored(i, j) == after.value().stored(i, j)) {
                continue;
            }
            // Samples are four metres apart: the bounds are samples 20 to 40.
            const bool inside = i >= 20 && i <= 40 && j >= 20 && j <= 40;
            changed_inside += inside ? 1U : 0U;
            changed_outside += inside ? 0U : 1U;
        }
    }
    CY_CHECK_GT(changed_inside, 100U);
    CY_CHECK_EQ(changed_outside, 0U);
}

CY_TEST_CASE("a seeded noise modifier keeps its hills when the stack around it changes") {
    const TileLayout shape = test::layout();
    const TileCoord coord{0, 0, 0};
    Modifier seeded = noise_modifier();
    seeded.seed = 99;
    Modifier beneath = noise_modifier();
    beneath.enabled = false;

    ModifierStack alone(test::allocator(), shape, 42);
    CY_REQUIRE(alone.add(seeded).has_value());
    ModifierStack above(test::allocator(), shape, 42);
    CY_REQUIRE(above.add(beneath).has_value());
    CY_REQUIRE(above.add(seeded).has_value());
    cy::Expected<TerrainTile, cy::Error> first = alone.evaluate(test::allocator(), coord);
    cy::Expected<TerrainTile, cy::Error> second = above.evaluate(test::allocator(), coord);
    CY_REQUIRE(first.has_value());
    CY_REQUIRE(second.has_value());
    CY_CHECK_EQ(first.value().stored(9, 9), second.value().stored(9, 9));
    CY_CHECK_EQ(first.value().stored(40, 17), second.value().stored(40, 17));
    CY_CHECK_EQ(alone.derivation_key(coord), above.derivation_key(coord));

    seeded.seed = 100;
    ModifierStack other(test::allocator(), shape, 42);
    CY_REQUIRE(other.add(seeded).has_value());
    CY_CHECK_NE(other.derivation_key(coord), alone.derivation_key(coord));

    // Without a seed the position in the stack IS the key, so two stacks that place the modifier
    // differently make different ground and must not share a derivation key.
    ModifierStack unseeded(test::allocator(), shape, 42);
    CY_REQUIRE(unseeded.add(noise_modifier()).has_value());
    ModifierStack shifted(test::allocator(), shape, 42);
    CY_REQUIRE(shifted.add(beneath).has_value());
    CY_REQUIRE(shifted.add(noise_modifier()).has_value());
    CY_CHECK_NE(unseeded.derivation_key(coord), shifted.derivation_key(coord));
}

CY_TEST_CASE("an imported heightmap replaces the ground beneath it and its samples land exactly") {
    // One tile's worth of samples, each a different height, over the tile's own 256 metres.
    std::vector<cy::u8> payload = test::heightmap_payload(
        kTileVerts, 4.0F, [](cy::u32 i, cy::u32 j) { return static_cast<cy::u16>((j * 256) + i); });
    const cy::Expected<HeightmapView, cy::Error> grid =
        read_heightmap(cy::Span<const cy::u8>(payload.data(), payload.size()));
    CY_REQUIRE(grid.has_value());

    const TileLayout shape = test::layout();
    ModifierStack stack(test::allocator(), shape, 5);
    stack.set_generator(generator());
    Modifier imported;
    imported.kind = ModifierKind::Heightmap;
    imported.period = 256.0F;
    imported.bounds = TerrainBounds{-256.0, -256.0, 512.0, 512.0};
    const cy::Expected<cy::u32, cy::Error> index = stack.add(imported);
    CY_REQUIRE(index.has_value());
    CY_REQUIRE(stack.add_heightmap(index.value(), grid.value(), 1).has_value());
    const cy::Expected<TerrainTile, cy::Error> tile =
        stack.evaluate(test::allocator(), TileCoord{0, 0, 0});
    CY_REQUIRE(tile.has_value());
    cy::u32 wrong = 0;
    for (cy::u32 j = 0; j < kTileVerts; ++j) {
        for (cy::u32 i = 0; i < kTileVerts; ++i) {
            const cy::f32 metres =
                -64.0F + (static_cast<cy::f32>((j * 256) + i) / 65535.0F * 256.0F);
            wrong += (tile.value().stored(i, j) == quantise_height(shape, metres)) ? 0U : 1U;
        }
    }
    CY_CHECK_EQ(wrong, 0U);
    // Halfway between two samples is their mean, and beyond the grid is its edge.
    CY_CHECK_NEAR(grid.value().sample(0.5 / 64.0, 0.0),
                  (grid.value().height(0, 0) + grid.value().height(1, 0)) * 0.5F, 0.0001F);
    CY_CHECK_EQ(grid.value().sample(1.5, -1.0), grid.value().height(64, 0));

    // A different grid is a different tile to a cache, without hashing its samples.
    ModifierStack other(test::allocator(), shape, 5);
    other.set_generator(generator());
    CY_REQUIRE(other.add(imported).has_value());
    CY_REQUIRE(other.add_heightmap(0, grid.value(), 2).has_value());
    CY_CHECK_NE(other.derivation_key(TileCoord{0, 0, 0}), tile.value().derivation_key);
}

CY_TEST_CASE("a heightmap that is not a square of whole tiles is refused") {
    const auto flat = [](cy::u32, cy::u32) { return cy::u16{0}; };
    const auto refused = [](const std::vector<cy::u8>& bytes) {
        return !read_heightmap(cy::Span<const cy::u8>(bytes.data(), bytes.size())).has_value();
    };
    const std::vector<cy::u8> good = test::heightmap_payload(kTileVerts, 1.0F, flat);
    CY_CHECK_FALSE(refused(good));
    CY_CHECK(refused(test::heightmap_payload(kTileVerts + 1, 1.0F, flat)));
    CY_CHECK(refused(test::heightmap_payload((17 * kTileQuads) + 1, 1.0F, flat)));
    CY_CHECK(refused(test::heightmap_payload(kTileVerts, 0.0F, flat)));
    CY_CHECK(refused({good.begin(), good.end() - 1}));
    CY_CHECK(refused({good.begin(), good.begin() + 20}));
    const auto patched = [&good](cy::usize at, cy::u8 value) {
        std::vector<cy::u8> bytes;
        bytes.reserve(good.size());
        for (cy::usize index = 0; index < good.size(); ++index) {
            bytes.push_back(index == at ? value : good[index]);
        }
        return bytes;
    };
    CY_CHECK(refused(patched(8, 129)));  // more samples along z than along x
    CY_CHECK(refused(patched(0, 2)));    // a payload version this build does not read
}

CY_TEST_CASE("a hole modifier cuts the surface, and cooking flattens the stack away") {
    const TileLayout shape = test::layout();
    ModifierStack stack(test::allocator(), shape, 5);
    stack.set_generator(generator());

    Modifier hole;
    hole.kind = ModifierKind::Hole;
    hole.name = "the cave mouth";
    hole.bounds = TerrainBounds{40.0, 40.0, 60.0, 60.0};
    CY_REQUIRE(stack.add(hole).has_value());

    TerrainStore store(test::allocator(), shape);
    CY_REQUIRE(stack.flatten(store, 0, 0, 1, 1, 0).has_value());
    CY_CHECK_EQ(store.tile_count(), 4U);

    const TerrainTile* tile = store.find(TileCoord{0, 0, 0});
    CY_REQUIRE(tile != nullptr);
    // Texel 12 spans [48, 52) in both axes, inside the hole; texel 0 is not.
    CY_CHECK(tile->hole(12, 12));
    CY_CHECK_FALSE(tile->hole(0, 0));

    // The cooked tile carries the derivation key it was produced under — a cook cache and an
    // incremental re-cook key on it — and it carries no stack: `TerrainStore` has no way to name
    // one, which is "the runtime SHALL NOT carry it" made structural rather than asserted.
    CY_CHECK_EQ(tile->derivation_key, stack.derivation_key(TileCoord{0, 0, 0}));
    CY_CHECK_NE(tile->derivation_key, 0U);
}
