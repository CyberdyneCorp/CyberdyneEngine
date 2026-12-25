// SPDX-License-Identifier: MIT
// `update_region()` against `evaluate_region()`: whatever an author does to a stack, bringing the
// last region up to date gives the bytes a whole evaluation gives, and a local edit evaluates only
// the tiles it reaches.
//
// The edits are random and the comparison is exact. A list of chosen cases would test the reaches
// its author thought of; what goes wrong here is a dependency nobody thought of, such as a smooth
// widening another modifier's halo or a disabled noise renumbering the one above it.

#include <cy/test/test.h>

#include <cy/terrain/region.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>
#include <vector>

#include "fixtures.h"

namespace test = cy::terrain::test;
using namespace cy::terrain;

namespace {

constexpr cy::u32 kTiles = 3;
constexpr cy::f64 kExtent = 192.0;  // one metre between samples

[[nodiscard]] RegionDescription region() noexcept {
    RegionDescription value;
    value.terrain = 7;
    value.tiles = kTiles;
    value.extent = static_cast<cy::f32>(kExtent);
    return value;
}

/// SplitMix64: the same edits on every host.
class Dice {
public:
    explicit Dice(cy::u64 seed) noexcept : state_(seed) {}

    [[nodiscard]] cy::u32 below(cy::u32 bound) noexcept {
        state_ += 0x9E3779B97F4A7C15ULL;
        cy::u64 mixed = state_;
        mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9ULL;
        mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBULL;
        return static_cast<cy::u32>((mixed ^ (mixed >> 31U)) % bound);
    }
    [[nodiscard]] cy::f64 between(cy::f64 low, cy::f64 high) noexcept {
        return low + ((high - low) * (static_cast<cy::f64>(below(10001)) / 10000.0));
    }
    [[nodiscard]] cy::f32 between_f32(cy::f64 low, cy::f64 high) noexcept {
        return static_cast<cy::f32>(between(low, high));
    }

private:
    cy::u64 state_;
};

/// One modifier with the points it owns, so that a stack can be built again after every edit.
struct Authored {
    Modifier modifier;
    std::vector<BrushPoint> dabs;
    std::vector<TerrainPoint> points;
    std::vector<RoadPoint> road;
    std::vector<cy::f32> stamp;  // two samples along each edge
};

[[nodiscard]] TerrainBounds around(cy::f64 x, cy::f64 z, cy::f64 reach) noexcept {
    return TerrainBounds{x - reach, z - reach, x + reach, z + reach};
}

[[nodiscard]] TerrainBounds everywhere() noexcept {
    return TerrainBounds{-kExtent, -kExtent, 2.0 * kExtent, 2.0 * kExtent};
}

[[nodiscard]] BrushPoint dab_near(Dice& dice, const BrushPoint& from) noexcept {
    return BrushPoint{std::clamp(from.x + dice.between(-9.0, 9.0), 0.0, kExtent),
                      std::clamp(from.z + dice.between(-9.0, 9.0), 0.0, kExtent),
                      dice.between_f32(0.2, 1.0)};
}

[[nodiscard]] BrushPoint dab_anywhere(Dice& dice) noexcept {
    // Two thirds of them on a line two tiles share, where a reach that is short by one shows.
    const auto along = [&] {
        return dice.below(3) == 0 ? 64.0 * dice.between(0.0, 3.0) : 64.0 * dice.below(kTiles + 1);
    };
    return BrushPoint{along(), dice.between(0.0, kExtent), 1.0F};
}

[[nodiscard]] Authored brush(Dice& dice, BrushOp op) {
    Authored out;
    out.modifier.kind = ModifierKind::Brush;
    out.modifier.brush = op;
    out.modifier.radius = dice.between_f32(1.0, 14.0);
    out.modifier.amplitude = dice.between_f32(0.1, 1.0);
    out.modifier.falloff = dice.between_f32(0.0, 1.0);
    out.modifier.layer = static_cast<cy::u8>(1 + dice.below(5));
    out.modifier.height = dice.between_f32(-20.0, 40.0);
    out.modifier.iterations = 1 + dice.below(8);
    out.dabs.push_back(dab_anywhere(dice));
    for (cy::u32 more = dice.below(5); more > 0; --more) {
        out.dabs.push_back(dab_near(dice, out.dabs.back()));
    }
    return out;
}

[[nodiscard]] Authored corridor(Dice& dice, ModifierKind kind) {
    Authored out;
    out.modifier.kind = kind;
    out.modifier.period = dice.between_f32(3.0, 16.0);
    // Sometimes narrower than the corridor's own width, which still writes its material.
    out.modifier.radius = out.modifier.period * dice.between_f32(0.0, 0.5);
    out.modifier.height = dice.between_f32(-6.0, 6.0);
    out.modifier.layer = 3;
    TerrainBounds bounds{kExtent, kExtent, 0.0, 0.0};
    for (cy::u32 count = 2 + dice.below(2); count > 0; --count) {
        const TerrainPoint at{dice.between(0.0, kExtent), dice.between(0.0, kExtent)};
        bounds = TerrainBounds{std::min(bounds.min_x, at.x), std::min(bounds.min_z, at.z),
                               std::max(bounds.max_x, at.x), std::max(bounds.max_z, at.z)};
        out.points.push_back(at);
    }
    out.modifier.bounds = bounds;
    return out;
}

[[nodiscard]] Authored roadbed(cy::f32 width, cy::f32 shoulder, std::vector<RoadPoint> road) {
    Authored out;
    out.modifier.kind = ModifierKind::RoadSpline;
    out.modifier.profile = RoadProfile::Roadbed;
    out.modifier.period = width;
    out.modifier.shoulder = shoulder;
    out.modifier.layer = 4;
    out.road = std::move(road);
    return out;
}

[[nodiscard]] Authored winding_road(Dice& dice) {
    std::vector<RoadPoint> road;
    for (cy::u32 count = 2 + dice.below(5); count > 0; --count) {
        road.push_back(
            {dice.between(0.0, kExtent), dice.between(0.0, kExtent), dice.between_f32(-6.0, 24.0)});
    }
    return roadbed(dice.between_f32(2.0, 12.0), dice.between_f32(0.0, 10.0), std::move(road));
}

/// A modifier of a kind that reaches part of the region.
[[nodiscard]] Authored local(Dice& dice) {
    const cy::u32 kind = dice.below(12);
    if (kind < 6) {
        return brush(dice, static_cast<BrushOp>(kind));
    }
    if (kind == 6) {
        return corridor(dice, ModifierKind::RoadSpline);
    }
    if (kind == 7) {
        return corridor(dice, ModifierKind::RiverCarve);
    }
    if (kind == 11) {
        return winding_road(dice);
    }
    Authored out;
    out.modifier.bounds =
        around(dice.between(0.0, kExtent), dice.between(0.0, kExtent), dice.between(1.0, 24.0));
    out.modifier.amplitude = dice.between_f32(-8.0, 8.0);
    out.modifier.height = dice.between_f32(-8.0, 8.0);
    out.modifier.kind = ModifierKind::Crater;
    if (kind == 9) {
        out.modifier.kind = dice.below(2) == 0 ? ModifierKind::Hole : ModifierKind::Flatten;
    }
    if (kind == 10) {
        out.modifier.kind = ModifierKind::Sculpt;
        out.stamp = {1.0F, 0.5F, -0.5F, 0.25F};
    }
    return out;
}

/// A modifier every tile reads.
[[nodiscard]] Authored global(Dice& dice) {
    Authored out;
    out.modifier.bounds = everywhere();
    if (dice.below(3) == 0) {
        out.modifier.kind = ModifierKind::Erosion;
        out.modifier.amplitude = dice.between_f32(0.1, 1.0);
        out.modifier.iterations = 1 + dice.below(6);
        return out;
    }
    out.modifier.kind = ModifierKind::Noise;
    out.modifier.amplitude = dice.between_f32(0.5, 6.0);
    out.modifier.period = dice.between_f32(8.0, 48.0);
    out.modifier.iterations = 1 + dice.below(2);
    // Half of them keyed by their place in the stack, which any edit beneath them changes.
    out.modifier.seed = cy::u64{11} * dice.below(2);
    return out;
}

using Document = std::vector<Authored>;

/// Another value for one of a modifier's numbers, or for one of its points.
void change_a_number(Dice& dice, Authored& authored) {
    Modifier& modifier = authored.modifier;
    const cy::u32 which = dice.below(8);
    if (which == 0) {
        modifier.radius *= 0.75F;
    } else if (which == 1) {
        modifier.height += 3.0F;
    } else if (which == 2) {
        modifier.layer = static_cast<cy::u8>(1 + (modifier.layer % 5));
    } else if (which == 3) {
        modifier.falloff = 1.0F - modifier.falloff;
    } else if (which == 4) {
        modifier.iterations = 1 + (modifier.iterations % 8);
    } else if (which == 5 && !authored.dabs.empty()) {
        authored.dabs[dice.below(static_cast<cy::u32>(authored.dabs.size()))].pressure *= 0.5F;
    } else if (which == 6 && !authored.dabs.empty()) {
        authored.dabs.front() = dab_near(dice, authored.dabs.front());
    } else {
        modifier.amplitude *= 0.5F;
    }
    if (!authored.road.empty()) {
        RoadPoint& moved = authored.road[dice.below(static_cast<cy::u32>(authored.road.size()))];
        moved.x = std::clamp(moved.x + dice.between(-20.0, 20.0), 0.0, kExtent);
        moved.height += 2.0F;
    }
}

/// One thing an author does. The last two are a stroke being drawn and being abandoned.
void edit(Dice& dice, Document& document) {
    const auto count = static_cast<cy::u32>(document.size());
    const cy::u32 what = dice.below(12);
    if (count == 0 || what < 4) {
        document.push_back(local(dice));
        return;
    }
    const auto at = document.begin() + static_cast<std::ptrdiff_t>(dice.below(count));
    if (what == 4) {
        document.insert(at, dice.below(2) == 0 ? global(dice) : local(dice));
    } else if (what == 5) {
        document.erase(at);
    } else if (what == 6) {
        at->modifier.enabled = !at->modifier.enabled;
    } else if (what == 7) {
        std::iter_swap(at, document.begin() + static_cast<std::ptrdiff_t>(dice.below(count)));
    } else if (what == 8) {
        change_a_number(dice, *at);
    } else if (what < 11 && !document.back().dabs.empty()) {
        document.back().dabs.push_back(dab_near(dice, document.back().dabs.back()));
    } else {
        document.pop_back();
    }
}

void build(ModifierStack& stack, const Document& document) {
    TerrainGenerator flat;
    flat.octaves = 0;
    flat.base_height = 10.0F;
    stack.set_generator(flat);
    for (const Authored& each : document) {
        const cy::Expected<cy::u32, cy::Error> index = stack.add(each.modifier);
        CY_REQUIRE(index.has_value());
        if (!each.dabs.empty()) {
            CY_REQUIRE(stack.add_brush(index.value(), {each.dabs.data(), each.dabs.size()}));
        }
        if (!each.points.empty()) {
            CY_REQUIRE(stack.add_spline(index.value(), {each.points.data(), each.points.size()}));
        }
        if (!each.road.empty()) {
            cy::Array<RoadPoint> curve(test::allocator());
            CY_REQUIRE(smooth_road({each.road.data(), each.road.size()}, 2.0F, curve));
            CY_REQUIRE(stack.add_road(index.value(), curve.span()));
        }
        if (!each.stamp.empty()) {
            CY_REQUIRE(stack.add_sculpt(index.value(), 2, {each.stamp.data(), each.stamp.size()}));
        }
    }
}

template <typename T>
[[nodiscard]] bool same_bytes(const cy::Array<T>& a, const cy::Array<T>& b) noexcept {
    // An empty array has no address, and memcmp may not be given a null one even for no bytes.
    return a.size() == b.size() &&
           (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0);
}

void check_same(const RegionSnapshot& updated, const RegionSnapshot& whole) {
    CY_CHECK_EQ(updated.edge, whole.edge);
    CY_CHECK(same_bytes(updated.heights, whole.heights));
    CY_CHECK(same_bytes(updated.texels, whole.texels));
    CY_CHECK(same_bytes(updated.holes, whole.holes));
    CY_CHECK(same_bytes(updated.positions, whole.positions));
    CY_CHECK(same_bytes(updated.normals, whole.normals));
    CY_CHECK(same_bytes(updated.indices, whole.indices));
    CY_CHECK_EQ(updated.rendered_triangles, whole.rendered_triangles);
    CY_CHECK_EQ(updated.rendered_hole_quads, whole.rendered_hole_quads);
    CY_CHECK_EQ(updated.collision_holes, whole.collision_holes);
    CY_REQUIRE_EQ(updated.tiles.size(), whole.tiles.size());
    for (cy::usize slot = 0; slot < whole.tiles.size(); ++slot) {
        const RegionTile& a = updated.tiles[slot];
        const RegionTile& b = whole.tiles[slot];
        CY_CHECK(a.first_index == b.first_index);
        CY_CHECK(a.index_count == b.index_count);
        CY_CHECK(a.low == b.low);
        CY_CHECK(a.high == b.high);
    }
}

/// Tiles the snapshot's last update made.
[[nodiscard]] cy::u32 remade(const RegionSnapshot& snapshot) noexcept {
    return static_cast<cy::u32>(std::ranges::count_if(
        snapshot.tiles.span(),
        [&](const RegionTile& tile) { return tile.revision == snapshot.revision; }));
}

[[nodiscard]] cy::u32 update(RegionSnapshot& snapshot, const Document& document) {
    ModifierStack stack(test::allocator(), region_layout(region()), 0x29);
    build(stack, document);
    CY_REQUIRE(update_region(test::allocator(), stack, region(), snapshot).has_value());
    return remade(snapshot);
}

[[nodiscard]] RegionSnapshot evaluate(const Document& document) {
    ModifierStack stack(test::allocator(), region_layout(region()), 0x29);
    build(stack, document);
    cy::Expected<RegionSnapshot, cy::Error> whole =
        evaluate_region(test::allocator(), stack, region());
    CY_REQUIRE(whole.has_value());
    return std::move(whole.value());
}

[[nodiscard]] Authored stroke(BrushOp op, std::vector<BrushPoint> dabs, cy::f32 radius) {
    Dice dice(1);
    Authored out = brush(dice, op);
    out.modifier.radius = radius;
    out.modifier.iterations = kBrushSmoothPasses;
    out.dabs = std::move(dabs);
    return out;
}

/// Random edits from one seed, every one compared.
void random_edits(cy::u64 seed) {
    constexpr cy::u32 kEdits = 25;
    Dice dice(seed);
    Document document;
    RegionSnapshot snapshot(test::allocator());
    (void)update(snapshot, document);
    cy::u32 made = 0;
    for (cy::u32 step = 0; step < kEdits; ++step) {
        edit(dice, document);
        CY_TEST_INFO(seed << ": edit " << step);
        made += update(snapshot, document);
        check_same(snapshot, evaluate(document));
    }
    // It is an update and not an evaluation by another name.
    CY_CHECK_LT(made, kEdits * kTiles * kTiles * 3 / 4);
}

}  // namespace

