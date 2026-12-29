// SPDX-License-Identifier: MIT
// The grid a frame's fog keeps of the caches' light (media_volume.h), over rooms whose answer is
// known: a closed one that glows and bounces, an open sky, and one with a lamp and no sky.

#include <cy/test/test.h>

#include <cy/rendering/gi/media_volume.h>
#include <cy/rendering/gi/system.h>

#include "rooms.h"
#include "support.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

using cy::Aabb;
using cy::f32;
using cy::u32;
using cy::u64;
using cy::usize;
using cy::Vec3;
using namespace cy::rendering::gi;  // NOLINT(google-build-using-namespace)

constexpr Vec3 kNight{0.0F, 0.0F, 0.0F};

[[nodiscard]] SkyTerm even_sky(Vec3 radiance) noexcept {
    SkyTerm sky;
    sky.zenith = radiance;
    sky.horizon = radiance;
    sky.ground = radiance;
    sky.intensity = 1.0F;
    return sky;
}

/// The room of rooms.h with probes a metre apart, under `sky`.
[[nodiscard]] IlluminationSettings fine(Vec3 sky) noexcept {
    IlluminationSettings settings = gi_support::room_settings();
    settings.probes.base_spacing_metres = 1.0F;
    settings.probes.half_extent_probes = 4;
    settings.sky = even_sky(sky);
    // As the editor and a game light their worlds: what a card bounces does not need a probe by it.
    settings.surface_bounce = SurfaceBounce::Cards;
    settings.card_gather.max_distance_metres = settings.max_ray_distance_metres;
    return settings;
}

[[nodiscard]] Vec3 position_of(const MediaVolume& volume, usize index) noexcept {
    const usize x = index % volume.dimension(0);
    const usize y = (index / volume.dimension(0)) % volume.dimension(1);
    const usize z = index / (static_cast<usize>(volume.dimension(0)) * volume.dimension(1));
    return volume.origin() +
           (Vec3{static_cast<f32>(x), static_cast<f32>(y), static_cast<f32>(z)} * volume.spacing());
}

/// The points at least `margin` from the room's walls.
[[nodiscard]] std::vector<usize> inside(const MediaVolume& volume, f32 margin) {
    const usize count =
        static_cast<usize>(volume.dimension(0)) * volume.dimension(1) * volume.dimension(2);
    std::vector<usize> out;
    for (usize index = 0; index < count; ++index) {
        const Vec3 at = position_of(volume, index);
        if (std::fabs(at.x) < gi_support::kRoomX - margin &&
            std::fabs(at.y) < gi_support::kRoomY - margin &&
            std::fabs(at.z) < gi_support::kRoomZ - margin) {
            out.push_back(index);
        }
    }
    CY_REQUIRE(out.size() > 50U);
    return out;
}

/// Something stands between any two points, or nothing does.
class Between final : public Occluder {
public:
    explicit Between(bool there) noexcept : there_(there) {}
    [[nodiscard]] bool occluded(Vec3 /*from*/, Vec3 /*to*/) const noexcept override {
        return there_;
    }

private:
    bool there_;
};

/// The points from `nearest` to `farthest` outside of the room's box, along one axis or more.
[[nodiscard]] std::vector<usize> outside(const MediaVolume& volume, f32 nearest, f32 farthest) {
    const usize count =
        static_cast<usize>(volume.dimension(0)) * volume.dimension(1) * volume.dimension(2);
    std::vector<usize> out;
    for (usize index = 0; index < count; ++index) {
        const Vec3 at = position_of(volume, index);
        const f32 beyond =
            std::max({std::fabs(at.x) - gi_support::kRoomX, std::fabs(at.y) - gi_support::kRoomY,
                      std::fabs(at.z) - gi_support::kRoomZ});
        if (beyond > nearest && beyond < farthest) {
            out.push_back(index);
        }
    }
    CY_REQUIRE(out.size() > 50U);
    return out;
}

[[nodiscard]] Vec3 mean_over(cy::Span<const Vec3> light, const std::vector<usize>& points) {
    Vec3 sum{};
    for (const usize index : points) {
        sum = sum + light[index];
    }
    return sum / static_cast<f32>(points.size());
}

