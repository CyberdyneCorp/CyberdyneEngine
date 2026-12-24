// SPDX-License-Identifier: MIT
// unit.rendering_layered_surface — the table's words, and what the surface function promises:
//
//   four layers a pixel     a region of twelve layers makes the fetches a region of four does
//   no line at the bound    the set of four changes without a step in any weight
//   filtered per layer      two texels holding a layer in different channels still blend it whole
//   height decides          where two layers meet the higher shows, and one at weight zero never
//   slopes do not stretch   a wall reads its texture up the wall; a normal's sweep has no step
//   the repeat is broken    one repeat along is not the same ground, except where a layer asks
//   a normal map tilts      away from the way the height rises, on every plane
//   a mesh meets the ground its foot is the ground's, its top its own, and no contour between
//
// The device's half of the same function is `render.layered_surface`.

#include <cy/test/test.h>

#include <bit>
#include <cmath>
#include <numbers>

#include "region_fixture.h"

namespace {

using namespace cy::rendering::layered;
using cy::f32;
using cy::u32;
using cy::u8;
using cy::Vec2;
using cy::Vec3;
using cy::Vec4;

/// Counts filtered reads, which are what a pixel pays for.
class CountingTextures final : public LayerTextures {
public:
    explicit CountingTextures(const LayerTextures& inner) noexcept : inner_(&inner) {}
    [[nodiscard]] Vec4 map_texel(u32 slot, u32 x, u32 y) const noexcept override {
        return inner_->map_texel(slot, x, y);
    }
    [[nodiscard]] Vec4 sample_grad(u32 slot, Vec2 uv, Vec2 ddx, Vec2 ddy) const noexcept override {
        ++samples;
        return inner_->sample_grad(slot, uv, ddx, ddy);
    }
    mutable u32 samples = 0;

private:
    const LayerTextures* inner_;
};

/// Every texture one flat colour a slot, the layer map one pair of texels wide: layer 0 red and
/// layer 1 green, half each, at the heights given, with flat normals.
class FlatTextures final : public LayerTextures {
public:
    FlatTextures(f32 red_height, f32 green_height) noexcept {
        for (u32 texel = 0; texel < 2U; ++texel) {
            indices[texel] = Vec4{0.0F, 1.0F / 255.0F, 0.0F, 0.0F};
            shares[texel] = Vec4{0.5F, 0.5F, 0.0F, 0.0F};
        }
        colours[2] = Vec4{1.0F, 0.0F, 0.0F, 1.0F};
        colours[3] = Vec4{0.5F, 0.5F, 0.0F, 1.0F};
        colours[4] = Vec4{0.4F, 1.0F, red_height, 1.0F};
        colours[5] = Vec4{0.0F, 1.0F, 0.0F, 1.0F};
        colours[6] = colours[3];
        colours[7] = Vec4{0.8F, 1.0F, green_height, 1.0F};
    }
    [[nodiscard]] Vec4 map_texel(u32 slot, u32 x, u32 /*y*/) const noexcept override {
        return slot == 0U ? indices[x] : shares[x];
    }
    [[nodiscard]] Vec4 sample_grad(u32 slot, Vec2 /*uv*/, Vec2 /*ddx*/,
                                   Vec2 /*ddy*/) const noexcept override {
        return colours[slot];
    }
    Vec4 indices[2]{};
    Vec4 shares[2]{};
    Vec4 colours[8]{};
};

/// One layer whose texture is a smooth relief: the height as its colour, and that height's own
/// slope as its normal. What is drawn can then be asked whether its normals are its own relief's.
class ReliefTextures final : public LayerTextures {
public:
    [[nodiscard]] Vec4 map_texel(u32 slot, u32 /*x*/, u32 /*y*/) const noexcept override {
        return slot == 0U ? Vec4{} : Vec4{1.0F, 0.0F, 0.0F, 0.0F};
    }
    [[nodiscard]] Vec4 sample_grad(u32 slot, Vec2 uv, Vec2 /*ddx*/,
                                   Vec2 /*ddy*/) const noexcept override {
        constexpr f32 kTurn = 2.0F * std::numbers::pi_v<f32>;
        if (slot == 2U) {
            const f32 height =
                0.5F + (kDepth * (std::sin(uv.x * kTurn) + (0.5F * std::sin(uv.y * kTurn))));
            return Vec4{height, height, height, 1.0F};
        }
        if (slot == 3U) {
            const f32 along_u = kDepth * kTurn * std::cos(uv.x * kTurn);
            const f32 along_v = kDepth * kTurn * 0.5F * std::cos(uv.y * kTurn);
            const f32 scale = 0.5F / std::sqrt(1.0F + (along_u * along_u) + (along_v * along_v));
            return Vec4{0.5F - (along_u * scale), 0.5F - (along_v * scale), 0.0F, 1.0F};
        }
        return Vec4{0.5F, 1.0F, 0.5F, 1.0F};
    }

private:
    static constexpr f32 kDepth = 0.05F;
};

/// Two layers over 2 m, every feature off, no broad variation: the blend alone.
[[nodiscard]] cy::Array<u32> two_layer_table(f32 sharpness, u32 features) {
    SurfaceRegion region;
    region.weight_slot = 1;
    region.map_edge = 2;
    region.metres = 2.0F;
    region.height_sharpness = sharpness;
    region.features = features;
    region.macro_amplitude = 0.0F;
    region.meso_amplitude = 0.0F;
    SurfaceLayer layers[2];
    for (u32 layer = 0; layer < 2U; ++layer) {
        layers[layer].colour_slot = 2U + (layer * 3U);
        layers[layer].normal_slot = 3U + (layer * 3U);
        layers[layer].data_slot = 4U + (layer * 3U);
    }
    cy::Array<u32> table(cy::system_allocator(cy::MemoryDomain::Renderer));
    CY_REQUIRE(pack_layer_table(region, layers, table).has_value());
    return table;
}

[[nodiscard]] SurfaceReceiver receiver_at(Vec3 position, Vec3 normal = Vec3{0.0F, 1.0F, 0.0F}) {
    SurfaceReceiver receiver;
    receiver.position = position;
    receiver.normal = normal;
    return receiver;
}

[[nodiscard]] f32 difference(Vec3 a, Vec3 b) {
    return std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + std::fabs(a.z - b.z);
}

}  // namespace

