// SPDX-License-Identifier: MIT
// integration.rendering_layered_ground — a ground drawn from its layers: which tier a device
// draws, what the shader is told about the eye, and that a frame still on the device keeps what it
// was told.
//
// On the null device, which holds buffers and descriptor sets as handles over plain memory: what is
// decided here is who writes which one. The picture is smoke.rts_api_map's and
// smoke.editor_terrain_layers'.

#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/layered_ground/layered_ground.h>
#include <cy/rendering/layered_surface/layered_surface.h>
#include <cy/test/test.h>

#include <cmath>
#include <vector>

namespace {

namespace layered = cy::rendering::layered;
namespace pipeline = cy::rendering::pipeline;
namespace rhi = cy::rhi;
using cy::u32;
using cy::Vec3;
using layered::choose_ground;
using layered::GroundTier;

/// A null device, the frame's pipelines on it and a table of one layer.
class Fixture {
public:
    Fixture() noexcept
        : allocator_(cy::system_allocator(cy::MemoryDomain::Gpu)), table_(allocator_) {
        (void)rhi::null::register_null_backend();
        rhi::BackendSelection selection;
        auto made = rhi::create_device(allocator_, "null", rhi::DeviceDescription{}, selection);
        device_ = made ? *made : nullptr;
    }
    ~Fixture() {
        pipelines_.shutdown();
        if (device_ != nullptr) {
            rhi::destroy_device(allocator_, device_);
        }
    }
    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    [[nodiscard]] bool build() noexcept {
        layered::SurfaceRegion region;
        region.index_slot = 0;
        region.weight_slot = 1;
        region.map_edge = 4;
        region.metres = 16.0F;
        layered::SurfaceLayer layer;
        layer.colour_slot = 2;
        layer.normal_slot = 3;
        layer.data_slot = 4;
        layer.metres = 2.0F;
        return device_ != nullptr && pipelines_.initialize(*device_, {}).has_value() &&
               layered::pack_layer_table(region, cy::Span<const layered::SurfaceLayer>(&layer, 1),
                                         table_)
                   .has_value();
    }

    [[nodiscard]] rhi::Device& device() noexcept { return *device_; }
    [[nodiscard]] const pipeline::FramePipelines& pipelines() const noexcept { return pipelines_; }
    [[nodiscard]] cy::Span<const u32> table() const noexcept { return table_.span(); }

private:
    cy::Allocator& allocator_;
    rhi::Device* device_ = nullptr;
    pipeline::FramePipelines pipelines_;
    cy::Array<u32> table_;
};

}  // namespace

CY_TEST_CASE("layered ground: only the dearest tier samples along the slant") {
    CY_CHECK_EQ(layered::ground_anisotropy(GroundTier::Baked), 1.0F);
    CY_CHECK_EQ(layered::ground_anisotropy(GroundTier::Low), 1.0F);
    CY_CHECK_EQ(layered::ground_anisotropy(GroundTier::Medium), 1.0F);
    CY_CHECK_EQ(layered::ground_anisotropy(GroundTier::High), 8.0F);
}

CY_TEST_CASE("layered ground: a layer's blocks need all three of its formats") {
    rhi::DeviceCapabilities capabilities;
    CY_CHECK(!layered::samples_layer_blocks(capabilities));
    const rhi::Format formats[] = {rhi::Format::Bc7Srgb, rhi::Format::Bc7Unorm,
                                   rhi::Format::Bc5Unorm};
    for (const rhi::Format format : formats) {
        capabilities.set_format_features(format, rhi::FormatFeature::SampledImage);
    }
    CY_CHECK(layered::samples_layer_blocks(capabilities));
    for (const rhi::Format format : formats) {
        rhi::DeviceCapabilities without = capabilities;
        without.set_format_features(format, rhi::FormatFeature::None);
        CY_CHECK(!layered::samples_layer_blocks(without));
    }
}

