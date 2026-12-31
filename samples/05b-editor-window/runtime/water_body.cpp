// SPDX-License-Identifier: MIT
// See water_body.h.

#include "water_body.h"

#include <cy/core/math/scalar.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>
#include <numbers>

namespace cy::sample::editor_window {
namespace {

using world::WaterParams;

constexpr u64 kSeed = 0x1A'4E'5E'ED'C0DEULL;

/// The ripples that a pixel has the time for: every second of the spectrum's.
constexpr u32 kDetailStride = 2;
/// Metres of water that its shore's foam reaches out over.
constexpr f32 kFoamBand = 0.35F;
/// Ripples longer or shorter than these draw no light on the bed that one could follow.
constexpr f32 kShortestCaustic = 0.3F;
constexpr f32 kLongestCaustic = 4.0F;

/// Metres of water that has waves as long as a river's.
constexpr f32 kRiverFetch = 150.0F;

/// Metres that a river's bed may be deeper than its points say: the ground is what it is.
constexpr f32 kBedUnsure = 1.5F;

/// The slope of a wave: how steep, and so how bright, it is.
[[nodiscard]] f32 slope_of(const water::WaveTrain& train) noexcept {
    return train.amplitude * 2.0F * std::numbers::pi_v<f32> / train.wavelength;
}

/// The waves that `sea` raises on so little water, as many as `out` has. Its spectrum has nearly
/// all of its slope about one length, and two or three plane waves that stand out of the rest are a
/// lattice: none is let stand out, and they come from more ways than the open sea's.
[[nodiscard]] u32 inland_ripples(const water::OceanParams& sea,
                                 Span<water::WaveTrain> out) noexcept {
    const u32 count = water::build_detail_trains(sea, kSeed, out);
    f32 slopes[world::kVisualRippleTrains] = {};
    std::ranges::transform(out.first(count), slopes, slope_of);
    std::ranges::sort(slopes, slopes + count);
    const f32 most = slopes[(count * 2) / 3];
    for (u32 index = 0; index < count; ++index) {
        water::WaveTrain& train = out[index];
        train.amplitude *= math::min(1.0F, most / math::max(slope_of(train), 1.0e-6F));
        const f32 turn = 0.9F * std::sin(static_cast<f32>(index) * 2.4F);
        const f32 x = train.dir_x;
        train.dir_x = (x * std::cos(turn)) - (train.dir_z * std::sin(turn));
        train.dir_z = (x * std::sin(turn)) + (train.dir_z * std::cos(turn));
    }
    return count;
}

/// The strongest focusers of light among `ripples`, longest first as it happens.
[[nodiscard]] u32 caustic_trains(Span<const water::WaveTrain> ripples,
                                 Span<water::WaveTrain> out) noexcept {
    u32 count = 0;
    for (usize index = ripples.size(); index-- > 0 && count < out.size();) {
        const water::WaveTrain& train = ripples[index];
        if (train.wavelength >= kShortestCaustic && train.wavelength <= kLongestCaustic) {
            out[count++] = train;
        }
    }
    return count;
}

/// The corners of a river from its left bank to its right. Its last tenth thins to nothing, so that
/// it has no edge where the ground is too low to be its bank.
struct Across {
    f32 share = 0.0F;
    f32 water = 1.0F;
};
constexpr Across kAcross[] = {{-1.0F, 0.0F}, {-0.9F, 1.0F}, {-0.45F, 1.0F}, {0.0F, 1.0F},
                              {0.45F, 1.0F}, {0.9F, 1.0F},  {1.0F, 0.0F}};

[[nodiscard]] WaterBody filled_with(const InlandWater& water) {
    WaterBody body;
    body.optics = inland_optics(water.clarity_metres, water.silt);
    body.ripples = water.ripples;
    body.foam = water.foam;
    body.caustic_strength = water.caustic_strength;
    return body;
}

void bound(WaterBody& body) {
    body.bounds = Aabb::empty();
    for (const WaterCorner& corner : body.corners) {
        body.bounds = merge(body.bounds, Aabb{corner.at, corner.at});
    }
}

/// The waves of running water: those that a wind raises on a lake that is wide enough for waves as
/// long as a river's, a stiffer one the faster it runs. They stand still in the river's pattern,
/// which is what runs.
[[nodiscard]] water::OceanParams running(const WaterBody& body) noexcept {
    AuthoredWindSettings along;
    along.authored = true;
    along.speed_mps = math::clamp(2.5F + (2.0F * body.pattern_speed), 2.5F, 9.0F);
    return inland_sea(along, kRiverFetch);
}

}  // namespace

WaterBody lake_body(const AuthoredLake& lake) {
    WaterBody body = filled_with(lake);
    body.identity = lake.identity;
    body.level = lake.centre.y;
    body.depth_metres = lake.depth_metres;
    body.reach_metres = 2.0F * math::min(lake.half_along, lake.half_across);
    std::vector<Vec3> outline;
    lake_outline(lake, outline);
    for (const Vec3 corner : outline) {
        body.corners.push_back({.at = corner});
    }
    for (u32 corner = 2; corner < body.corners.size(); ++corner) {
        body.triangles.insert(body.triangles.end(), {0U, corner - 1U, corner});
    }
    bound(body);
    return body;
}

WaterBody river_body(const AuthoredRiver& river, const std::vector<RiverStation>& course) {
    WaterBody body = filled_with(river);
    body.identity = river.identity;
    if (course.size() < 2) {
        return body;
    }
    const f32 share = 1.0F / static_cast<f32>(course.size());
    for (const RiverStation& station : course) {
        body.reach_metres += share * (station.left + station.right);
        // At the speed of most of its course a mark is as long as it is made.
        body.pattern_speed += share * station.speed;
        body.depth_metres = math::max(body.depth_metres, station.depth + kBedUnsure);
    }
    body.level = course.front().at.y;
    for (const RiverStation& station : course) {
        const Vec3 right{-station.along.z, 0.0F, station.along.x};
        for (const Across column : kAcross) {
            const f32 metres_right =
                column.share * (column.share < 0.0F ? station.left : station.right);
            WaterCorner corner;
            corner.at = station.at + (right * metres_right);
            corner.flow[0] = body.pattern_speed * station.travelled;
            corner.flow[1] = metres_right;
            corner.flow[2] = station.speed;
            corner.flow[3] = station.foam;
            corner.shape[0] = station.along.x;
            corner.shape[1] = station.along.z;
            corner.shape[2] = station.fall;
            corner.shape[3] = station.share * column.water;
            body.corners.push_back(corner);
        }
    }
    constexpr u32 kColumns = std::size(kAcross);
    for (u32 row = 0; row + 1 < course.size(); ++row) {
        for (u32 column = 0; column + 1 < kColumns; ++column) {
            const u32 at = (row * kColumns) + column;
            body.triangles.insert(body.triangles.end(), {at, at + 1, at + kColumns, at + 1,
                                                         at + kColumns + 1, at + kColumns});
        }
    }
    bound(body);
    return body;
}

SunWords sun_words(const rendering::fog::FogShadow& shadow) noexcept {
    SunWords words{};
    if (!shadow.enabled) {
        return words;
    }
    for (u32 row = 0; row < 4; ++row) {
        words[row] = shadow.relative_to_uv.row(row);
    }
    words[4] = Vec4{shadow.bias, static_cast<f32>(shadow.extent), 1.0F, 0.0F};
    words[5] = Vec4{static_cast<f32>(shadow.cascade_count), shadow.cascade_blend,
                    shadow.last_strength, static_cast<f32>(shadow.cascade_extent)};
    words[6] = Vec4{static_cast<f32>(shadow.x), static_cast<f32>(shadow.y), 0.0F, 0.0F};
    for (u32 index = 0; index < shadow.cascade_count; ++index) {
        const rendering::fog::FogShadowCascade& cascade = shadow.cascades[index];
        const usize at = 7 + (usize{index} * 2);
        words[at] = Vec4{cascade.scale, cascade.offset_u, cascade.offset_v, cascade.reach};
        words[at + 1] = Vec4{static_cast<f32>(cascade.x), static_cast<f32>(cascade.y), 0.0F, 0.0F};
    }
    return words;
}

Expected<WaterParams, Error> body_parameters(const WaterBody& body, const water::OceanParams& sea,
                                             const world::WaterView& view) noexcept {
    const bool runs = body.pattern_speed > 0.0F;
    water::OceanParams waves = runs ? running(body) : sea;
    if (!runs) {
        waves.fetch_km = inland_sea({}, body.reach_metres).fetch_km;
    }
    water::WaveTrain ripples[world::kVisualRippleTrains];
    const u32 built = inland_ripples(waves, Span<water::WaveTrain>(ripples));
    for (water::WaveTrain& train : ripples) {
        train.amplitude *= body.ripples;
    }
    water::WaveTrain bright[world::kCausticTrains];
    const u32 focusing = caustic_trains(Span<const water::WaveTrain>(ripples, built),
                                        Span<water::WaveTrain>(bright));
    world::WaterView seen = view;
    seen.level = body.level - static_cast<f32>(view.centre.y);
    seen.detail_trains = Span<const water::WaveTrain>(ripples, built);
    seen.significant_height = 0.0F;
    seen.choppiness = waves.choppiness;
    seen.detail_stride = kDetailStride;
    // The mesh is flat, however near: every wave is the pixel's.
    seen.mesh_near_cell_metres = 1.0e6F;
    world::WaterLook look;
    // The amount that draws the spectrum's own slopes.
    look.detail = 0.65F;
    look.foam_band_metres = kFoamBand;
    look.caustic_strength = body.caustic_strength;
    look.reflection_roughness =
        math::clamp((0.03F + (0.012F * waves.wind_speed_mps)) * body.ripples, 0.0F, 0.3F);
    auto params =
        build_water_params(body.optics, look, seen, Span<const water::WaveTrain>(bright, focusing));
    if (!params) {
        return params;
    }
    params->sea[3] = body.foam;
    if (!runs) {
        params->optical_detail[1] = static_cast<f32>(view.centre.x);
        params->optical_detail[2] = static_cast<f32>(view.centre.z);
        return params;
    }
    // Its ripples are measured down the river, not in the world, and stand still in its pattern.
    params->sea[0] = body.pattern_speed;
    seen.centre = {};
    seen.water_time = 0.0;
    auto standing =
        build_water_params(body.optics, look, seen, Span<const water::WaveTrain>(bright, focusing));
    if (!standing) {
        return standing;
    }
    std::memcpy(params->ripples, standing->ripples, sizeof(params->ripples));
    return params;
}

}  // namespace cy::sample::editor_window