CY_TEST_CASE("layered surface: the table's words are where the shader reads them") {
    test::RegionFixture fixture(3);
    CY_REQUIRE(fixture.pack().has_value());
    const cy::Span<const u32> words = fixture.table.span();
    CY_REQUIRE_EQ(words.size(), cy::usize{28U + (3U * 9U)});
    CY_CHECK_EQ(words[0], 0x534C5943U);
    CY_CHECK_EQ(words[2], 3U);
    CY_CHECK_EQ(words[4], 28U);
    CY_CHECK_EQ(words[6], 1U);
    CY_CHECK_EQ(words[7], 16U);
    CY_CHECK_EQ(std::bit_cast<f32>(words[8]), 32.0F);
    CY_CHECK_EQ(words[10], kLayerAllFeatures);
    // Layer 1's record: its slots, its repeats a metre and its flag.
    CY_CHECK_EQ(words[37], 5U);
    CY_CHECK_EQ(words[38], 6U);
    CY_CHECK_EQ(words[39], 7U);
    CY_CHECK_EQ(std::bit_cast<f32>(words[40]), 1.0F / 2.2F);
    CY_CHECK_EQ(words[45], kLayerKeepsPattern);
    // The shore's.
    CY_CHECK_EQ(std::bit_cast<f32>(words[16]), fixture.region.shore.reach_metres);
    CY_CHECK_EQ(std::bit_cast<f32>(words[21]), fixture.region.shore.water_roughness);
    CY_CHECK(layer_table_valid(words));
    CY_CHECK_FALSE(layer_table_valid(words.subspan(0, words.size() - 1U)));
    CY_CHECK_FALSE(layer_table_meets(words));

    // The ground's heights, two a word after the layers, the last one alone in its own.
    fixture.add_heights(10.0F, 0.4F);
    CY_REQUIRE(fixture.pack().has_value());
    const cy::Span<const u32> tall = fixture.table.span();
    CY_REQUIRE_EQ(tall.size(), cy::usize{28U + (3U * 9U) + 145U});
    CY_CHECK_EQ(tall[22], 55U);
    CY_CHECK_EQ(tall[23], 17U);
    CY_CHECK_EQ(std::bit_cast<f32>(tall[24]), 2.0F);
    CY_CHECK_EQ(std::bit_cast<f32>(tall[27]), 0.4F);
    CY_CHECK_EQ(tall[55], fixture.heights[0] | (u32{fixture.heights[1]} << 16U));
    CY_CHECK_EQ(tall[199], u32{fixture.heights[288]});
    CY_CHECK(layer_table_valid(tall));
    CY_CHECK(layer_table_meets(tall));
    CY_CHECK_FALSE(layer_table_valid(tall.subspan(0, tall.size() - 1U)));
}

