// SPDX-License-Identifier: MIT
// The road an author draws: the curve through its points, the level bed and the shoulders it cuts,
// and the worn edge of its surface.

#include <cy/test/test.h>

#include <cy/terrain/region.h>
#include <cy/terrain/road.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "fixtures.h"

namespace test = cy::terrain::test;
using namespace cy::terrain;

namespace {

[[nodiscard]] std::vector<RoadPoint> curve_of(const std::vector<RoadPoint>& controls,
                                              cy::f32 step = 1.0F) {
    cy::Array<RoadPoint> out(test::allocator());
    CY_REQUIRE(smooth_road({controls.data(), controls.size()}, step, out));
    return {out.begin(), out.end()};
}

/// A 128 m region with a sample a metre.
struct Ground {
    RegionDescription region;
    cy::f32 base = 10.0F;

    [[nodiscard]] RegionSnapshot with(const Modifier& modifier,
                                      const std::vector<RoadPoint>& line) const {
        ModifierStack stack(test::allocator(), region_layout(region), 0x29);
        TerrainGenerator flat;
        flat.octaves = 0;
        flat.base_height = base;
        stack.set_generator(flat);
        const cy::Expected<cy::u32, cy::Error> index = stack.add(modifier);
        CY_REQUIRE(index.has_value());
        const std::vector<RoadPoint> curve = curve_of(line, 2.0F);
        CY_REQUIRE(stack.add_road(index.value(), {curve.data(), curve.size()}));
        cy::Expected<RegionSnapshot, cy::Error> whole =
            evaluate_region(test::allocator(), stack, region);
        CY_REQUIRE(whole.has_value());
        return std::move(whole.value());
    }
    [[nodiscard]] cy::f32 height(const RegionSnapshot& snapshot, cy::u32 x, cy::u32 z) const {
        return dequantise_height(region_layout(region),
                                 snapshot.heights[(static_cast<cy::usize>(z) * snapshot.edge) + x]);
    }
};

[[nodiscard]] Modifier bed(cy::f32 width, cy::f32 shoulder) {
    Modifier out;
    out.kind = ModifierKind::RoadSpline;
    out.profile = RoadProfile::Roadbed;
    out.period = width;
    out.shoulder = shoulder;
    out.layer = 3;
    return out;
}

/// How much of a texel is the road's, zero to 255.
[[nodiscard]] cy::u32 surfaced(const RegionSnapshot& snapshot, cy::u32 x, cy::u32 z) {
    const MaterialTexel& texel =
        snapshot.texels[(static_cast<cy::usize>(z) * (snapshot.edge - 1)) + x];
    cy::u32 total = 0;
    for (cy::u32 slot = 0; slot < kMaxTexelLayers; ++slot) {
        total += texel.layer[slot] == 3 ? texel.weight[slot] : 0U;
    }
    return total;
}

}  // namespace

CY_TEST_CASE("a road's curve passes through its points and bends between them") {
    const std::vector<RoadPoint> controls{
        {0.0, 0.0, 1.0F}, {40.0, 0.0, 2.0F}, {40.0, 40.0, 5.0F}, {90.0, 60.0, 5.0F}};
    const std::vector<RoadPoint> curve = curve_of(controls);
    for (const RoadPoint& at : controls) {
        CY_CHECK(std::ranges::any_of(curve, [&](const RoadPoint& on) {
            return on.x == at.x && on.z == at.z && on.height == at.height;
        }));
    }
    // No corner is sharper than a road can turn: the two segments of the authored line meet at a
    // right angle, and no two of the curve's do by more than a fifth of one.
    cy::f64 sharpest = 0.0;
    for (cy::usize at = 2; at < curve.size(); ++at) {
        const cy::f64 before = std::atan2(curve[at - 1].z - curve[at - 2].z,  //
                                          curve[at - 1].x - curve[at - 2].x);
        const cy::f64 after = std::atan2(curve[at].z - curve[at - 1].z,  //
                                         curve[at].x - curve[at - 1].x);
        sharpest = std::max(sharpest, std::fabs(after - before));
    }
    CY_CHECK_LT(sharpest, 0.32);
}

CY_TEST_CASE("a road between two points is straight, and its climb never overshoots") {
    for (const RoadPoint& at : curve_of({{0.0, 0.0, 0.0F}, {30.0, 60.0, 8.0F}})) {
        CY_CHECK_NEAR(at.z, 2.0 * at.x, 1e-9);
    }
    // Level, a steep climb, level again: a plain cubic dips before the climb and rises past it.
    const std::vector<RoadPoint> climb = curve_of(
        {{0.0, 0.0, 4.0F}, {20.0, 0.0, 4.0F}, {25.0, 0.0, 14.0F}, {60.0, 0.0, 14.0F}}, 0.5F);
    cy::f32 last = 4.0F;
    for (const RoadPoint& at : climb) {
        CY_CHECK_GE(at.height, last - 1e-4F);
        CY_CHECK_LE(at.height, 14.0001F);
        last = at.height;
    }
}

CY_TEST_CASE("moving a road's point leaves the curve two points away as it was") {
    std::vector<RoadPoint> controls;
    controls.reserve(8);
    for (cy::u32 at = 0; at < 8; ++at) {
        controls.push_back({20.0 * at, (at % 2) == 0 ? 0.0 : 9.0, static_cast<cy::f32>(at)});
    }
    const std::vector<RoadPoint> before = curve_of(controls);
    controls[1].z = 13.0;
    const std::vector<RoadPoint> after = curve_of(controls);
    const auto beyond = [](const std::vector<RoadPoint>& curve) {
        std::vector<RoadPoint> out;
        std::ranges::copy_if(curve, std::back_inserter(out),
                             [](const RoadPoint& at) { return at.x >= 60.0; });
        return out;
    };
    const std::vector<RoadPoint> a = beyond(before);
    const std::vector<RoadPoint> b = beyond(after);
    CY_REQUIRE_EQ(a.size(), b.size());
    for (cy::usize at = 0; at < a.size(); ++at) {
        CY_CHECK(a[at].x == b[at].x);
        CY_CHECK(a[at].z == b[at].z);
        CY_CHECK(a[at].height == b[at].height);
    }
}