CY_TEST_CASE("an updated region is a whole evaluation's bytes: random edits, first seed") {
    random_edits(1);
}

CY_TEST_CASE("an updated region is a whole evaluation's bytes: random edits, second seed") {
    random_edits(2);
}

CY_TEST_CASE("an updated region is a whole evaluation's bytes: random edits, third seed") {
    random_edits(3);
}

CY_TEST_CASE("an updated region is a whole evaluation's bytes: random edits, fourth seed") {
    random_edits(4);
}

CY_TEST_CASE("an updated region is a whole evaluation's bytes: random edits, fifth seed") {
    random_edits(5);
}

CY_TEST_CASE("an updated region is a whole evaluation's bytes: random edits, sixth seed") {
    random_edits(6);
}

CY_TEST_CASE("a dab evaluates the tiles it reaches, and a drawn stroke those of its new dabs") {
    RegionSnapshot snapshot(test::allocator());
    Document document;
    CY_CHECK_EQ(update(snapshot, document), 9U);
    CY_CHECK_EQ(update(snapshot, document), 0U);

    document.push_back(stroke(BrushOp::Raise, {{32.0, 32.0, 1.0F}}, 8.0F));
    CY_CHECK_EQ(update(snapshot, document), 1U);
    // Across two tiles' shared line, then on to a third: the first is not evaluated again.
    document.back().dabs.push_back({62.0, 32.0, 1.0F});
    CY_CHECK_EQ(update(snapshot, document), 2U);
    document.back().dabs.push_back({150.0, 32.0, 1.0F});
    CY_CHECK_EQ(update(snapshot, document), 1U);

    // Recorded, undone and redone.
    const Document drawn = document;
    CY_CHECK_EQ(update(snapshot, document), 0U);
    document.clear();
    CY_CHECK_EQ(update(snapshot, document), 3U);
    CY_CHECK_EQ(update(snapshot, drawn), 3U);
    check_same(snapshot, evaluate(drawn));
}