CY_TEST_CASE("layered surface: a region that cannot be drawn is refused") {
    cy::Array<u32> table(cy::system_allocator(cy::MemoryDomain::Renderer));
    const test::RegionFixture good(2);
    const cy::Span<const SurfaceLayer> layers(good.layers.data(), good.layers.size());
    CY_CHECK_FALSE(
        pack_layer_table(good.region, cy::Span<const SurfaceLayer>(), table).has_value());
    const SurfaceLayer many[kMaxRegionLayers + 1U];
    CY_CHECK_FALSE(pack_layer_table(good.region, many, table).has_value());
    SurfaceRegion region = good.region;
    region.map_edge = 1;
    CY_CHECK_FALSE(pack_layer_table(region, layers, table).has_value());
    region = good.region;
    region.meso_metres = 0.0F;
    CY_CHECK_FALSE(pack_layer_table(region, layers, table).has_value());
    region = good.region;
    region.tiling_break_repeats = 0.0F;
    CY_CHECK_FALSE(pack_layer_table(region, layers, table).has_value());
    region = good.region;
    region.shore.reach_metres = 0.0F;
    CY_CHECK_FALSE(pack_layer_table(region, layers, table).has_value());
    region = good.region;
    region.shore.shallows_metres = -0.1F;
    CY_CHECK_FALSE(pack_layer_table(region, layers, table).has_value());
    test::RegionFixture tall(2);
    tall.add_heights(10.0F, 0.4F);
    tall.region.ground.edge = 16;
    CY_CHECK_FALSE(tall.pack().has_value());
    tall.region.ground.edge = 17;
    tall.region.ground.reach_metres = 0.0F;
    CY_CHECK_FALSE(tall.pack().has_value());
    SurfaceLayer flat[1];
    flat[0].metres = 0.0F;
    CY_CHECK_FALSE(pack_layer_table(good.region, flat, table).has_value());
}

CY_TEST_CASE("layered surface: twelve layers in a region cost a pixel what four do") {
    u32 most[2] = {};
    const u32 regions[2] = {4U, 12U};
    for (u32 which = 0; which < 2U; ++which) {
        test::RegionFixture fixture(regions[which]);
        fixture.region.features = 0;
        CY_REQUIRE(fixture.pack().has_value());
        const ImageLayerTextures images = fixture.textures();
        for (u32 step = 0; step < 24U; ++step) {
            const CountingTextures counted(images);
            const f32 at = 1.0F + (static_cast<f32>(step) * 1.27F);
            (void)evaluate_layered_surface(fixture.table.span(), counted,
                                           receiver_at(Vec3{at, 0.0F, 31.0F - at}));
            most[which] = std::max(most[which], counted.samples);
        }
    }
    // Four layers' colour and data, with normal maps, the tiling break and the side planes off.
    CY_CHECK_EQ(most[0], 8U);
    CY_CHECK_EQ(most[1], 8U);
}

CY_TEST_CASE("layered surface: the four strongest change without a step") {
    // Layer 4 rises through layer 3: the set of four changes where they are level.
    f32 before[kMaxRegionLayers] = {};
    f32 largest = 0.0F;
    for (u32 step = 0; step <= 200U; ++step) {
        const f32 rising = 0.2F * (static_cast<f32>(step) / 200.0F);
        f32 weights[kMaxRegionLayers] = {0.4F, 0.3F, 0.2F, 0.1F, rising};
        bound_weights(weights);
        f32 total = 0.0F;
        u32 held = 0;
        for (u32 layer = 0; layer < kMaxRegionLayers; ++layer) {
            total += weights[layer];
            held += weights[layer] > 0.0F ? 1U : 0U;
            if (step > 0U) {
                largest = std::max(largest, std::fabs(weights[layer] - before[layer]));
            }
            before[layer] = weights[layer];
        }
        CY_CHECK_NEAR(total, 1.0F, 1.0e-5F);
        CY_CHECK_LE(held, kLayersPerPixel);
    }
    CY_CHECK_LT(largest, 0.01F);
}

CY_TEST_CASE("layered surface: a layer held in different channels is still one layer") {
    const cy::Array<u32> table = two_layer_table(0.0F, 0);
    FlatTextures textures(0.0F, 0.0F);
    // Layer 1 is the left texel's first channel and the right texel's second.
    textures.indices[0] = Vec4{1.0F / 255.0F, 0.0F, 0.0F, 0.0F};
    textures.shares[0] = Vec4{0.7F, 0.3F, 0.0F, 0.0F};
    textures.indices[1] = Vec4{0.0F, 1.0F / 255.0F, 0.0F, 0.0F};
    textures.shares[1] = Vec4{0.3F, 0.7F, 0.0F, 0.0F};
    for (const f32 x : {0.5F, 0.8F, 1.0F, 1.5F}) {
        const LayeredSurface surface =
            evaluate_layered_surface(table.span(), textures, receiver_at(Vec3{x, 0.0F, 1.0F}));
        CY_CHECK_NEAR(surface.albedo.x, 0.3F, 1.0e-5F);
        CY_CHECK_NEAR(surface.albedo.y, 0.7F, 1.0e-5F);
    }
}

