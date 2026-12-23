// SPDX-License-Identifier: MIT
// Grass laid over the ground's painted layers, and the plan a view makes of it: `foliage`'s "Grass
// is generated on the GPU" up to the point where a device takes over.

#include <cy/test/test.h>

#include <cy/foliage/grass_cover.h>

#include <cmath>
#include <numbers>

#include "fixtures.h"

namespace test = cy::foliage::test;
using cy::f32;
using cy::f64;
using cy::u32;
using namespace cy::foliage;

namespace {

[[nodiscard]] ClusterBounds region() noexcept {
    ClusterBounds bounds;
    bounds.max_x = 64.0;
    bounds.max_z = 64.0;
    bounds.min_y = -16.0F;
    bounds.max_y = 64.0F;
    return bounds;
}

/// Level, covered ground with one strip across it that `strip` describes.
class StripGround final : public GrassGround {
public:
    enum class Kind : cy::u8 { Road, Hole, Lake, Cliff };
    static constexpr f64 kFrom = 20.0;
    static constexpr f64 kTo = 28.0;

    explicit StripGround(Kind kind) noexcept : kind_(kind) {}

    [[nodiscard]] GrassGroundSample at(f64 x, f64 /*z*/) const noexcept override {
        GrassGroundSample sample{4.0F, 1.0F, true};
        const bool inside = x > kFrom && x < kTo;
        switch (kind_) {
            case Kind::Road:
                sample.cover = inside ? 0.0F : 1.0F;
                break;
            case Kind::Hole:
                sample.surface = !inside;
                break;
            case Kind::Lake:
                sample.height = inside ? -3.0F : 4.0F;
                break;
            case Kind::Cliff:
                // 45 degrees through the strip, level either side of it.
                sample.height = 4.0F + static_cast<f32>(cy::math::clamp(x, kFrom, kTo) - kFrom);
                break;
        }
        return sample;
    }

private:
    Kind kind_;
};

/// Blades standing inside the strip, of every blade the field expands.
struct StripBlades {
    u32 inside = 0;
    u32 total = 0;
    GrassCoverReport report;
};

[[nodiscard]] StripBlades grow(StripGround::Kind kind) noexcept {
    StripBlades grown;
    GrassField field(test::allocator());
    const StripGround ground(kind);
    GrassCoverRules rules;
    rules.water_level = 0.0F;
    const auto report = cover_ground(field, ClusterId{1}, region(), rules, ground);
    CY_REQUIRE(report.has_value());
    grown.report = *report;
    cy::Array<GrassBlade> blades(test::allocator());
    for (u32 index = 0; index < field.size(); ++index) {
        (void)GrassField::expand_patch(field.patch(index), region(), 0.2F, 4096, nullptr, blades);
    }
    for (const GrassBlade& blade : blades) {
        const f64 x = blade.position.x;
        // A patch's corner is stored to the millimetre.
        grown.inside += x > StripGround::kFrom + 0.001 && x < StripGround::kTo - 0.001 ? 1U : 0U;
    }
    grown.total = static_cast<u32>(blades.size());
    return grown;
}

/// A meadow about the origin, and a view from its middle.
[[nodiscard]] cy::Status meadow(GrassField& field) noexcept {
    class Level final : public GrassGround {
    public:
        [[nodiscard]] GrassGroundSample at(f64 /*x*/, f64 /*z*/) const noexcept override {
            return {0.0F, 1.0F, true};
        }
    };
    const auto report = cover_ground(field, ClusterId{1}, region(), GrassCoverRules{}, Level{});
    return report.has_value() ? cy::ok() : cy::make_unexpected(report.error());
}

[[nodiscard]] CullView middle() noexcept {
    CullView view;
    view.eye = cy::world::WorldVec3d{32.0, 1.7, 32.0};
    return view;
}

[[nodiscard]] f64 distance_of(const GrassBlade& blade) noexcept {
    return std::hypot(blade.position.x - 32.0, blade.position.z - 32.0);
}

}  // namespace

