// SPDX-License-Identifier: MIT
// What a point or a spot light adds to the fog, on the processor. `unit.rendering_fog`.
#include <cy/core/math/projection.h>
#include <cy/rendering/fog/lamps.h>
#include <cy/rendering/fog/volume.h>
#include <cy/test/test.h>

#include <cmath>
#include <vector>

using namespace cy::rendering;
using namespace cy::rendering::fog;
using cy::f32;
using cy::Mat4;
using cy::u32;
using cy::usize;
using cy::Vec3;
using cy::Vec4;

namespace {

/// A spot at (0, 4, 0) shining straight down, 30 degrees to each side, ten metres.
GpuLight ceiling_spot() {
    GpuLight lamp{};
    lamp.kind = kGpuLightSpot;
    lamp.position_relative_to_camera[1] = 4.0F;
    lamp.direction[1] = -1.0F;
    lamp.range = 10.0F;
    lamp.intensity = 100.0F;
    for (f32& channel : lamp.color) {
        channel = 1.0F;
    }
    // One at 20 degrees from the axis and zero at 30.
    const f32 inner = std::cos(0.34906585F);
    const f32 outer = std::cos(0.52359878F);
    lamp.spot_scale = 1.0F / (inner - outer);
    lamp.spot_bias = -outer * lamp.spot_scale;
    lamp.shadow_slot = 0xFFFFFFFFU;
    return lamp;
}

MediumSample haze() {
    MediumSample medium;
    medium.extinction = 0.1F;
    medium.scattering = Vec3{0.1F, 0.1F, 0.1F};
    return medium;
}

FogStretch level_at(Vec3 middle) {
    return FogStretch{middle, Vec3{0.0F, 0.0F, -1.0F}, 0.2F, kFogLampRadius};
}

}  // namespace

CY_TEST_CASE("a stretch's inverse square is the mean over it, wherever the lamp is") {
    // Beside the middle, past either end, on the ray itself and far off: against 2000 points.
    for (const Vec3 towards : {Vec3{0.5F, 0.0F, 0.0F}, Vec3{0.2F, 0.1F, -3.0F},
                               Vec3{0.0F, 1.0F, 2.6F}, Vec3{30.0F, 5.0F, -8.0F}}) {
        const FogStretch stretch{Vec3{}, Vec3{0.0F, 0.0F, -1.0F}, 4.0F, kFogLampRadius};
        f32 sum = 0.0F;
        constexpr u32 kPoints = 2000;
        for (u32 at = 0; at < kPoints; ++at) {
            const f32 along = (((static_cast<f32>(at) + 0.5F) / kPoints) - 0.5F) * 4.0F;
            const Vec3 offset = towards - (stretch.direction * along);
            sum += 1.0F / dot(offset, offset);
        }
        const f32 mean = sum / kPoints;
        CY_CHECK_NEAR(mean_inverse_square(towards, stretch), mean, mean * 2e-3F);
    }
    // A lamp on the ray is as near as its size lets it be, and a stretch of nothing is a point.
    const FogStretch through{Vec3{}, Vec3{0.0F, 0.0F, -1.0F}, 4.0F, 0.5F};
    CY_CHECK_LT(mean_inverse_square(Vec3{}, through), 4.0F);
    const FogStretch nothing{Vec3{}, Vec3{0.0F, 0.0F, -1.0F}, 0.0F, kFogLampRadius};
    CY_CHECK_NEAR(mean_inverse_square(Vec3{2.0F, 0.0F, 0.0F}, nothing), 0.25F, 1e-4F);
}

CY_TEST_CASE("the fog takes points, spots and emitters, inside their cones and ranges") {
    GpuLight lamp = ceiling_spot();
    FogLamps lamps;
    lamps.lights = {&lamp, 1};
    const auto light = [&](Vec3 at) { return fog_lamp_light(lamps, haze(), level_at(at)).x; };
    // 100 cd at 4 m through the window of a 10 m range, a tenth of it scattered in every direction
    // alike.
    const f32 window = (1.0F - 0.0256F) * (1.0F - 0.0256F);
    CY_CHECK_NEAR(light(Vec3{}), 100.0F / 16.0F * window * 0.1F * 0.07957747F, 1e-4F);
    CY_CHECK_EQ(light(Vec3{2.5F, 0.0F, 0.0F}), 0.0F);   // 32 degrees off its axis
    CY_CHECK_EQ(light(Vec3{0.0F, 5.0F, 0.0F}), 0.0F);   // behind it
    CY_CHECK_EQ(light(Vec3{0.0F, -6.5F, 0.0F}), 0.0F);  // past its range
    lamp.kind = kGpuLightPoint;
    CY_CHECK_GT(light(Vec3{2.5F, 0.0F, 0.0F}), 0.0F);
    CY_CHECK_GT(light(Vec3{0.0F, 5.0F, 0.0F}), 0.0F);
    lamp.kind = kGpuLightDirectional;
    CY_CHECK_EQ(light(Vec3{}), 0.0F);
    CY_CHECK(fog_takes_light(kGpuLightEmitter));
    CY_CHECK_FALSE(fog_takes_light(kGpuLightDirectional));
}