CY_TEST_CASE("layered surface: height decides which of two layers shows") {
    const SurfaceReceiver middle = receiver_at(Vec3{1.0F, 0.0F, 1.0F});
    // No sharpness: half each, whatever the heights.
    const LayeredSurface linear =
        evaluate_layered_surface(two_layer_table(0.0F, 0).span(), FlatTextures(1.0F, 0.0F), middle);
    CY_CHECK_NEAR(linear.albedo.x, 0.5F, 1.0e-5F);
    CY_CHECK_NEAR(linear.roughness, 0.6F, 1.0e-5F);
    // The higher layer covers the lower, each way round.
    const cy::Array<u32> sharp = two_layer_table(6.0F, 0);
    CY_CHECK_GT(evaluate_layered_surface(sharp.span(), FlatTextures(1.0F, 0.0F), middle).albedo.x,
                0.97F);
    CY_CHECK_GT(evaluate_layered_surface(sharp.span(), FlatTextures(0.0F, 1.0F), middle).albedo.y,
                0.97F);
    // A layer the map gives no weight does not show, however high it stands.
    FlatTextures absent(0.0F, 1.0F);
    absent.shares[0] = Vec4{1.0F, 0.0F, 0.0F, 0.0F};
    absent.shares[1] = absent.shares[0];
    CY_CHECK_EQ(evaluate_layered_surface(sharp.span(), absent, middle).albedo.y, 0.0F);
}

CY_TEST_CASE("layered surface: steep ground is projected from its side") {
    const SurfaceProjection flat = project_surface(cy::normalize(Vec3{0.3F, 1.0F, 0.1F}), true);
    CY_CHECK_EQ(flat.axis[0], 1U);
    CY_CHECK_EQ(flat.weight[1], 0.0F);
    const SurfaceProjection wall = project_surface(Vec3{1.0F, 0.0F, 0.0F}, true);
    CY_CHECK_EQ(wall.axis[0], 0U);
    CY_CHECK_EQ(wall.weight[0], 1.0F);
    const SurfaceProjection slope = project_surface(cy::normalize(Vec3{0.0F, 1.0F, 1.0F}), true);
    CY_CHECK_NEAR(slope.weight[0], 0.5F, 1.0e-4F);
    CY_CHECK_NEAR(slope.weight[1], 0.5F, 1.0e-4F);

    // Up a wall the ground changes; from above alone it is one stretched texel.
    test::RegionFixture fixture(2);
    const Vec3 facing{1.0F, 0.0F, 0.0F};
    f32 moved[2] = {};
    const u32 features[2] = {0U, kLayerSideProjection};
    for (u32 which = 0; which < 2U; ++which) {
        fixture.region.features = features[which];
        CY_REQUIRE(fixture.pack().has_value());
        const ImageLayerTextures images = fixture.textures();
        const auto albedo = [&](f32 height) {
            return evaluate_layered_surface(fixture.table.span(), images,
                                            receiver_at(Vec3{9.0F, height, 9.0F}, facing))
                .albedo;
        };
        moved[which] = difference(albedo(0.2F), albedo(0.9F));
    }
    CY_CHECK_EQ(moved[0], 0.0F);
    CY_CHECK_GT(moved[1], 0.02F);
}

CY_TEST_CASE("layered surface: a turning normal never steps the projection") {
    f32 before[3] = {};
    f32 largest = 0.0F;
    for (u32 step = 0; step <= 2000U; ++step) {
        const f32 angle = static_cast<f32>(step) * (std::numbers::pi_v<f32> / 2000.0F);
        // A path that passes near no corner of the cube, where three planes meet.
        const Vec3 normal = cy::normalize(Vec3{std::cos(angle), std::sin(angle), 0.35F});
        const SurfaceProjection at = project_surface(normal, true);
        f32 shares[3] = {};
        shares[at.axis[0]] += at.weight[0];
        shares[at.axis[1]] += at.weight[1];
        for (u32 axis = 0; axis < 3U; ++axis) {
            if (step > 0U) {
                largest = std::max(largest, std::fabs(shares[axis] - before[axis]));
            }
            before[axis] = shares[axis];
        }
    }
    CY_CHECK_LT(largest, 0.02F);
}

CY_TEST_CASE("layered surface: one repeat along is not the same ground") {
    test::RegionFixture fixture(2);
    // One layer everywhere, so only the texture's own repeat is measured.
    fixture.images[0] = test::make_image(
        16, false, [](u32, u32, u32 channel) -> u8 { return static_cast<u8>(channel); });
    fixture.images[1] = test::make_image(
        16, false, [](u32, u32, u32 channel) -> u8 { return channel == 0U ? 255U : 0U; });
    fixture.views[0] = fixture.images[0].view();
    fixture.views[1] = fixture.images[1].view();
    fixture.region.macro_amplitude = 0.0F;
    fixture.region.meso_amplitude = 0.0F;
    const auto repeat_error = [&](u32 features, u32 flags) {
        fixture.region.features = features;
        fixture.layers[0].flags = flags;
        CY_REQUIRE(fixture.pack().has_value());
        const ImageLayerTextures images = fixture.textures();
        const f32 repeat = fixture.layers[0].metres * 8.0F;
        f32 total = 0.0F;
        for (u32 step = 0; step < 40U; ++step) {
            const Vec3 at{1.0F + (static_cast<f32>(step) * 0.31F), 0.0F, 5.0F};
            const Vec3 along = at + Vec3{repeat, 0.0F, 0.0F};
            total += difference(
                evaluate_layered_surface(fixture.table.span(), images, receiver_at(at)).albedo,
                evaluate_layered_surface(fixture.table.span(), images, receiver_at(along)).albedo);
        }
        return total / 40.0F;
    };
    CY_CHECK_LT(repeat_error(0, 0), 1.0e-3F);
    CY_CHECK_GT(repeat_error(kLayerTilingBreak, 0), 0.05F);
    CY_CHECK_LT(repeat_error(kLayerTilingBreak, kLayerKeepsPattern), 1.0e-3F);
}