// A road is as long as the terrain, and dragging one of its points is a gesture like a dab: it
// costs the tiles beside that point and not the road's.
CY_TEST_CASE("moving a road's point evaluates the tiles that part of the road reaches") {
    std::vector<RoadPoint> line;
    line.reserve(10);
    for (cy::u32 at = 0; at < 10; ++at) {
        line.push_back({8.0 + (19.0 * at), 32.0, 12.0F});
    }
    Document document{roadbed(4.0F, 3.0F, line)};
    RegionSnapshot snapshot(test::allocator());
    (void)update(snapshot, document);
    // The curve bends from two points before the one that moved, so the first tile is all it is in.
    document.back().road[0].z = 24.0;
    CY_CHECK_EQ(update(snapshot, document), 1U);
    check_same(snapshot, evaluate(document));
    // The road's box now covers the rows below, and none of the road is in them.
    document.back().road[9].z = 180.0;
    CY_CHECK_LE(update(snapshot, document), 3U);
    check_same(snapshot, evaluate(document));

    // An older road keeps to its neighbourhood as well.
    Authored crown;
    crown.modifier.kind = ModifierKind::RoadSpline;
    crown.modifier.period = 6.0F;
    crown.modifier.radius = 3.0F;
    crown.modifier.height = 14.0F;
    crown.modifier.bounds = TerrainBounds{8.0, 30.0, 180.0, 40.0};
    crown.points = {{8.0, 32.0}, {40.0, 32.0}, {80.0, 32.0}, {180.0, 32.0}};
    (void)update(snapshot, {crown});
    crown.points[0].z = 40.0;
    CY_CHECK_EQ(update(snapshot, {crown}), 1U);
    check_same(snapshot, evaluate({crown}));
}