CY_TEST_CASE("a spot's shadow is read from its own tile, and no slot is no shadow") {
    // Two tiles of four texels side by side: the first is empty, the second has a roof two metres
    // under the lamp.
    std::vector<f32> atlas(usize{8} * 4U, 0.0F);
    const Vec3 at{0.0F, 4.0F, 0.0F};
    const Mat4 clip = cy::perspective_reversed_z(1.2F, 1.0F, 0.1F, 10.0F) *
                      cy::look_at(at, Vec3{}, Vec3{0.0F, 0.0F, 1.0F});
    FogLamps lamps;
    lamps.atlas = atlas;
    lamps.atlas_width = 8;
    lamps.shadow_count = 2;
    for (u32 tile = 0; tile < 2U; ++tile) {
        lamps.shadows[tile].relative_to_uv = shadow_uv_rows(clip, true);
        lamps.shadows[tile].x = tile * 4U;
        lamps.shadows[tile].size = 4;
    }
    const Vec4 roof = clip * Vec4{0.0F, 2.0F, 0.0F, 1.0F};
    for (usize row = 0; row < 4U; ++row) {
        for (usize column = 4; column < 8U; ++column) {
            atlas[(row * 8U) + column] = roof.z / roof.w;
        }
    }
    GpuLight lamp = ceiling_spot();
    const auto lit = [&](u32 slot, Vec3 point) {
        lamp.shadow_slot = slot;
        return fog_lamp_visibility(lamps, lamp, point);
    };
    const Vec3 below{0.1F, 1.0F, 0.0F};
    CY_CHECK_EQ(lit(1, below), 0.0F);
    CY_CHECK_EQ(lit(1, Vec3{0.1F, 3.0F, 0.0F}), 1.0F);  // between the lamp and the roof
    CY_CHECK_EQ(lit(0, below), 1.0F);
    CY_CHECK_EQ(lit(0xFFFFFFFFU, below), 1.0F);
    lamps.shadow_count = 1;
    CY_CHECK_EQ(lit(1, below), 1.0F);  // a slot the frame does not have
}

CY_TEST_CASE("a point lamp's shadow is read from the face the place is on") {
    // Six tiles of sixteen texels. Two metres from the lamp, towards +x and towards -z, a screen.
    constexpr u32 kSide = 16;
    std::vector<f32> atlas(usize{3U * kSide} * (2U * kSide), 0.0F);
    GpuLight lamp{};
    lamp.kind = kGpuLightPoint;
    lamp.position_relative_to_camera[1] = 4.0F;
    lamp.range = 10.0F;
    lamp.shadow_slot = 1;
    const f32 screen = (kFogPointNear / (10.0F - kFogPointNear)) * ((10.0F / 2.0F) - 1.0F);
    for (const u32 face : {0U, 5U}) {
        for (u32 texel = 0; texel < kSide * kSide; ++texel) {
            const u32 column = ((face % 3U) * kSide) + (texel % kSide);
            const u32 row = ((face / 3U) * kSide) + (texel / kSide);
            atlas[(usize{row} * 3U * kSide) + column] = screen;
        }
    }
    FogLamps lamps;
    lamps.atlas = atlas;
    lamps.atlas_width = 3U * kSide;
    lamps.points[1] = FogPointShadow{0, 0, kSide, 1.0F};
    lamps.point_count = 2;
    const auto lit = [&](Vec3 from) {
        return fog_lamp_visibility(lamps, lamp, Vec3{0.0F, 4.0F, 0.0F} + from);
    };
    CY_CHECK_EQ(lit(Vec3{3.0F, 1.0F, -1.0F}), 0.0F);
    CY_CHECK_EQ(lit(Vec3{1.0F, -1.0F, -3.0F}), 0.0F);
    CY_CHECK_EQ(lit(Vec3{1.5F, 0.2F, 0.0F}), 1.0F);  // before the screen
    for (const Vec3 clear : {Vec3{-3.0F, 1.0F, 1.0F}, Vec3{0.0F, 3.0F, 1.0F},
                             Vec3{1.0F, -3.0F, 1.0F}, Vec3{1.0F, 1.0F, 3.0F}}) {
        CY_CHECK_EQ(lit(clear), 1.0F);
    }
    // As much of it as the lamp has of its shadow, and none for a cell that nobody has.
    lamps.points[1].strength = 0.25F;
    CY_CHECK_NEAR(lit(Vec3{3.0F, 1.0F, -1.0F}), 0.75F, 1e-6F);
    lamps.points[1].size = 0;
    CY_CHECK_EQ(lit(Vec3{3.0F, 1.0F, -1.0F}), 1.0F);
    lamps.points[1].size = kSide;
    lamps.point_count = 1;
    CY_CHECK_EQ(lit(Vec3{3.0F, 1.0F, -1.0F}), 1.0F);
}

CY_TEST_CASE("the packed lamps never let a froxel walk past the most it takes") {
    FogLamps lamps;
    lamps.grid.max_elements_per_cluster = 1000;
    lamps.shadow_count = 50;
    lamps.header_count = 7;
    lamps.index_count = 9;
    std::vector<Vec4> words(kFogLampWords);
    pack_fog_lamps(lamps, {words.data(), words.size()});
    CY_CHECK_EQ(words[0].y, static_cast<f32>(kMaxFogLampShadows));
    CY_CHECK_EQ(words[0].z, static_cast<f32>(kMaxFogLampsPerFroxel));
    CY_CHECK_EQ(words[3].x, 7.0F);
    CY_CHECK_EQ(words[3].y, 9.0F);
    lamps.grid.max_elements_per_cluster = 16;
    pack_fog_lamps(lamps, {words.data(), words.size()});
    CY_CHECK_EQ(words[0].z, 16.0F);
    // The point lamps' cells follow the spots', whether or not there are any spots.
    lamps.point_count = 90;
    lamps.points[31] = FogPointShadow{768, 512, 256, 0.5F};
    pack_fog_lamps(lamps, {words.data(), words.size()});
    CY_CHECK_EQ(words[3].z, static_cast<f32>(kMaxFogPointShadows));
    CY_CHECK_EQ(words.back().x, 768.0F);
    CY_CHECK_EQ(words.back().y, 512.0F);
    CY_CHECK_EQ(words.back().z, 256.0F);
    CY_CHECK_EQ(words.back().w, 0.5F);
}
