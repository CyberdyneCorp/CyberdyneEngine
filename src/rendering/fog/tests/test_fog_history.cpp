// SPDX-License-Identifier: MIT
// What a froxel keeps from the frames before it, on the processor. `unit.rendering_fog`.
#include <cy/core/math/projection.h>
#include <cy/rendering/fog/history.h>
#include <cy/rendering/post/quality.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace cy::rendering;
using namespace cy::rendering::fog;
using cy::f32;
using cy::Span;
using cy::u32;
using cy::Vec3;

namespace {

GpuLight lamp_at(Vec3 place, u32 kind = kGpuLightPoint) {
    GpuLight lamp{};
    lamp.kind = kind;
    lamp.position_relative_to_camera[0] = place.x;
    lamp.position_relative_to_camera[1] = place.y;
    lamp.position_relative_to_camera[2] = place.z;
    lamp.range = 5.0F;
    lamp.intensity = 10.0F;
    // A cone whose edge is at sixty degrees.
    lamp.spot_scale = 4.0F;
    lamp.spot_bias = -2.0F;
    return lamp;
}

/// Lamps in the world, as a camera at `eye` has them.
std::vector<GpuLight> seen_from(std::vector<GpuLight> lamps, Vec3 eye) {
    for (GpuLight& lamp : lamps) {
        for (u32 axis = 0; axis < 3; ++axis) {
            lamp.position_relative_to_camera[axis] -= eye[axis];
        }
    }
    return lamps;
}

u32 changes_of(FogLampMemory& memory, const std::vector<GpuLight>& lamps, Vec3 eye,
               Span<FogLampChange> changes) {
    const auto count = memory.take(Span<const GpuLight>(lamps.data(), lamps.size()), eye, changes);
    CY_REQUIRE(count.has_value());
    return *count;
}

FogView view_from(Vec3 eye, f32 turned) {
    const Vec3 forward{std::sin(turned), 0.0F, -std::cos(turned)};
    return fog_view_from(cy::look_at(Vec3{}, forward, Vec3{0.0F, 1.0F, 0.0F}), 0.9F, 1.5F, Vec3{},
                         eye);
}

}  // namespace

CY_TEST_CASE(
    "a froxel in a still view is the mean of all its samples, and of few when it changes") {
    FogHistoryStep still{0.0F, 0.0F};
    // Sixteen places over and over, one of which finds the lamp.
    for (u32 frame = 0; frame < 256; ++frame) {
        still = fog_history_step(still, frame % 16U == 0U ? 16.0F : 0.0F, 0.5F, 0.0F, true);
    }
    CY_CHECK_NEAR(still.value, 1.0F, 1.0e-3F);
    CY_CHECK_NEAR(still.count, 256.0F, 1.0e-3F);
    CY_CHECK_NEAR(fog_history_step(still, 1.0F, 1.0F, 0.0F, false).count, kFogHistoryMovingFrames,
                  1.0e-3F);
    // One that grows by a hundredth a frame is never behind by more than the lag it is allowed.
    FogHistoryStep growing{1.0F, 200.0F};
    f32 now = 1.0F;
    for (u32 frame = 0; frame < 200; ++frame) {
        const f32 last = now;
        now *= 1.01F;
        growing = fog_history_step(growing, now, now, (now - last) / now, true);
    }
    CY_CHECK(growing.value > now * (1.0F - kFogHistoryLag));
}

CY_TEST_CASE("a probe that jumped replaces what was kept, at once") {
    const Vec3 lit = fog_probe_of(Vec3{4.0F, 2.0F, 1.0F}, 0.1F);
    const Vec3 dark = fog_probe_of(Vec3{0.1F, 0.1F, 0.1F}, 0.1F);
    CY_CHECK_EQ(fog_history_change(lit, lit, lit), 0.0F);
    CY_CHECK(fog_history_change(dark, lit, lit) > 0.9F);
    CY_CHECK(fog_history_change(lit, dark, dark) > 0.9F);
    // Between what two froxels held is no change, for a camera that moved.
    CY_CHECK_EQ(fog_history_change((lit + dark) * 0.5F, dark, lit), 0.0F);
    // Red for blue, with the same sum.
    CY_CHECK(fog_history_change(fog_probe_of(Vec3{4.0F, 0.0F, 1.0F}, 0.1F),
                                fog_probe_of(Vec3{1.0F, 0.0F, 4.0F}, 0.1F),
                                fog_probe_of(Vec3{1.0F, 0.0F, 4.0F}, 0.1F)) > 0.5F);
    const FogHistoryStep jumped =
        fog_history_step(FogHistoryStep{4.0F, 200.0F}, 0.3F, 0.1F, 0.9F, true);
    CY_CHECK_NEAR(jumped.value, 0.1F, 1.0e-6F);
    CY_CHECK_EQ(jumped.count, 1.0F);
}