CY_TEST_CASE("layered surface: the ground the repeat is broken into keeps its own normals") {
    // Each cell turns the texture, so a normal that did not turn back would lean the wrong way.
    SurfaceRegion region;
    region.weight_slot = 1;
    region.map_edge = 2;
    region.metres = 64.0F;
    region.features = kLayerNormalMaps | kLayerTilingBreak;
    region.macro_amplitude = 0.0F;
    region.meso_amplitude = 0.0F;
    SurfaceLayer layers[1];
    layers[0].colour_slot = 2;
    layers[0].normal_slot = 3;
    layers[0].data_slot = 4;
    layers[0].metres = 4.0F;
    cy::Array<u32> table(cy::system_allocator(cy::MemoryDomain::Renderer));
    CY_REQUIRE(pack_layer_table(region, layers, table).has_value());
    const ReliefTextures relief;
    // Inside a cell each texture is read once; in a band the cross-fade has a slope of its own.
    constexpr f32 kStep = 0.01F;
    u32 inside = 0;
    f32 worst = 0.0F;
    for (u32 step = 0; step < 80U; ++step) {
        const f32 x = 2.0F + (static_cast<f32>((step * 37U) % 81U) * 0.7F);
        const f32 z = 2.0F + (static_cast<f32>((step * 17U) % 79U) * 0.7F);
        const CountingTextures counted(relief);
        const auto at = [&](f32 along_x, f32 along_z) {
            return evaluate_layered_surface(table.span(), counted,
                                            receiver_at(Vec3{x + along_x, 0.0F, z + along_z}));
        };
        const Vec3 normal = at(0.0F, 0.0F).normal;
        const f32 scale = layers[0].metres / (2.0F * kStep);
        const f32 along_x = (at(kStep, 0.0F).albedo.x - at(-kStep, 0.0F).albedo.x) * scale;
        const f32 along_z = (at(0.0F, kStep).albedo.x - at(0.0F, -kStep).albedo.x) * scale;
        if (counted.samples != 5U * 3U) {
            continue;
        }
        ++inside;
        worst = std::max({worst, std::fabs((-normal.x / normal.y) - along_x),
                          std::fabs((-normal.z / normal.y) - along_z)});
    }
    // The steepest slope is 0.31, so a turn left in would be ten times over.
    CY_TEST_MESSAGE("inside a cell: ", inside, " of 80, worst slope error ", worst);
    CY_CHECK_GT(inside, 30U);
    CY_CHECK_LT(worst, 0.03F);
}

CY_TEST_CASE("layered surface: the ground has no edge where two cells meet") {
    SurfaceRegion region;
    region.weight_slot = 1;
    region.map_edge = 2;
    region.metres = 64.0F;
    region.features = kLayerNormalMaps | kLayerTilingBreak;
    SurfaceLayer layers[1];
    layers[0].colour_slot = 2;
    layers[0].normal_slot = 3;
    layers[0].data_slot = 4;
    layers[0].metres = 4.0F;
    cy::Array<u32> table(cy::system_allocator(cy::MemoryDomain::Renderer));
    CY_REQUIRE(pack_layer_table(region, layers, table).has_value());
    const ReliefTextures relief;
    f32 largest = 0.0F;
    u32 blended = 0;
    Vec3 before;
    for (u32 step = 0; step < 900U; ++step) {
        const f32 along = static_cast<f32>(step) * 0.01F;
        const CountingTextures counted(relief);
        const Vec3 albedo =
            evaluate_layered_surface(table.span(), counted,
                                     receiver_at(Vec3{3.0F + along, 0.0F, 5.0F + (along * 0.41F)}))
                .albedo;
        largest = step > 0U ? std::max(largest, difference(albedo, before)) : 0.0F;
        blended += counted.samples > 3U ? 1U : 0U;
        before = albedo;
    }
    // A centimetre of this relief moves the three channels by up to 0.003, and the cross-fade by a
    // little more; a cell that ended at an edge would step by up to 0.45.
    CY_TEST_MESSAGE("largest step ", largest, ", blended ", blended, " of 900");
    CY_CHECK_GT(blended, 100U);
    CY_CHECK_LT(largest, 0.02F);
}