/// The farthest any channel of a point is from `wanted`, as a share of it.
[[nodiscard]] f32 worst_from(cy::Span<const Vec3> light, const std::vector<usize>& points,
                             Vec3 wanted) {
    f32 worst = 0.0F;
    for (const usize index : points) {
        for (u32 channel = 0; channel < 3U; ++channel) {
            worst = std::max(worst,
                             std::fabs(light[index][channel] - wanted[channel]) / wanted[channel]);
        }
    }
    return worst;
}

/// Every wall of the closed room sends `emission` and returns `albedo` of what it receives.
void make_furnace(gi_rooms::LitRoom& room, Vec3 albedo, Vec3 emission) {
    for (Surfel& card : room.surfels) {
        card.albedo = albedo;
        card.emission = emission;
    }
    room.lights.clear();
    const EmitterRule kept{kAnyEmitter, kAnyEmitter, EmitterOverride::CacheOnly};
    CY_REQUIRE(room.system.set_emitter_rules({&kept, 1}, 0).has_value());
    room.system.evict_cell(1, 0);
    CY_REQUIRE(room.system
                   .ingest_cell(1, gi_rooms::LitRoom::bounds(),
                                {room.surfels.data(), room.surfels.size()}, 0)
                   .has_value());
}

}  // namespace

CY_TEST_CASE("a closed room that glows holds the light of all its bounces, once") {
    // Of every wall's light, `albedo` comes back: L = E + aL, so L = E / (1 - a) in every place and
    // direction, and so is a medium's mean. The frame's ambient light is another and gets in
    // nowhere.
    gi_rooms::LitRoom room(false, fine(kNight));
    const Vec3 albedo{0.5F, 0.25F, 0.75F};
    const Vec3 emission{1.0F, 0.6F, 0.2F};
    make_furnace(room, albedo, emission);
    (void)room.converge(1, 30);
    MediaVolume volume;
    CY_REQUIRE(volume.build(room.system, gi_rooms::LitRoom::bounds(), {}).has_value());
    const Vec3 wanted{emission.x / (1.0F - albedo.x), emission.y / (1.0F - albedo.y),
                      emission.z / (1.0F - albedo.z)};
    const std::vector<usize> points = inside(volume, 0.5F);
    const cy::Span<const Vec3> light = volume.light(Vec3{9.0F, 9.0F, 9.0F});
    const Vec3 mean = mean_over(light, points);
    const f32 worst = worst_from(light, points, wanted);
    std::printf("furnace: %zu points, mean %.4f %.4f %.4f of %.4f %.4f %.4f, worst %.4f\n",
                points.size(), static_cast<double>(mean.x), static_cast<double>(mean.y),
                static_cast<double>(mean.z), static_cast<double>(wanted.x),
                static_cast<double>(wanted.y), static_cast<double>(wanted.z),
                static_cast<double>(worst));
    CY_CHECK_LT(worst, 0.05F);

    // A probe is asked only when nothing stands before it.
    Vec3 answer{};
    CY_CHECK(room.system.radiance().sample_medium(Vec3{}, Between(false), answer));
    CY_CHECK_NEAR(answer.x, wanted.x, 0.05F);
    CY_CHECK(!room.system.radiance().sample_medium(Vec3{}, Between(true), answer));

    // Behind the walls, which are over a metre thick, it is night.
    const Aabb room_box = gi_rooms::LitRoom::bounds();
    const Vec3 margin{1.5F, 1.5F, 1.5F};
    const Aabb around = Aabb::from_min_max(room_box.min - margin, room_box.max + margin);
    MediaVolume wide;
    CY_REQUIRE(wide.build(room.system, around, {}).has_value());
    const std::vector<usize> without = outside(wide, 1.4F, 2.5F);
    const f32 leaked = mean_over(wide.light(kNight), without).x;
    std::printf("behind the walls: %zu points, %.4f of %.4f\n", without.size(),
                static_cast<double>(leaked), static_cast<double>(wanted.x));
    CY_CHECK_LT(leaked, 0.05F * wanted.x);
}

CY_TEST_CASE("under an open sky the grid is the frame's ambient light, whatever the caches' sky") {
    IlluminationSettings settings = fine(Vec3{0.4F, 0.5F, 0.6F});
    IlluminationSystem system;
    CY_REQUIRE(system.configure(settings).has_value());
    FrameContext context;
    context.frame = 1;
    (void)system.advance_to_convergence(context, 0.99F, 4);
    MediaVolume volume;
    CY_REQUIRE(volume
                   .build(system,
                          Aabb::from_min_max(Vec3{-4.0F, -2.0F, -4.0F}, Vec3{4.0F, 2.0F, 4.0F}), {})
                   .has_value());
    for (const Vec3 ambient : {Vec3{0.4F, 0.5F, 0.6F}, Vec3{2.0F, 1.0F, 0.1F}, kNight}) {
        for (const Vec3 light : volume.light(ambient)) {
            CY_CHECK_LT(cy::length(light - ambient), 1.0e-4F);
        }
    }
}