// The random edits cannot be trusted to change each number while it matters, so each is changed
// here alone. A number missing from a tile's key leaves the tile as it was.
CY_TEST_CASE("changing any one number of a modifier changes the ground it makes") {
    const auto check = [](const char* what, const Document& before, const auto& change) {
        CY_TEST_INFO(what);
        RegionSnapshot snapshot(test::allocator());
        (void)update(snapshot, before);
        Document after = before;
        change(after.back());
        const RegionSnapshot whole = evaluate(after);
        // The change is one the ground shows, or the comparison below would prove nothing.
        const bool unmoved = same_bytes(snapshot.heights, whole.heights) &&
                             same_bytes(snapshot.texels, whole.texels);
        CY_CHECK_FALSE(unmoved);
        (void)update(snapshot, after);
        check_same(snapshot, whole);
    };
    const auto one = [](BrushOp op) {
        Authored out = stroke(op, {{60.0, 90.0, 1.0F}, {70.0, 96.0, 0.8F}}, 9.0F);
        out.modifier.amplitude = 0.7F;
        out.modifier.falloff = 0.5F;
        out.modifier.height = 14.0F;
        out.modifier.layer = 2;
        return out;
    };
    const Document raise{one(BrushOp::Raise)};
    check("operation", raise, [](Authored& a) { a.modifier.brush = BrushOp::Lower; });
    check("strength", raise, [](Authored& a) { a.modifier.amplitude = 0.6F; });
    check("radius", raise, [](Authored& a) { a.modifier.radius = 8.0F; });
    check("falloff", raise, [](Authored& a) { a.modifier.falloff = 0.9F; });
    check("pressure", raise, [](Authored& a) { a.dabs[0].pressure = 0.5F; });
    check("dab", raise, [](Authored& a) { a.dabs[0].x = 58.0; });
    check("layer", {one(BrushOp::Paint)}, [](Authored& a) { a.modifier.layer = 3; });
    check("level", {one(BrushOp::Flatten)}, [](Authored& a) { a.modifier.height = 20.0F; });
    check("passes", {one(BrushOp::Raise), one(BrushOp::Smooth)},
          [](Authored& a) { a.modifier.iterations = 1; });

    Authored road;
    road.modifier.kind = ModifierKind::RoadSpline;
    road.modifier.period = 12.0F;
    road.modifier.height = 16.0F;
    road.modifier.layer = 3;
    road.modifier.bounds = TerrainBounds{20.0, 30.0, 150.0, 40.0};
    road.points = {{20.0, 30.0}, {150.0, 40.0}};
    check("road level", {road}, [](Authored& a) { a.modifier.height = 12.0F; });
    check("road width", {road}, [](Authored& a) { a.modifier.period = 20.0F; });
    check("road layer", {road}, [](Authored& a) { a.modifier.layer = 4; });
    check("road point", {road}, [](Authored& a) { a.points[1].z = 34.0; });

    const Document bed{roadbed(6.0F, 5.0F, {{20.0, 30.0, 14.0F}, {90.0, 60.0, 18.0F}})};
    check("roadbed width", bed, [](Authored& a) { a.modifier.period = 8.0F; });
    check("roadbed shoulder", bed, [](Authored& a) { a.modifier.shoulder = 9.0F; });
    check("roadbed layer", bed, [](Authored& a) { a.modifier.layer = 2; });
    check("roadbed point", bed, [](Authored& a) { a.road[0].x = 24.0; });
    check("roadbed height", bed, [](Authored& a) { a.road[1].height = 15.0F; });

    Authored stamp;
    stamp.modifier.kind = ModifierKind::Sculpt;
    stamp.modifier.amplitude = 6.0F;
    stamp.modifier.bounds = around(64.0, 64.0, 12.0);
    stamp.stamp = {1.0F, 0.5F, -0.5F, 0.25F};
    check("stamp", {stamp}, [](Authored& a) { a.stamp[2] = 0.5F; });
    check("stamp bounds", {stamp}, [](Authored& a) { a.modifier.bounds.max_x += 6.0; });

    Authored noise;
    noise.modifier.kind = ModifierKind::Noise;
    noise.modifier.bounds = everywhere();
    noise.modifier.amplitude = 4.0F;
    noise.modifier.period = 24.0F;
    noise.modifier.seed = 5;
    check("noise seed", {noise}, [](Authored& a) { a.modifier.seed = 6; });
    check("noise period", {noise}, [](Authored& a) { a.modifier.period = 30.0F; });
    check("noise octaves", {noise}, [](Authored& a) { a.modifier.iterations = 2; });
}