CY_TEST_CASE("layered surface: a normal map tilts the normal downhill on every plane") {
    FlatTextures textures(0.0F, 0.0F);
    // The height rises along u: red under a half, which is minus its slope.
    textures.colours[3] = Vec4{0.3F, 0.5F, 0.0F, 1.0F};
    textures.colours[6] = textures.colours[3];
    const cy::Array<u32> table = two_layer_table(0.0F, kLayerNormalMaps | kLayerSideProjection);
    const auto normal = [&](Vec3 facing) {
        return evaluate_layered_surface(table.span(), textures,
                                        receiver_at(Vec3{1.0F, 0.0F, 1.0F}, facing))
            .normal;
    };
    // u is x on the ground and on a wall facing z, and z on a wall facing x.
    CY_CHECK_LT(normal(Vec3{0.0F, 1.0F, 0.0F}).x, -0.3F);
    CY_CHECK_LT(normal(Vec3{0.0F, 0.0F, 1.0F}).x, -0.3F);
    CY_CHECK_LT(normal(Vec3{1.0F, 0.0F, 0.0F}).z, -0.3F);
    CY_CHECK_NEAR(cy::length(normal(Vec3{0.0F, 1.0F, 0.0F})), 1.0F, 1.0e-5F);
    // And with normal maps off, the surface's own normal is returned untouched.
    const LayeredSurface plain = evaluate_layered_surface(two_layer_table(0.0F, 0).span(), textures,
                                                          receiver_at(Vec3{1.0F, 0.0F, 1.0F}));
    CY_CHECK_EQ(plain.normal.y, 1.0F);
}

namespace {

/// One plain layer beside water at 1 m, with 0.2 m of shallows.
struct Shore {
    FlatTextures textures{0.0F, 0.0F};
    cy::Array<u32> table{cy::system_allocator(cy::MemoryDomain::Renderer)};
    ShoreLook look;

    explicit Shore(f32 shallows, u32 features = kLayerNormalMaps | kLayerWetShore) {
        textures.colours[3] = Vec4{0.3F, 0.5F, 0.0F, 1.0F};
        textures.colours[6] = textures.colours[3];
        SurfaceRegion region;
        region.weight_slot = 1;
        region.map_edge = 2;
        region.metres = 2.0F;
        region.features = features;
        region.macro_amplitude = 0.0F;
        region.meso_amplitude = 0.0F;
        region.shore.shallows_metres = shallows;
        look = region.shore;
        SurfaceLayer layers[2];
        for (u32 layer = 0; layer < 2U; ++layer) {
            layers[layer].colour_slot = 2U + (layer * 3U);
            layers[layer].normal_slot = 3U + (layer * 3U);
            layers[layer].data_slot = 4U + (layer * 3U);
        }
        CY_REQUIRE(pack_layer_table(region, layers, table).has_value());
    }

    /// The ground `above` metres over the water, `along` metres along the shore.
    [[nodiscard]] LayeredSurface at(f32 above, f32 along = 0.0F, f32 water = 1.0F) const {
        SurfaceReceiver receiver = receiver_at(Vec3{along, 1.0F + above, 0.0F});
        receiver.water = water;
        return evaluate_layered_surface(table.span(), textures, receiver);
    }
};

}  // namespace

CY_TEST_CASE("layered surface: ground beside water is darker and smoother, and dries going up") {
    const Shore shore(0.0F);
    const LayeredSurface dry = shore.at(5.0F);
    const LayeredSurface wet = shore.at(0.0F);
    CY_CHECK_NEAR(wet.albedo.x, dry.albedo.x * 0.55F, 1.0e-5F);
    CY_CHECK_NEAR(wet.albedo.z, dry.albedo.z * 0.70F, 1.0e-5F);
    CY_CHECK_LT(wet.roughness, dry.roughness * 0.5F);
    CY_CHECK_GT(wet.normal.y, dry.normal.y);
    f32 before = wet.albedo.x;
    f32 largest = 0.0F;
    for (u32 step = 1; step <= 200U; ++step) {
        const f32 here = shore.at(static_cast<f32>(step) * 0.01F).albedo.x;
        CY_CHECK_GE(here, before);
        largest = std::max(largest, here - before);
        before = here;
    }
    CY_CHECK_EQ(before, dry.albedo.x);
    CY_CHECK_LT(largest, 0.02F);  // no line
    // Water that shows the ground through it leaves the ground under it wet and nothing more.
    CY_CHECK_EQ(difference(shore.at(-1.0F).albedo, wet.albedo), 0.0F);
    // No water, and a tier without the feature, leave the ground dry at any height.
    CY_CHECK_EQ(difference(shore.at(0.0F, 0.0F, kNoWater).albedo, dry.albedo), 0.0F);
    CY_CHECK_EQ(difference(Shore(0.2F, kLayerNormalMaps).at(-0.1F).albedo, dry.albedo), 0.0F);
}

