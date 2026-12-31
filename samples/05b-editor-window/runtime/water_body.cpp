// SPDX-License-Identifier: MIT
// See water_body.h.

#include "water_body.h"

#include <cy/core/math/scalar.h>

#include <algorithm>
#include <cmath>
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

}  // namespace

WaterBody lake_body(const AuthoredLake& lake) {
    WaterBody body;
    body.identity = lake.identity;
    body.level = lake.centre.y;
    body.reach_metres = 2.0F * math::min(lake.half_along, lake.half_across);
    body.optics = inland_optics(lake.clarity_metres, lake.silt);
    body.ripples = lake.ripples;
    body.foam = lake.foam;
    body.caustic_strength = lake.caustic_strength;
    lake_outline(lake, body.corners);
    body.bounds = Aabb::empty();
    for (const Vec3 corner : body.corners) {
        body.bounds = merge(body.bounds, Aabb{corner, corner});
    }
    for (u32 corner = 2; corner < body.corners.size(); ++corner) {
        body.triangles.insert(body.triangles.end(), {0U, corner - 1U, corner});
    }
    return body;
}

Expected<WaterParams, Error> body_parameters(const WaterBody& body, const water::OceanParams& sea,
                                             const world::WaterView& view) noexcept {
    water::OceanParams waves = sea;
    waves.fetch_km = inland_sea({}, body.reach_metres).fetch_km;
    water::WaveTrain ripples[world::kVisualRippleTrains];
    const u32 built = inland_ripples(waves, Span<water::WaveTrain>(ripples));
    for (water::WaveTrain& train : ripples) {
        train.amplitude *= body.ripples;
    }
    water::WaveTrain bright[world::kCausticTrains];
    const u32 focusing = caustic_trains(Span<const water::WaveTrain>(ripples, built), Span(bright));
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
    if (params) {
        params->optical_detail[1] = static_cast<f32>(view.centre.x);
        params->optical_detail[2] = static_cast<f32>(view.centre.z);
        params->sea[3] = body.foam;
    }
    return params;
}

}  // namespace cy::sample::editor_window