CY_TEST_CASE("layered ground: a tier's name reads back, and an unknown one changes nothing") {
    for (const GroundTier tier :
         {GroundTier::Baked, GroundTier::Low, GroundTier::Medium, GroundTier::High}) {
        GroundTier read = tier == GroundTier::Baked ? GroundTier::High : GroundTier::Baked;
        CY_CHECK(layered::parse_ground_tier(layered::ground_tier_name(tier), read));
        CY_CHECK(read == tier);
    }
    GroundTier kept = GroundTier::Medium;
    CY_CHECK(!layered::parse_ground_tier("ultra", kept));
    CY_CHECK(kept == GroundTier::Medium);
}

CY_TEST_CASE("layered ground: each tier up adds features and drops none") {
    const u32 low = layered::ground_tier_features(GroundTier::Low);
    const u32 medium = layered::ground_tier_features(GroundTier::Medium);
    const u32 high = layered::ground_tier_features(GroundTier::High);
    CY_CHECK_EQ(low, 0U);
    CY_CHECK_EQ(medium, layered::kLayerNormalMaps | layered::kLayerSideProjection |
                            layered::kLayerWetShore | layered::kLayerMeetsMeshes);
    CY_CHECK_EQ(high, layered::kLayerAllFeatures);
    CY_CHECK_EQ(high & medium, medium);
}

CY_TEST_CASE("layered ground: a device that cannot draw the layers draws the bake, and says why") {
    const layered::GroundChoice drawn = choose_ground(GroundTier::High, 18, 18, 4);
    CY_CHECK(drawn.tier == GroundTier::High);
    CY_CHECK(drawn.reason == nullptr);

    const layered::GroundChoice full = choose_ground(GroundTier::High, 18, 17, 4);
    CY_CHECK(full.tier == GroundTier::Baked);
    CY_CHECK(full.reason != nullptr);
    const layered::GroundChoice sets = choose_ground(GroundTier::Low, 18, 100, 3);
    CY_CHECK(sets.tier == GroundTier::Baked);
    CY_CHECK(sets.reason != nullptr);

    // Asked for, the bake is not a fallback.
    const layered::GroundChoice asked = choose_ground(GroundTier::Baked, 18, 0, 0);
    CY_CHECK(asked.tier == GroundTier::Baked);
    CY_CHECK(asked.reason == nullptr);
}

CY_TEST_CASE("layered ground: the eye from the corner is subtracted in double precision") {
    const Vec3 near = layered::eye_from_corner(Vec3{16.5F, 20.0F, -3.25F}, -48.0, -48.0);
    CY_CHECK_EQ(near.x, 64.5F);
    CY_CHECK_EQ(near.y, 20.0F);
    CY_CHECK_EQ(near.z, 44.75F);
    // A corner no float holds: 2^24 + 1. Narrowed first it is 2^24, and the ground slides a metre.
    const Vec3 far = layered::eye_from_corner(Vec3{16777220.0F, 0.0F, 0.0F}, 16777217.0, 0.0);
    CY_CHECK_EQ(far.x, 3.0F);
}

CY_TEST_CASE("layered ground: the frame still on the device keeps the place it was given") {
    Fixture fixture;
    CY_REQUIRE(fixture.build());
    layered::LayeredGround ground;
    CY_REQUIRE(ground.create(fixture.device(), fixture.pipelines(), fixture.table()).has_value());

    rhi::DescriptorSetHandle sets[rhi::kMaxFramesInFlight];
    for (u32 slot = 0; slot < rhi::kMaxFramesInFlight; ++slot) {
        ground.place(slot, Vec3{static_cast<float>(slot) + 1.0F, 2.0F, 3.0F},
                     static_cast<float>(slot) - 4.0F);
        pipeline::DrawPipelineSelection selected;
        ground.select(selected);
        CY_CHECK(!selected.pipeline.is_null());
        CY_CHECK(!selected.layout.is_null());
        CY_CHECK(!selected.material_set.is_null());
        sets[slot] = selected.material_set;
        for (u32 before = 0; before < slot; ++before) {
            CY_CHECK(!(sets[before] == sets[slot]));
        }
    }
    for (u32 slot = 0; slot < rhi::kMaxFramesInFlight; ++slot) {
        CY_CHECK_EQ(ground.placed(slot).x, static_cast<float>(slot) + 1.0F);
        CY_CHECK_EQ(ground.placed_water(slot), static_cast<float>(slot) - 4.0F);
    }
    ground.place(0, Vec3{});
    CY_CHECK_EQ(ground.placed_water(0), layered::kNoWater);
    ground.destroy();
    CY_CHECK(!ground.ready());
}

