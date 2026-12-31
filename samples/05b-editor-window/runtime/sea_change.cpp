// SPDX-License-Identifier: MIT
// See sea_change.h.

#include "sea_change.h"

#include <cy/core/math/scalar.h>

#include <algorithm>
#include <cmath>

namespace cy::sample::editor_window {
namespace {

/// Metres a second: the least an ocean takes.
constexpr f32 kLeastWind = 0.1F;
constexpr f64 kChangeSeconds = 4.0;
/// How much of the change one ripple's own takes.
constexpr f32 kRippleTime = 0.3F;
/// Steps through the ripples by about the golden ratio, so that neighbours in length do not change
/// together.
constexpr f32 kRippleOrder = 0.6180339887F;

void mix(f32 (&out)[4], const f32 (&from)[4], const f32 (&to)[4], f32 share) noexcept {
    for (usize lane = 0; lane < 4; ++lane) {
        out[lane] = from[lane] + ((to[lane] - from[lane]) * share);
    }
}

}  // namespace

void blow_over(const AuthoredWindSettings& wind, water::OceanParams& sea) noexcept {
    sea.wind_speed_mps = std::max(wind.speed_mps, kLeastWind);
    sea.wind_direction_degrees = wind.direction_degrees;
}

bool same_sea(const water::OceanParams& a, const water::OceanParams& b) noexcept {
    return a.wind_speed_mps == b.wind_speed_mps &&
           a.wind_direction_degrees == b.wind_direction_degrees;
}

void SeaChange::step(const water::OceanParams& wanted, f64 seconds, bool own) noexcept {
    const bool forward = stepped_ && seconds > seconds_;
    const bool edited = own && own_ && !same_sea(wanted_, wanted);
    if (!forward || edited) {
        from_ = wanted;
        to_ = wanted;
        share_ = 1.0F;
    } else if (changing()) {
        const auto passed = static_cast<f32>((seconds - began_) / kChangeSeconds);
        share_ = math::clamp(passed, 0.0F, 1.0F);
    } else if (!same_sea(to_, wanted)) {
        from_ = to_;
        to_ = wanted;
        began_ = seconds_;
        share_ = math::clamp(static_cast<f32>((seconds - began_) / kChangeSeconds), 0.0F, 1.0F);
    }
    // Whatever else was asked of the sea is not the wind's, and does not wait for it.
    const auto keep_wind = [&wanted](water::OceanParams& sea) {
        const f32 speed = sea.wind_speed_mps;
        const f32 heading = sea.wind_direction_degrees;
        sea = wanted;
        sea.wind_speed_mps = speed;
        sea.wind_direction_degrees = heading;
    };
    keep_wind(from_);
    keep_wind(to_);
    wanted_ = wanted;
    own_ = own;
    seconds_ = seconds;
    stepped_ = true;
}

RippleShare ripple_share(u32 index, f32 share) noexcept {
    const f32 order = static_cast<f32>(index) * kRippleOrder;
    const f32 starts = (order - std::floor(order)) * (1.0F - kRippleTime);
    const f32 along = math::clamp((share - starts) / kRippleTime, 0.0F, 1.0F);
    return {std::abs((2.0F * along) - 1.0F), along >= 0.5F};
}

world::WaterParams mix_seas(const world::WaterParams& from, const world::WaterParams& to,
                            f32 share) noexcept {
    if (share >= 1.0F) {
        return to;
    }
    world::WaterParams out = to;
    mix(out.caustic, from.caustic, to.caustic, share);
    mix(out.sea, from.sea, to.sea, share);
    // As many as either has, or neither's last would fade: a train that is not there is still.
    out.caustic[0] = std::max(from.caustic[0], to.caustic[0]);
    for (u32 index = 0; index < world::kVisualRippleTrains; ++index) {
        const RippleShare one = ripple_share(index, share);
        std::ranges::copy(one.next ? to.ripples[index] : from.ripples[index], out.ripples[index]);
        out.ripples[index][3] *= one.amount;
    }
    for (u32 index = 0; index < world::kCausticTrains; ++index) {
        const RippleShare one = ripple_share(index, share);
        const world::WaterParams& of = one.next ? to : from;
        std::ranges::copy(of.trains[index], out.trains[index]);
        out.trains[index][3] *= one.amount;
        out.phases[index] = of.phases[index];
    }
    return out;
}

}  // namespace cy::sample::editor_window
