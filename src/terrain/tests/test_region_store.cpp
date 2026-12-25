// SPDX-License-Identifier: MIT
// A region stored evaluated: what is read back is the surface that was written, mesh included, and
// a payload that is not whole is refused rather than read.

#include <cy/test/test.h>

#include <cy/terrain/region_store.h>
#include <cy/terrain/stack.h>

#include <cstring>
#include <utility>

#include "fixtures.h"

namespace test = cy::terrain::test;
using namespace cy::terrain;

namespace {

constexpr cy::usize kTilesAt = 12;
constexpr cy::usize kExtentAt = 16;

[[nodiscard]] RegionDescription region() noexcept {
    RegionDescription value;
    value.terrain = 7;
    value.tiles = 2;
    value.extent = 96.0F;
    return value;
}

void add_dab(ModifierStack& stack, BrushOp op, BrushPoint at, cy::f32 radius) {
    Modifier modifier;
    modifier.kind = ModifierKind::Brush;
    modifier.brush = op;
    modifier.radius = radius;
    modifier.amplitude = 1.0F;
    modifier.layer = 2;
    modifier.bounds = {at.x, at.z, at.x, at.z};
    const cy::Expected<cy::u32, cy::Error> index = stack.add(modifier);
    CY_REQUIRE(index.has_value());
    CY_REQUIRE(stack.add_brush(*index, {&at, 1}).has_value());
}

/// Hills, a painted patch across the seam between the tiles, and a hole.
[[nodiscard]] RegionSnapshot authored() {
    ModifierStack stack(test::allocator(), region_layout(region()), 5);
    TerrainGenerator hills;
    hills.base_height = 12.0F;
    hills.octaves = 2;
    hills.amplitude = 6.0F;
    hills.period = 40.0F;
    stack.set_generator(hills);
    add_dab(stack, BrushOp::Paint, {48.0, 30.0, 1.0F}, 9.0F);
    add_dab(stack, BrushOp::Hole, {70.0, 70.0, 1.0F}, 6.0F);
    cy::Expected<RegionSnapshot, cy::Error> made =
        evaluate_region(test::allocator(), stack, region());
    CY_REQUIRE(made.has_value());
    return std::move(made.value());
}

[[nodiscard]] cy::Array<cy::u8> stored(const RegionSnapshot& snapshot) {
    cy::Array<cy::u8> bytes(test::allocator());
    CY_REQUIRE(write_region(region(), snapshot, bytes).has_value());
    return bytes;
}

template <typename T>
[[nodiscard]] bool same(const cy::Array<T>& a, const cy::Array<T>& b) noexcept {
    // An empty array has no address, and memcmp may not be given a null one even for no bytes.
    return a.size() == b.size() &&
           (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(T)) == 0);
}

[[nodiscard]] bool refused(cy::Span<const cy::u8> bytes) {
    return !read_region(test::allocator(), bytes).has_value();
}

}  // namespace

CY_TEST_CASE("terrain store: a region read back is the region evaluated") {
    const RegionSnapshot was = authored();
    CY_REQUIRE(was.rendered_hole_quads > 0);
    const cy::Array<cy::u8> bytes = stored(was);
    const auto read = read_region(test::allocator(), bytes.span());
    CY_REQUIRE(read.has_value());
    CY_CHECK_EQ(read->region.terrain, region().terrain);
    CY_CHECK_EQ(read->region.tiles, region().tiles);
    CY_CHECK_EQ(read->region.extent, region().extent);
    const RegionSnapshot& now = read->snapshot;
    CY_CHECK_EQ(now.edge, was.edge);
    CY_CHECK(same(now.heights, was.heights));
    CY_CHECK(same(now.texels, was.texels));
    CY_CHECK(same(now.holes, was.holes));
    CY_CHECK(same(now.positions, was.positions));
    CY_CHECK(same(now.normals, was.normals));
    CY_CHECK(same(now.indices, was.indices));
    CY_CHECK_EQ(now.rendered_hole_quads, was.rendered_hole_quads);
    CY_CHECK_EQ(now.collision_holes, was.collision_holes);
}

CY_TEST_CASE("terrain store: the same region is the same bytes") {
    CY_CHECK(same(stored(authored()), stored(authored())));
}

CY_TEST_CASE("terrain store: a region that is not whole is refused") {
    const cy::Array<cy::u8> bytes = stored(authored());
    CY_CHECK_FALSE(refused(bytes.span()));
    for (const cy::usize length : {cy::usize{0}, cy::usize{7}, cy::usize{19}, bytes.size() - 1}) {
        CY_TEST_INFO("the first bytes of it only");
        CY_CHECK(refused(bytes.span().subspan(0, length)));
    }
    const auto altered = [&](cy::usize at, cy::u8 value) {
        cy::Array<cy::u8> copy(test::allocator());
        CY_REQUIRE(copy.append(bytes.span()).has_value());
        copy[at] = value;
        return refused(copy.span());
    };
    CY_CHECK(altered(0, 0));             // not a region
    CY_CHECK(altered(4, 9));             // another version
    CY_CHECK(altered(kTilesAt, 0));      // no tiles
    CY_CHECK(altered(kTilesAt, 1));      // fewer than its samples
    CY_CHECK(altered(kTilesAt, 3));      // more than its samples
    CY_CHECK(altered(kTilesAt + 3, 9));  // more than a region may have
    CY_CHECK(altered(kExtentAt + 3, 0xFF));
    CY_CHECK(altered(bytes.size() - 1, 2));  // a hole that is neither

    cy::Array<cy::u8> longer(test::allocator());
    CY_REQUIRE(longer.append(bytes.span()).has_value());
    CY_REQUIRE(longer.push_back(0).has_value());
    CY_CHECK(refused(longer.span()));
}