CY_TEST_CASE(
    "layered surface: the wet edge strays along the shore, and the water's edge does not") {
    const Shore shore(0.0F);
    f32 low = 1.0F;
    f32 high = 0.0F;
    const f32 at_water = shore.at(0.0F).albedo.x;
    for (u32 step = 0; step < 100U; ++step) {
        const f32 along = static_cast<f32>(step) * 0.4F;
        const f32 here = shore.at(0.2F, along).albedo.x;
        low = std::min(low, here);
        high = std::max(high, here);
        CY_CHECK_EQ(shore.at(0.0F, along).albedo.x, at_water);
    }
    CY_CHECK_GT(high - low, 0.05F);
}

CY_TEST_CASE("layered surface: the shallows turn into the opaque water drawn at their foot") {
    const Shore shore(0.2F);
    const LayeredSurface foot = shore.at(-0.2F);
    CY_CHECK_LT(difference(foot.albedo, shore.look.water_colour), 1.0e-5F);
    CY_CHECK_NEAR(foot.roughness, shore.look.water_roughness, 1.0e-6F);
    CY_CHECK_NEAR(foot.normal.y, 1.0F, 1.0e-6F);
    // And start from the wet ground, without a step at the water's edge.
    CY_CHECK_LT(difference(shore.at(-0.001F).albedo, shore.at(0.0F).albedo), 0.02F);
    CY_CHECK_NEAR(shore.at(-0.0005F).roughness, shore.at(0.0F).roughness, 0.02F);
    CY_CHECK_EQ(difference(shore.at(-3.0F).albedo, foot.albedo), 0.0F);
}

namespace {

/// One plain layer on ground that rises a metre in four along x, and a mesh that stands on it.
struct Foot {
    FlatTextures textures{0.0F, 0.0F};
    cy::Array<u32> table{cy::system_allocator(cy::MemoryDomain::Renderer)};
    LayeredSurface standing;

    static constexpr f32 kReach = 0.4F;

    explicit Foot(u32 features = kLayerSideProjection | kLayerMeetsMeshes, bool with_heights = true,
                  f32 layer_height = 0.5F) {
        textures.colours[4].z = layer_height;
        textures.colours[7].z = layer_height;
        SurfaceRegion region;
        region.weight_slot = 1;
        region.map_edge = 2;
        region.metres = 8.0F;
        region.features = features;
        region.macro_amplitude = 0.0F;
        region.meso_amplitude = 0.0F;
        const cy::u16 slope[9] = {0, 32767, 65534, 0, 32767, 65534, 0, 32767, 65534};
        if (with_heights) {
            region.ground.samples = slope;
            region.ground.edge = 3;
            region.ground.spacing = 4.0F;
            region.ground.highest = 65535.0F / 32767.0F;
            region.ground.reach_metres = kReach;
        }
        SurfaceLayer layers[2];
        for (u32 layer = 0; layer < 2U; ++layer) {
            layers[layer].colour_slot = 2U + (layer * 3U);
            layers[layer].normal_slot = 3U + (layer * 3U);
            layers[layer].data_slot = 4U + (layer * 3U);
        }
        CY_REQUIRE(pack_layer_table(region, layers, table).has_value());
        standing.albedo = Vec3{0.1F, 0.1F, 0.9F};
        standing.roughness = 0.2F;
        standing.occlusion = 0.5F;
    }

    /// The mesh `above` metres over the ground at (`x`, `z`), on a face looking along `facing`.
    [[nodiscard]] MetSurface at(f32 above, f32 x = 2.0F, f32 z = 3.0F,
                                Vec3 facing = Vec3{0.0F, 0.0F, 1.0F}) const {
        LayeredSurface own = standing;
        own.normal = facing;
        return meet_ground(table.span(), textures,
                           receiver_at(Vec3{x, (x * 0.25F) + above, z}, facing), own);
    }
};

}  // namespace

CY_TEST_CASE("layered surface: the ground under a point is the heights' own slope") {
    const Foot foot;
    // The normal of ground that rises one metre in four along x.
    const Vec3 up = cy::normalize(Vec3{-0.25F, 1.0F, 0.0F});
    for (const Vec2 at : {Vec2{0.0F, 0.0F}, Vec2{1.0F, 7.0F}, Vec2{5.5F, 2.0F}, Vec2{8.0F, 8.0F}}) {
        const GroundUnder under = ground_under(foot.table.span(), at);
        CY_CHECK_NEAR(under.height, at.x * 0.25F, 1.0e-4F);
        CY_CHECK_LT(difference(under.normal, up), 1.0e-4F);
    }
    // Past the edge it is the edge's.
    CY_CHECK_NEAR(ground_under(foot.table.span(), Vec2{20.0F, -3.0F}).height, 2.0F, 1.0e-4F);

    // One height of nine, so an axis or a half-word taken for the other gives another answer.
    test::RegionFixture fixture(1);
    fixture.add_heights(655.35F, 0.4F);
    CY_REQUIRE(fixture.pack().has_value());
    const auto stored = [&](u32 x, u32 z) {
        return static_cast<f32>(fixture.heights[(z * 17U) + x]) * 0.01F;
    };
    CY_CHECK_NEAR(ground_under(fixture.table.span(), Vec2{6.0F, 10.0F}).height, stored(3, 5),
                  1.0e-2F);
    CY_CHECK_NEAR(ground_under(fixture.table.span(), Vec2{7.0F, 10.0F}).height,
                  0.5F * (stored(3, 5) + stored(4, 5)), 1.0e-2F);
}