// Noise without a seed is drawn from its place in the stack, which a modifier beneath it moves even
// when that modifier is nowhere near.
CY_TEST_CASE("unseeded noise is drawn again when something beneath it moves it") {
    Authored noise;
    noise.modifier.kind = ModifierKind::Noise;
    noise.modifier.bounds = everywhere();
    noise.modifier.amplitude = 4.0F;
    noise.modifier.period = 24.0F;
    RegionSnapshot snapshot(test::allocator());
    (void)update(snapshot, {noise});
    const Document moved{stroke(BrushOp::Raise, {{32.0, 32.0, 1.0F}}, 4.0F), noise};
    CY_CHECK_EQ(update(snapshot, moved), 9U);
    check_same(snapshot, evaluate(moved));
}

// The raise is wholly inside the second tile, and the smooth above it carries it over the line.
CY_TEST_CASE("a smooth carries a neighbour's change into the tile beside it") {
    Document document{stroke(BrushOp::Raise, {{68.0, 32.0, 1.0F}}, 3.5F),
                      stroke(BrushOp::Smooth, {{62.0, 32.0, 1.0F}}, 12.0F)};
    document.front().modifier.amplitude = 1.0F;
    document.back().modifier.amplitude = 1.0F;
    RegionSnapshot snapshot(test::allocator());
    (void)update(snapshot, document);
    const cy::u16 before = snapshot.heights[(32U * snapshot.edge) + 63U];
    document.front().modifier.amplitude = 0.3F;
    const RegionSnapshot whole = evaluate(document);
    CY_CHECK_NE(whole.heights[(32U * whole.edge) + 63U], before);
    (void)update(snapshot, document);
    check_same(snapshot, whole);
}