CY_TEST_CASE("a closed room with a lamp gets none of the frame's ambient light") {
    // It is bright, which says nothing of whether it sees the sky.
    const Vec3 sky{0.5F, 0.5F, 0.5F};
    gi_rooms::LitRoom room(false, fine(sky));
    (void)room.converge();
    MediaVolume volume;
    CY_REQUIRE(volume.build(room.system, gi_rooms::LitRoom::bounds(), {}).has_value());
    const std::vector<usize> points = inside(volume, 0.5F);
    const Vec3 dim = mean_over(volume.light(sky), points);
    const Vec3 day = mean_over(volume.light(sky * 20.0F), points);
    std::printf("lamp room: %.4f under its sky, %.4f under one twenty times as bright\n",
                static_cast<double>(dim.y), static_cast<double>(day.y));
    CY_CHECK_GT(dim.y, 0.1F);
    CY_CHECK_LT(std::fabs(day.y - dim.y), 0.01F * dim.y);
}

CY_TEST_CASE("a grid nothing happens to stands still, and a lamp that goes out leaves it") {
    // The suites' coarse probes, which are what two hundred frames are cheap with, and the
    // noisiest: each answer is of a few of them, and each of those of sixteen rays.
    IlluminationSettings coarse = gi_support::room_settings();
    coarse.sky = even_sky(kNight);
    gi_rooms::LitRoom room(false, coarse);
    u64 frame = room.converge();
    MediaVolume volume;
    CY_REQUIRE(volume.build(room.system, gi_rooms::LitRoom::bounds(), {}).has_value());
    const std::vector<usize> points = inside(volume, 0.5F);
    const auto step = [&] {
        (void)room.system.update(room.context(frame++));
        volume.update(room.system);
        return volume.light(kNight);
    };
    const f32 lit = mean_over(volume.light(kNight), points).y;
    for (u32 index = 0; index < 70U; ++index) {
        (void)step();
    }
    // More than this a frame and the fog's history takes it for a change.
    constexpr f32 kRounding = 0.0015F;
    constexpr u32 kWatched = 20;
    std::vector<f32> before(points.size(), 0.0F);
    u32 moved = 0;
    f32 farthest = 0.0F;
    for (u32 index = 0; index <= kWatched; ++index) {
        const cy::Span<const Vec3> light = step();
        for (usize point = 0; point < points.size(); ++point) {
            const f32 now = light[points[point]].y;
            const f32 change = std::fabs(now - before[point]) / std::max(now, 1.0e-6F);
            if (index > 0U) {
                moved += change > kRounding ? 1U : 0U;
                farthest = std::max(farthest, change);
            }
            before[point] = now;
        }
    }
    const f32 share =
        static_cast<f32>(moved) / static_cast<f32>(kWatched * static_cast<u32>(points.size()));
    CY_CHECK_LT(share, 0.15F);
    CY_CHECK_LT(farthest, 0.03F);
    CY_CHECK_LT(std::fabs(mean_over(volume.light(kNight), points).y - lit), 0.1F * lit);

    room.lights.clear();
    room.system.scene().invalidate(gi_rooms::LitRoom::bounds(), InvalidationCause::LightChanged, 1,
                                   frame);
    f32 left = lit;
    f32 largest = 0.0F;
    u32 frames = 0;
    for (; frames < 120U && left > 0.01F * lit; ++frames) {
        const f32 now = mean_over(step(), points).y;
        largest = std::max(largest, (left - now) / lit);
        left = now;
    }
    std::printf(
        "standing still, %.4f of the points move in a frame, by %.4f at most; the lamp's "
        "light is gone in %u frames, by %.4f of it a frame at most\n",
        static_cast<double>(share), static_cast<double>(farthest), frames,
        static_cast<double>(largest));
    CY_CHECK_LT(left, 0.01F * lit);
    CY_CHECK_LT(largest, 0.13F);
}