CY_TEST_CASE("layered surface: a mesh is the ground's at its foot and its own above") {
    const Foot foot;
    const MetSurface buried = foot.at(0.0F);
    CY_CHECK_EQ(buried.share, 1.0F);
    CY_CHECK_NEAR(buried.surface.albedo.x, 0.5F, 1.0e-5F);
    CY_CHECK_NEAR(buried.surface.albedo.z, 0.0F, 1.0e-5F);
    CY_CHECK_NEAR(buried.surface.roughness, 0.6F, 1.0e-5F);
    CY_CHECK_NEAR(buried.surface.occlusion, 1.0F, 1.0e-5F);
    // It faces as the ground does, so no crease is lit between them.
    CY_CHECK_LT(difference(buried.surface.normal, cy::normalize(Vec3{-0.25F, 1.0F, 0.0F})),
                1.0e-4F);

    // Above, the mesh's own to the bit, for no texture read.
    const CountingTextures counted(foot.textures);
    LayeredSurface own = foot.standing;
    own.normal = Vec3{0.0F, 0.0F, 1.0F};
    const MetSurface above = meet_ground(foot.table.span(), counted,
                                         receiver_at(Vec3{2.0F, 2.5F, 3.0F}, own.normal), own);
    CY_CHECK_EQ(above.share, 0.0F);
    CY_CHECK_EQ(difference(above.surface.albedo, own.albedo), 0.0F);
    CY_CHECK_EQ(difference(above.surface.normal, own.normal), 0.0F);
    CY_CHECK_EQ(counted.samples, 0U);

    // No heights, or a tier without the feature, and it is the mesh's own at any height.
    CY_CHECK_EQ(Foot(kLayerMeetsMeshes, false).at(0.0F).share, 0.0F);
    CY_CHECK_EQ(Foot(kLayerSideProjection).at(0.0F).share, 0.0F);
}

CY_TEST_CASE("layered surface: between the two there is no line, and no contour") {
    const Foot foot;
    f32 before = 1.0F;
    f32 largest = 0.0F;
    for (u32 step = 1; step <= 170U; ++step) {
        const f32 share = foot.at(static_cast<f32>(step) * 0.01F).share;
        largest = std::max(largest, std::fabs(share - before));
        before = share;
    }
    CY_CHECK_EQ(before, 0.0F);
    CY_CHECK_LT(largest, 0.12F);

    // Along the foot at one height, more of the ground here and less there.
    f32 low = 1.0F;
    f32 high = 0.0F;
    for (u32 step = 0; step < 60U; ++step) {
        const f32 share =
            foot.at(Foot::kReach * 0.5F, 0.5F + (static_cast<f32>(step) * 0.1F)).share;
        low = std::min(low, share);
        high = std::max(high, share);
    }
    CY_CHECK_GT(high - low, 0.35F);

    // What stands high in the layer climbs further than what lies between.
    const u32 features = kLayerSideProjection | kLayerMeetsMeshes;
    const f32 half = Foot::kReach * 0.5F;
    CY_CHECK_GT(Foot(features, true, 0.9F).at(half).share,
                Foot(features, true, 0.1F).at(half).share + 0.1F);
}

CY_TEST_CASE("layered surface: an overhang is not lit as open ground until it touches") {
    const Foot foot;
    const Vec3 down = cy::normalize(Vec3{0.25F, -1.0F, 0.0F});
    const MetSurface over = foot.at(Foot::kReach * 0.5F, 2.0F, 3.0F, down);
    CY_CHECK_GT(over.share, 0.2F);
    CY_CHECK_LT(over.share, 0.7F);
    CY_CHECK_LT(difference(over.surface.normal, down), 1.0e-3F);
    CY_CHECK_LT(difference(foot.at(0.0F, 2.0F, 3.0F, down).surface.normal, down * -1.0F), 1.0e-3F);
    // Through every face and height the blend has a direction.
    for (u32 step = 0; step <= 96U; ++step) {
        const f32 turn = static_cast<f32>(step) * (std::numbers::pi_v<f32> / 48.0F);
        const Vec3 facing{std::sin(turn), std::cos(turn), 0.0F};
        const f32 above = static_cast<f32>(step % 8U) * 0.05F;
        CY_CHECK_NEAR(cy::length(foot.at(above, 2.0F, 3.0F, facing).surface.normal), 1.0F, 1.0e-4F);
    }
}