CY_TEST_CASE("a froxel finds itself in last frame's volume where the world puts it") {
    const FroxelVolume volume = fog_settings_for(QualityLevel::Low, 60.0F).volume;
    FogHistoryView last;
    last.kept = true;
    last.near_plane = volume.near_plane;
    last.far_plane = volume.far_plane;
    last.view = view_from(Vec3{100.0F, 2.0F, -40.0F}, 0.2F);
    const FogView now = view_from(Vec3{100.4F, 2.1F, -40.6F}, 0.24F);
    // The middles of a few of last frame's froxels, put in the world and seen from this frame.
    for (const Vec3 cell : {Vec3{0.0F, 0.0F, 9.0F}, Vec3{50.0F, 20.0F, 0.0F},
                            Vec3{95.0F, 53.0F, 30.0F}, Vec3{31.0F, 40.0F, 47.0F}}) {
        const f32 along =
            std::pow((cell.z + 0.5F) / static_cast<f32>(volume.depth), volume.depth_exponent);
        const f32 depth = last.near_plane + ((last.far_plane - last.near_plane) * along);
        const f32 x = (((cell.x + 0.5F) / static_cast<f32>(volume.width)) * 2.0F) - 1.0F;
        const f32 y = (((cell.y + 0.5F) / static_cast<f32>(volume.height)) * 2.0F) - 1.0F;
        const Vec3 world =
            last.view.world_offset +
            ((last.view.forward + (last.view.right * (x * last.view.tan_half_fov_x)) +
              (last.view.up * (y * last.view.tan_half_fov_y))) *
             depth);
        Vec3 found;
        CY_REQUIRE(fog_history_coordinate(last, volume, now, world - now.world_offset, found));
        CY_CHECK(length(found - cell) < 0.02F);
    }
    Vec3 found;
    const Vec3 behind = last.view.world_offset - (last.view.forward * 3.0F) - now.world_offset;
    const Vec3 beside = last.view.world_offset + (last.view.forward * 5.0F) +
                        (last.view.right * 20.0F) - now.world_offset;
    const Vec3 beyond = last.view.world_offset + (last.view.forward * 61.0F) - now.world_offset;
    for (const Vec3 outside : {behind, beside, beyond}) {
        CY_CHECK(!fog_history_coordinate(last, volume, now, outside, found));
    }
}

CY_TEST_CASE("the lamps that are as they were are told from those that are not") {
    const std::vector<GpuLight> lamps{lamp_at(Vec3{1000.0F, 3.0F, 0.0F}),
                                      lamp_at(Vec3{1004.0F, 3.0F, 0.0F}, kGpuLightSpot),
                                      lamp_at(Vec3{1008.0F, 3.0F, 0.0F})};
    FogLampMemory memory;
    FogLampChange changes[8];
    CY_CHECK_EQ(changes_of(memory, seen_from(lamps, Vec3{}), Vec3{}, Span<FogLampChange>(changes)),
                3U);
    // A camera that walks, and a list in another order, are no change of the lamps'.
    Vec3 eye{998.7F, 1.7F, 9.1F};
    std::vector<GpuLight> turned{lamps[2], lamps[0], lamps[1]};
    for (u32 step = 0; step < 20; ++step) {
        eye += Vec3{0.0373F, 0.0011F, -0.0517F};
        CY_CHECK_EQ(changes_of(memory, seen_from(step % 2U == 0U ? lamps : turned, eye), eye,
                               Span<FogLampChange>(changes)),
                    0U);
    }
    // One goes out: where it was. One changes its colour: as it was and as it is.
    std::vector<GpuLight> fewer{lamps[0], lamps[1]};
    CY_CHECK_EQ(changes_of(memory, seen_from(fewer, eye), eye, Span<FogLampChange>(changes)), 1U);
    CY_CHECK(length(changes[0].relative + eye - Vec3{1008.0F, 3.0F, 0.0F}) < 0.01F);
    fewer[1].color[2] = 0.25F;
    CY_CHECK_EQ(changes_of(memory, seen_from(fewer, eye), eye, Span<FogLampChange>(changes)), 2U);
    // More of them than there is room to name are all counted.
    CY_CHECK_EQ(changes_of(memory, {}, eye, Span<FogLampChange>(changes, 1)), 2U);
}