// The corridor's height stops at its declared radius of zero, and its material does not.
CY_TEST_CASE("a corridor writes its material into a tile only its width reaches") {
    Authored road;
    road.modifier.kind = ModifierKind::RoadSpline;
    road.modifier.period = 16.0F;
    road.modifier.height = 12.0F;
    road.modifier.layer = 3;
    road.modifier.bounds = TerrainBounds{70.0, 10.0, 70.0, 50.0};
    road.points = {{70.0, 10.0}, {70.0, 50.0}};
    const RegionSnapshot whole = evaluate({road});
    CY_CHECK_EQ(static_cast<cy::u32>(whole.texels[(30U * (whole.edge - 1U)) + 63U].layer[0]), 3U);
}

CY_TEST_CASE("a modifier that covers the terrain, or its order, evaluates every tile") {
    Dice dice(5);
    RegionSnapshot snapshot(test::allocator());
    Authored erosion = global(dice);
    erosion.modifier.kind = ModifierKind::Erosion;
    erosion.modifier.amplitude = 0.5F;
    erosion.modifier.iterations = 4;
    Authored noise = erosion;
    noise.modifier.kind = ModifierKind::Noise;
    noise.modifier.amplitude = 5.0F;
    noise.modifier.seed = 3;
    Document document{noise};
    CY_CHECK_EQ(update(snapshot, document), 9U);
    document.push_back(erosion);
    CY_CHECK_EQ(update(snapshot, document), 9U);
    std::swap(document[0], document[1]);
    CY_CHECK_EQ(update(snapshot, document), 9U);
    check_same(snapshot, evaluate(document));
}