CY_TEST_CASE("a road's curve refuses what is not a line") {
    cy::Array<RoadPoint> out(test::allocator());
    const RoadPoint one{1.0, 1.0, 0.0F};
    const RoadPoint same[] = {one, one};
    const RoadPoint lost[] = {one, {std::numeric_limits<cy::f64>::quiet_NaN(), 0.0, 0.0F}};
    const RoadPoint fine[] = {one, {5.0, 5.0, 0.0F}};
    CY_CHECK_FALSE(smooth_road({&one, 1}, 1.0F, out).has_value());
    CY_CHECK_FALSE(smooth_road({same, 2}, 1.0F, out).has_value());
    CY_CHECK_FALSE(smooth_road({lost, 2}, 1.0F, out).has_value());
    CY_CHECK_FALSE(smooth_road({fine, 2}, 0.0F, out).has_value());
    CY_CHECK(smooth_road({fine, 2}, 1.0F, out).has_value());

    // A line belongs to a roadbed; the older profile has one height for all of it.
    ModifierStack stack(test::allocator(), region_layout({}), 1);
    Modifier crown = bed(4.0F, 2.0F);
    crown.profile = RoadProfile::Crown;
    const cy::Expected<cy::u32, cy::Error> index = stack.add(crown);
    CY_REQUIRE(index.has_value());
    CY_CHECK_FALSE(stack.add_road(index.value(), out.span()).has_value());
}

CY_TEST_CASE("a road is level across its width and its shoulders ease to the ground") {
    const Ground ground;
    // Along x at z = 64, climbing from 14 m to 20 m, 8 m wide with 6 m shoulders.
    const RegionSnapshot snapshot =
        ground.with(bed(8.0F, 6.0F), {{10.0, 64.0, 14.0F}, {118.0, 64.0, 20.0F}});
    for (cy::u32 x = 16; x <= 112; x += 16) {
        const cy::f32 centre = ground.height(snapshot, x, 64);
        CY_CHECK_NEAR(centre, 14.0F + (6.0F * (static_cast<cy::f32>(x) - 10.0F) / 108.0F), 0.05F);
        CY_CHECK_NEAR(ground.height(snapshot, x, 60), centre, 0.05F);
        CY_CHECK_NEAR(ground.height(snapshot, x, 68), centre, 0.05F);
        cy::f32 last = centre;
        for (cy::u32 off = 5; off <= 10; ++off) {
            const cy::f32 here = ground.height(snapshot, x, 64 + off);
            CY_CHECK_LT(here, last);
            last = here;
        }
        CY_CHECK_NEAR(ground.height(snapshot, x, 74), ground.base, 0.05F);
        CY_CHECK_NEAR(ground.height(snapshot, x, 90), ground.base, 0.05F);
    }
}

CY_TEST_CASE("a road's surface is whole in the middle and wears away unevenly at its edges") {
    const Ground ground;
    const RegionSnapshot snapshot =
        ground.with(bed(10.0F, 6.0F), {{4.0, 64.0, 10.0F}, {124.0, 64.0, 10.0F}});
    cy::u32 low = 255;
    cy::u32 high = 0;
    for (cy::u32 x = 10; x < 118; ++x) {
        CY_CHECK_EQ(surfaced(snapshot, x, 64), 255U);
        CY_CHECK_EQ(surfaced(snapshot, x, 66), 255U);
        CY_CHECK_EQ(surfaced(snapshot, x, 73), 0U);
        low = std::min(low, surfaced(snapshot, x, 69));
        high = std::max(high, surfaced(snapshot, x, 69));
    }
    // On the road's edge the surface is part there, and by a different part along it.
    CY_CHECK_GT(low, 20U);
    CY_CHECK_LT(high, 235U);
    CY_CHECK_GT(high - low, 40U);
}

CY_TEST_CASE("a road's surface lies as far to one side of its line as to the other") {
    // A texel covers the quad between samples, so rows 63 and 64 are the two beside a line at 64.
    const Ground ground;
    const RegionSnapshot along =
        ground.with(bed(8.0F, 6.0F), {{10.0, 64.0, 10.0F}, {118.0, 64.0, 10.0F}});
    const RegionSnapshot down =
        ground.with(bed(8.0F, 6.0F), {{64.0, 10.0, 10.0F}, {64.0, 118.0, 10.0F}});
    for (cy::u32 at = 20; at < 108; ++at) {
        for (const cy::u32 row : {62U, 63U, 64U, 65U}) {
            CY_CHECK_EQ(surfaced(along, at, row), 255U);
            CY_CHECK_EQ(surfaced(down, row, at), 255U);
        }
        for (const cy::u32 row : {57U, 70U}) {
            CY_CHECK_EQ(surfaced(along, at, row), 0U);
            CY_CHECK_EQ(surfaced(down, row, at), 0U);
        }
    }
    cy::u32 above = 0;
    cy::u32 below = 0;
    for (cy::u32 at = 20; at < 108; ++at) {
        for (cy::u32 away = 0; away < 7; ++away) {
            above += surfaced(along, at, 63U - away);
            below += surfaced(along, at, 64U + away);
        }
    }
    CY_CHECK_NEAR(static_cast<cy::f32>(above) / static_cast<cy::f32>(below), 1.0F, 0.05F);
}