CY_TEST_CASE("a lamp that creeps is seen to have moved") {
    FogLampMemory memory;
    FogLampChange changes[4];
    std::vector<GpuLight> lamps{lamp_at(Vec3{2.0F, 3.0F, 0.0F})};
    CY_CHECK_EQ(changes_of(memory, lamps, Vec3{}, Span<FogLampChange>(changes)), 1U);
    u32 seen = 0;
    for (u32 frame = 0; frame < 100; ++frame) {
        lamps[0].position_relative_to_camera[0] += 0.0005F;
        seen += changes_of(memory, lamps, Vec3{}, Span<FogLampChange>(changes)) != 0U ? 1U : 0U;
    }
    CY_CHECK(seen >= 15U);
}

CY_TEST_CASE("a changed lamp ends the history of what it reaches and of nothing else") {
    FogLampMemory memory;
    FogLampChange changes[2];
    const std::vector<GpuLight> lamps{lamp_at(Vec3{0.0F, 4.0F, 0.0F}, kGpuLightSpot)};
    CY_REQUIRE_EQ(changes_of(memory, lamps, Vec3{}, Span<FogLampChange>(changes)), 1U);
    const Span<const FogLampChange> changed(changes, 1);
    CY_CHECK(fog_lamp_changed(changed, Vec3{0.0F, 1.0F, 0.0F}, 0.1F));
    CY_CHECK(fog_lamp_changed(changed, Vec3{3.0F, 2.0F, 0.0F}, 0.1F));
    CY_CHECK(!fog_lamp_changed(changed, Vec3{0.0F, 6.0F, 0.0F}, 0.1F));
    CY_CHECK(!fog_lamp_changed(changed, Vec3{4.0F, 2.0F, 0.0F}, 0.1F));
    CY_CHECK(!fog_lamp_changed(changed, Vec3{0.0F, -1.5F, 0.0F}, 0.1F));
    // A froxel that reaches into the cone is of it.
    CY_CHECK(fog_lamp_changed(changed, Vec3{0.0F, -1.5F, 0.0F}, 0.6F));
}

CY_TEST_CASE("the history's words are what the march reads them as") {
    FogHistoryView last;
    last.kept = true;
    last.view = view_from(Vec3{3.0F, 0.0F, 0.0F}, 0.0F);
    last.near_plane = 0.5F;
    last.far_plane = 90.0F;
    const FogView now = view_from(Vec3{4.0F, 0.0F, 0.0F}, 0.0F);
    const FogLampChange change{Vec3{7.0F, 8.0F, 9.0F}, 5.0F, Vec3{0.0F, -1.0F, 0.0F}, 0.5F};
    FogConstants constants;
    pack_fog_history(last, now, Vec3{0.1F, 0.2F, 0.3F}, Span<const FogLampChange>(&change, 1),
                     constants);
    const cy::Vec4* words = constants.words + kFogHistoryBase;
    CY_CHECK_EQ(words[0].w, 1.0F);
    CY_CHECK(words[3] == cy::Vec4{1.0F, 0.0F, 0.0F, 0.0F});
    CY_CHECK(words[4] == cy::Vec4{0.1F, 0.2F, 0.3F, 1.0F});
    CY_CHECK_EQ(words[5].y, 90.0F);
    CY_CHECK(words[6] == cy::Vec4{7.0F, 8.0F, 9.0F, 5.0F});
    CY_CHECK_EQ(words[7].w, 0.5F);
}

CY_TEST_CASE("a froxel whose medium only thickens keeps its history, and another medium ends it") {
    CY_CHECK_EQ(fog_history_thicker(0.1F, 0.1F), 1.0F);
    // Rounding is no thickening: a froxel at rest is multiplied by nothing, however long.
    CY_CHECK_EQ(fog_history_thicker(0.10005F, 0.1F), 1.0F);
    CY_CHECK_NEAR(fog_history_thicker(0.11F, 0.1F), 1.1F, 1.0e-5F);
    CY_CHECK_EQ(fog_history_thicker(0.5F, 0.1F), 0.0F);
    CY_CHECK_EQ(fog_history_thicker(0.1F, 0.0F), 0.0F);
    CY_CHECK_EQ(fog_history_thicker(0.0F, 0.0F), 1.0F);
}