CY_TEST_CASE("layered ground: a table that is not one is refused") {
    Fixture fixture;
    CY_REQUIRE(fixture.build());
    layered::LayeredGround ground;
    const u32 words[2] = {0U, 0U};
    CY_CHECK(!ground.create(fixture.device(), fixture.pipelines(), cy::Span<const u32>(words))
                  .has_value());
    CY_CHECK(!ground.ready());
}

CY_TEST_CASE("layered ground: a new table replaces the old, and a bad one leaves it") {
    Fixture fixture;
    CY_REQUIRE(fixture.build());
    layered::LayeredGround ground;
    CY_CHECK(!ground.set_table(fixture.table()).has_value());
    CY_REQUIRE(ground.create(fixture.device(), fixture.pipelines(), fixture.table()).has_value());

    // From one layer to the most a region has: the buffer is made for it.
    layered::SurfaceRegion region;
    region.map_edge = 4;
    region.metres = 16.0F;
    const layered::SurfaceLayer layers[layered::kMaxRegionLayers];
    cy::Array<u32> full(cy::system_allocator(cy::MemoryDomain::Gpu));
    CY_REQUIRE(
        layered::pack_layer_table(region, cy::Span<const layered::SurfaceLayer>(layers), full)
            .has_value());
    CY_CHECK(ground.set_table(full.span()).has_value());
    CY_CHECK(!ground.set_table(full.span().subspan(0, 3)).has_value());
    CY_CHECK(ground.ready());
}

CY_TEST_CASE("layered ground: a mesh meets a ground whose table has heights, and no other") {
    Fixture fixture;
    CY_REQUIRE(fixture.build());
    layered::LayeredGround ground;
    pipeline::DrawPipelineSelection untouched;
    CY_CHECK(!ground.select_standing(untouched));
    CY_REQUIRE(ground.create(fixture.device(), fixture.pipelines(), fixture.table()).has_value());
    CY_CHECK(!ground.select_standing(untouched));
    CY_CHECK(untouched.pipeline.is_null());

    // Heights enough that the table is larger than one of layers alone can be.
    const std::vector<cy::u16> heights(cy::usize{65} * 65U, cy::u16{7});
    const auto table_of = [&](u32 features, u32 edge) {
        layered::SurfaceRegion region;
        region.map_edge = 4;
        region.metres = 16.0F;
        region.features = features;
        region.ground.edge = edge;
        region.ground.samples = cy::Span<const cy::u16>(heights.data(), cy::usize{edge} * edge);
        const layered::SurfaceLayer layer;
        cy::Array<u32> table(cy::system_allocator(cy::MemoryDomain::Gpu));
        CY_REQUIRE(layered::pack_layer_table(
                       region, cy::Span<const layered::SurfaceLayer>(&layer, 1), table)
                       .has_value());
        return table;
    };
    const u32 medium = layered::ground_tier_features(GroundTier::Medium);
    const cy::Array<u32> tall = table_of(medium, 33);
    CY_REQUIRE(ground.create(fixture.device(), fixture.pipelines(), tall.span()).has_value());
    ground.place(1, Vec3{});
    pipeline::DrawPipelineSelection terrain;
    pipeline::DrawPipelineSelection standing;
    ground.select(terrain);
    CY_REQUIRE(ground.select_standing(standing));
    CY_CHECK(!standing.pipeline.is_null());
    CY_CHECK(!(standing.pipeline == terrain.pipeline));
    CY_CHECK(standing.material_set == terrain.material_set);

    // More heights than the buffer was made for are refused, and the ground keeps its own; the low
    // tier's table is taken, and meets nothing.
    CY_CHECK(!ground.set_table(table_of(medium, 65).span()).has_value());
    CY_CHECK(ground.select_standing(standing));
    CY_CHECK(ground.set_table(table_of(layered::ground_tier_features(GroundTier::Low), 33).span())
                 .has_value());
    CY_CHECK(!ground.select_standing(standing));
}