CY_TEST_CASE("a volume's share of the light is the fog's at once, and exactly") {
    IlluminationSettings settings = gi_support::room_settings();
    settings.sky = even_sky(kNight);
    gi_rooms::LitRoom room(false, settings);
    (void)room.converge();
    MediaVolumeSettings small;
    small.max_points = 1200;
    MediaVolume volume;
    CY_REQUIRE(volume.build(room.system, gi_rooms::LitRoom::bounds(), small).has_value());
    const std::vector<usize> points = inside(volume, 0.5F);
    const f32 whole = mean_over(volume.light(kNight), points).y;

    GiVolume dim;
    dim.bounds = gi_rooms::LitRoom::bounds();
    dim.sets = gi_volume_bit(GiVolumeParameter::DiffuseIntensity);
    dim.diffuse_intensity = 0.25F;
    CY_REQUIRE(room.system.set_volumes(cy::Span<const GiVolume>(&dim, 1)).has_value());
    // Nothing in the caches is changed by it, and none of them has to be asked.
    MediaVolume again;
    CY_REQUIRE(again.build(room.system, gi_rooms::LitRoom::bounds(), small).has_value());
    CY_CHECK_NEAR(mean_over(again.light(kNight), points).y, 0.25F * whole, 1.0e-4F * whole);
    // Five hundred points a frame are told.
    for (u32 frame = 0; frame < 3U; ++frame) {
        volume.update(room.system);
    }
    CY_CHECK_NEAR(mean_over(volume.light(kNight), points).y, 0.25F * whole, 0.01F * whole);
}

CY_TEST_CASE("what no probe reaches is lit by rays of its own, as a probe there would be") {
    gi_rooms::LitRoom near_room(false, fine(kNight));
    (void)near_room.converge();
    MediaVolume near_volume;
    CY_REQUIRE(near_volume.build(near_room.system, gi_rooms::LitRoom::bounds(), {}).has_value());
    // The same room with its few probes at one end.
    IlluminationSettings few = fine(kNight);
    few.probes.half_extent_probes = 1;
    gi_rooms::LitRoom far_room(false, few);
    FrameContext context = far_room.context(1);
    context.camera = Vec3{0.0F, 0.0F, -3.0F};
    (void)far_room.system.advance_to_convergence(context, 0.99F, 12);
    MediaVolume far_volume;
    CY_REQUIRE(far_volume.build(far_room.system, gi_rooms::LitRoom::bounds(), {}).has_value());
    CY_CHECK_GT(far_volume.rayed(), near_volume.rayed());
    std::vector<usize> points = inside(near_volume, 0.5F);
    std::erase_if(points, [&](usize index) { return position_of(near_volume, index).z < 0.0F; });
    const f32 probed = mean_over(near_volume.light(kNight), points).y;
    const f32 rayed = mean_over(far_volume.light(kNight), points).y;
    std::printf("the far half: %.4f by probes, %.4f by rays of its own\n",
                static_cast<double>(probed), static_cast<double>(rayed));
    CY_CHECK_LT(std::fabs(probed - rayed), 0.15F * probed);
}

CY_TEST_CASE("the grid has room for any box and is refused what is none") {
    gi_rooms::LitRoom room;
    MediaVolume volume;
    MediaVolumeSettings few;
    few.max_points = 512;
    for (const Vec3 size :
         {Vec3{0.0F, 0.0F, 0.0F}, Vec3{300.0F, 4.0F, 300.0F}, Vec3{0.1F, 900.0F, 0.1F}}) {
        CY_REQUIRE(
            volume.build(room.system, Aabb::from_center_extents(Vec3{}, size), few).has_value());
        const u32 points = volume.dimension(0) * volume.dimension(1) * volume.dimension(2);
        CY_CHECK_LE(points, few.max_points);
        CY_CHECK_EQ(volume.light(Vec3{}).size(), points);
        for (u32 axis = 0; axis < 3; ++axis) {
            CY_CHECK_LT(volume.origin()[axis], -size[axis]);
            CY_CHECK_GT(volume.origin()[axis] +
                            (static_cast<f32>(volume.dimension(axis) - 1U) * volume.spacing()),
                        size[axis]);
        }
    }
    CY_CHECK_FALSE(volume.build(room.system, Aabb::empty(), few).has_value());
    CY_CHECK(volume.empty());
    few.max_points = 8;
    CY_CHECK_FALSE(volume.build(room.system, gi_rooms::LitRoom::bounds(), few).has_value());
}