CY_TEST_CASE("only a changed hole changes a region's triangles, and only paint its texels") {
    RegionSnapshot snapshot(test::allocator());
    Document document;
    (void)update(snapshot, document);
    const cy::u64 whole = snapshot.index_revision;
    CY_CHECK_EQ(whole, snapshot.revision);
    document.push_back(stroke(BrushOp::Raise, {{32.0, 32.0, 1.0F}}, 8.0F));
    (void)update(snapshot, document);
    CY_CHECK_EQ(snapshot.index_revision, whole);
    // Nor does it change the material, which a dab of paint does.
    CY_CHECK_EQ(snapshot.texel_revision, whole);
    document.push_back(stroke(BrushOp::Paint, {{32.0, 32.0, 1.0F}}, 8.0F));
    (void)update(snapshot, document);
    CY_CHECK_EQ(snapshot.index_revision, whole);
    CY_CHECK_EQ(snapshot.texel_revision, snapshot.revision);
    // Larger than the region: it is cut away entirely, and there are no triangles left to keep.
    document.push_back(stroke(BrushOp::Hole, {{96.0, 96.0, 1.0F}}, 400.0F));
    document.back().modifier.falloff = 0.0F;
    (void)update(snapshot, document);
    CY_CHECK_EQ(snapshot.index_revision, snapshot.revision);
    CY_CHECK_EQ(snapshot.indices.size(), 0U);
    check_same(snapshot, evaluate(document));
    document.pop_back();
    (void)update(snapshot, document);
    check_same(snapshot, evaluate(document));
}

CY_TEST_CASE("a region of another size replaces the one held, and a refused one leaves it") {
    RegionSnapshot snapshot(test::allocator());
    (void)update(snapshot, {});
    const cy::u64 revision = snapshot.revision;
    RegionDescription smaller = region();
    smaller.tiles = 2;
    ModifierStack stack(test::allocator(), region_layout(smaller), 0x29);
    CY_REQUIRE(update_region(test::allocator(), stack, smaller, snapshot).has_value());
    CY_CHECK_EQ(snapshot.edge, 129U);
    CY_CHECK_GT(snapshot.revision, revision);
    CY_CHECK_EQ(remade(snapshot), 4U);
    smaller.tiles = 0;
    CY_CHECK_FALSE(update_region(test::allocator(), stack, smaller, snapshot).has_value());
    CY_CHECK_EQ(snapshot.edge, 129U);
}

// `evaluate()` weighs a tile only against the dabs near it, so its answer is held to the brush's
// weight over the whole stroke.
CY_TEST_CASE("a long stroke raises each tile by its strongest dab, near the tile or not") {
    std::vector<BrushPoint> dabs;
    for (cy::u32 step = 0; step <= 48; ++step) {
        dabs.push_back({4.0 * step, 60.0 + (step % 3), 1.0F});
    }
    const Document document{stroke(BrushOp::Raise, dabs, 9.0F)};
    ModifierStack stack(test::allocator(), region_layout(region()), 0x29);
    build(stack, document);
    const Modifier& modifier = stack.modifiers()[0];
    const RegionSnapshot whole = evaluate(document);
    const TileLayout layout = region_layout(region());
    cy::u32 wrong = 0;
    for (cy::u32 z = 0; z < whole.edge; ++z) {
        for (cy::u32 x = 0; x < whole.edge; ++x) {
            const cy::f32 weight = modifier.amplitude * stack.brush_weight(modifier, x, z);
            const cy::u16 expected = quantise_height(layout, 10.0F + (kBrushReliefMetres * weight));
            wrong +=
                whole.heights[(static_cast<cy::usize>(z) * whole.edge) + x] != expected ? 1U : 0U;
        }
    }
    CY_CHECK_EQ(wrong, 0U);
}