CY_TEST_CASE("no blade stands on a road, over a hole, under water or on a cliff") {
    using Kind = StripGround::Kind;
    for (const Kind kind : {Kind::Road, Kind::Hole, Kind::Lake, Kind::Cliff}) {
        const StripBlades grown = grow(kind);
        CY_CHECK_EQ(grown.inside, 0U);
        CY_CHECK_GT(grown.total, 50'000U);
        CY_CHECK_EQ(grown.report.cells, 64U * 64U);
        // Eight metres of strip in sixty-four rows, and the cells its edges clip.
        const u32 refused = grown.report.cells - grown.report.placed;
        CY_CHECK_GE(refused, 8U * 64U);
        CY_CHECK_LE(refused, 10U * 64U);
    }
    CY_CHECK_GT(grow(Kind::Road).report.uncovered, 0U);
    CY_CHECK_GT(grow(Kind::Hole).report.without_surface, 0U);
    CY_CHECK_GT(grow(Kind::Lake).report.under_water, 0U);
    CY_CHECK_GT(grow(Kind::Cliff).report.too_steep, 0U);
}

CY_TEST_CASE("grass follows a terrain's painted layer and its holes") {
    test::TestWorld world;
    CY_REQUIRE(world.build(0, 0, 0, 0).has_value());
    // Layer 3 on the low half in x, and a hole in it.
    constexpr cy::u8 kMeadow = 3;
    const cy::terrain::TerrainTile* built = world.terrain_store.find({0, 0, 0});
    CY_REQUIRE(built != nullptr);
    auto painted =
        cy::terrain::TerrainTile::create(test::allocator(), world.layout, {0, 0, 0}, 0.0F);
    CY_REQUIRE(painted.has_value());
    for (u32 j = 0; j < cy::terrain::kTileVerts; ++j) {
        for (u32 i = 0; i < cy::terrain::kTileVerts; ++i) {
            painted->set_stored(i, j, built->stored(i, j));
        }
    }
    for (u32 j = 0; j < cy::terrain::kTileTexels; ++j) {
        for (u32 i = 0; i < cy::terrain::kTileTexels; ++i) {
            painted->texel(i, j).layer[0] = i * 2U < cy::terrain::kTileTexels ? kMeadow : 1;
            painted->texel(i, j).weight[0] = 255;
        }
    }
    painted->set_hole(4, 4, true);
    painted->refresh_extent(world.layout);
    CY_REQUIRE(world.terrain_store.evict({0, 0, 0}).has_value());
    CY_REQUIRE(
        world.terrain_store.insert(static_cast<cy::terrain::TerrainTile&&>(*painted)).has_value());

    GrassField field(test::allocator());
    const TerrainGrassGround ground(world.query, cy::u64{1} << kMeadow);
    const auto report = cover_ground(field, ClusterId{1}, region(), GrassCoverRules{}, ground);
    CY_REQUIRE(report.has_value());
    CY_CHECK_GT(report->placed, 500U);
    CY_CHECK_GT(report->uncovered, 1500U);
    CY_CHECK_GT(report->without_surface, 0U);
    f64 worst = 0.0;
    for (u32 index = 0; index < field.size(); ++index) {
        const cy::world::WorldVec3d at = field.patch_origin(index);
        const cy::terrain::SurfaceSample sample = world.query.sample(at.x, at.z);
        CY_REQUIRE_EQ(sample.layer, kMeadow);
        worst = std::fmax(worst, std::fabs(static_cast<f64>(field.patch(index).base_height) -
                                           static_cast<f64>(sample.height)));
    }
    CY_CHECK_LT(worst, 0.05);
}

CY_TEST_CASE("a density past what one patch holds is laid as several, none the same") {
    GrassField field(test::allocator());
    const StripGround ground(StripGround::Kind::Road);
    GrassCoverRules rules;
    rules.density = 600;
    const auto report = cover_ground(field, ClusterId{1}, region(), rules, ground);
    CY_REQUIRE(report.has_value());
    CY_CHECK_EQ(report->patches, report->placed * 3U);
    CY_CHECK_EQ(field.size(), report->patches);
    CY_CHECK_EQ(field.patch(0).density, 200);
    CY_CHECK_NE(field.patch(0).seed, field.patch(1).seed);
    CY_CHECK_EQ(field.patch(0).qx, field.patch(1).qx);
    rules.density = GrassCoverRules::kMaxDensity + 1U;
    CY_CHECK_FALSE(cover_ground(field, ClusterId{1}, region(), rules, ground).has_value());
}

CY_TEST_CASE("density falls with distance, and the blades left are wider") {
    GrassField field(test::allocator());
    CY_REQUIRE(meadow(field).has_value());
    GrassBudget budget;
    budget.distance_metres = 28.0F;
    budget.full_density_metres = 6.0F;
    budget.density_scale = 0.5F;
    cy::Array<GrassBlade> blades(test::allocator());
    CY_REQUIRE(field.expand(budget, middle(), nullptr, blades).has_value());

    // Blades a square metre in two rings, and the widest and the last of them.
    const auto ring = [&blades](f64 from, f64 to, f32& width) noexcept {
        u32 count = 0;
        width = 0.0F;
        for (const GrassBlade& blade : blades) {
            const f64 distance = distance_of(blade);
            if (distance >= from && distance < to) {
                ++count;
                width = std::fmax(width, blade.width_scale);
            }
        }
        return static_cast<f64>(count) / (std::numbers::pi * ((to * to) - (from * from)));
    };
    f32 near_width = 0.0F;
    f32 far_width = 0.0F;
    const f64 near = ring(0.0, 5.0, near_width);
    const f64 far = ring(18.0, 20.0, far_width);
    CY_CHECK_GT(near, 70.0);
    CY_CHECK_EQ(near_width, 1.0F);
    CY_CHECK_LT(far, near * 0.35);
    CY_CHECK_GT(far, near * 0.08);
    CY_CHECK_GT(far_width, 1.5F);
    for (const GrassBlade& blade : blades) {
        CY_REQUIRE(distance_of(blade) <= 28.0);
    }

    // No blade pops: just before it goes, a blade has already shrunk to nothing.
    f32 before = 1.0F;
    for (u32 centimetre = 0; centimetre <= 2800; ++centimetre) {
        const f32 distance = static_cast<f32>(centimetre) * 0.01F;
        const f32 height = grass_presence(budget, 0.6F, distance).height_scale;
        CY_REQUIRE(before - height < 0.03F);
        before = height;
    }
    CY_CHECK_EQ(before, 0.0F);
}

CY_TEST_CASE("a camera down in the grass sees over the blades beside it") {
    // REGRESSION. An eye 40 cm up in grass as tall saw a few blades a metre wide across the view.
    for (u32 centimetre = 0; centimetre <= 75; ++centimetre) {
        const f32 distance = static_cast<f32>(centimetre) * 0.01F;
        CY_REQUIRE(grass_height_by_eye(0.45F, 0.40F, distance) < 0.30F);
        CY_REQUIRE(grass_height_by_eye(0.45F, -0.2F, distance) < 0.05F);
    }
    // It is only ever shorter, never gone, and grows back without a step.
    f32 before = grass_height_by_eye(0.45F, 0.40F, 0.0F);
    for (u32 centimetre = 1; centimetre <= 400; ++centimetre) {
        const f32 height = grass_height_by_eye(0.45F, 0.40F, static_cast<f32>(centimetre) * 0.01F);
        CY_REQUIRE(height > 0.0F);
        CY_REQUIRE(height >= before);
        CY_REQUIRE(height - before < 0.01F);
        before = height;
    }
    CY_CHECK_EQ(before, 0.45F);
    // An eye that already sees over the grass changes nothing.
    CY_CHECK_EQ(grass_height_by_eye(0.45F, 1.6F, 0.1F), 0.45F);
}

CY_TEST_CASE("the plan is nearest first and never passes the ceiling") {
    GrassField field(test::allocator());
    CY_REQUIRE(meadow(field).has_value());
    GrassBudget budget;
    budget.distance_metres = 30.0F;
    budget.max_blades = 20'000;
    cy::Array<GrassPlanEntry> plan(test::allocator());
    const auto report = field.plan(budget, middle(), plan);
    CY_REQUIRE(report.has_value());
    CY_CHECK_LE(report->blades_expanded, 20'000U);
    CY_CHECK_GT(report->blades_expanded, 15'000U);
    CY_CHECK_GT(report->patches_over_budget, 0U);
    cy::u64 total = 0;
    f64 last = 0.0;
    for (const GrassPlanEntry& entry : plan) {
        const cy::world::WorldVec3d at = field.patch_origin(entry.patch);
        const f64 distance = std::hypot(at.x + 0.5 - 32.0, at.z + 0.5 - 32.0);
        // To a ring of the ordering, and the millimetre a corner is stored to.
        CY_REQUIRE(distance > last - 0.02);
        last = distance;
        total += entry.blades;
    }
    CY_CHECK_EQ(total, report->blades_expanded);

    // With room for all, the plan reaches the whole distance.
    budget.max_blades = 10'000'000;
    plan.clear();
    CY_REQUIRE(field.plan(budget, middle(), plan).has_value());
    CY_REQUIRE_FALSE(plan.empty());
    const cy::world::WorldVec3d edge = field.patch_origin(plan[plan.size() - 1].patch);
    CY_CHECK_GT(std::hypot(edge.x + 0.5 - 32.0, edge.z + 0.5 - 32.0), 29.0);
}
