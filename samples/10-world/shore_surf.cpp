// SPDX-License-Identifier: MIT
#include "shore_surf.h"

#include <algorithm>
#include <numbers>

namespace cy::sample::world {
namespace {

[[nodiscard]] f32 ramp(f32 lo, f32 hi, f32 x) noexcept {
    const f32 t = std::clamp((x - lo) / (hi - lo), 0.0F, 1.0F);
    return t * t * (3.0F - (2.0F * t));
}

/// How many breaking depths offshore the surf reaches. It is complete inside half of that.
constexpr f32 kReachInBreakingDepths = 3.0F;

/// The swash sheet's depth at any point as a share of the height the tip still has to climb.
constexpr f32 kLens = 0.25F;

/// How far above the tip the sheet's plane runs on under the sand, metres.
constexpr f32 kSheetRise = 0.3F;

/// Waves in one set.
constexpr f64 kSetWaves = 7.0;

/// The largest `group_gain()`: the top of a set, on the strongest stretch of shore.
constexpr f32 kHighestSet = 1.15F * 1.16F;

/// Height of the waves in a set, from the travel-time phase: they swell and fall over a set of
/// seven, travelling with them, and vary by a sixth along the shore.
[[nodiscard]] f32 group_gain(f32 phase, f32 x, f32 z) noexcept {
    const f32 set = 0.5F + (0.5F * std::sin((phase / static_cast<f32>(kSetWaves)) + 0.7F));
    const f32 along = std::sin((0.09F * x) + (0.13F * z)) * std::cos((0.031F * x) - (0.05F * z));
    return (0.7F + (0.45F * set)) * (1.0F + (0.16F * along));
}

}  // namespace

void ShoreSurf::prepare(const water::OceanParams& sea, f32 beach_slope, f64 seconds) noexcept {
    wave_ = water::surf_wave_of(sea, beach_slope);
    reach_ = 0.0F;
    if (wave_.height_metres < 0.02F) {
        return;
    }
    breaking_depth_ = water::breaking_depth(wave_);
    plunge_ = water::plunge_amount(water::iribarren_number(wave_));
    runup_ = water::swash_runup(wave_);
    reach_ = kReachInBreakingDepths * breaking_depth_;
    resolve_length_ = wave_.period_seconds * std::sqrt(water::kGravity * breaking_depth_);
    dry_height_ = (kHighestSet * runup_) + kSheetRise;
    phases_.build(wave_, reach_);
    constexpr f64 kTurn = 2.0 * std::numbers::pi;
    omega_ = static_cast<f32>(kTurn / static_cast<f64>(wave_.period_seconds));
    // Reduced over whole sets, so that neither the waves nor their sets jump when it wraps.
    const f64 sets = seconds / (static_cast<f64>(wave_.period_seconds) * kSetWaves);
    clock_ = static_cast<f32>((sets - std::floor(sets)) * kSetWaves * kTurn);
}

ShoreSurf::Point ShoreSurf::at(const ShoreBed& bed, f32 sea, f32 local_x, f32 local_z,
                               f32 cell) const noexcept {
    Point out;
    out.height = sea;
    if (reach_ <= 0.0F || !std::isfinite(bed.depth) || bed.depth > reach_ ||
        bed.depth < -dry_height_) {
        return out;
    }
    // A cell too coarse to draw the breaker keeps the spectral sea: a far ring's few vertices
    // would otherwise smear one breaker, or the sand's swash, across a hundred metres.
    const f32 resolved = 1.0F - ramp(0.2F * resolve_length_, 0.33F * resolve_length_, cell);
    if (resolved <= 0.0F) {
        return out;
    }
    const Point surf = surf_point(bed, sea, local_x, local_z);
    if (resolved >= 1.0F) {
        return surf;
    }
    out.height = sea + ((surf.height - sea) * resolved);
    out.forward_x = surf.forward_x * resolved;
    out.forward_z = surf.forward_z * resolved;
    out.slope_x = surf.slope_x * resolved;
    out.slope_z = surf.slope_z * resolved;
    out.keep = 1.0F + ((surf.keep - 1.0F) * resolved);
    out.foam = surf.foam * resolved;
    out.weight = surf.weight * resolved;
    return out;
}

ShoreSurf::Point ShoreSurf::surf_point(const ShoreBed& bed, f32 sea, f32 local_x,
                                       f32 local_z) const noexcept {
    Point out;
    const f32 depth = bed.depth;
    out.weight = 1.0F - ramp(0.5F * reach_, reach_, depth);
    const f32 phase = clock_ + phases_.phase(depth);
    const f32 gain = group_gain(phase, local_x, local_z);
    water::SurfWave local = wave_;
    local.height_metres *= gain;
    // The breaking depth of a shallow-water wave grows as its height to the four-fifths.
    const f32 breaks = breaking_depth_ * std::pow(gain, 0.8F);
    const water::SurfState state = water::surf_state(local, breaks, depth);
    const water::SurfShape shape = water::surf_profile(state, phase, plunge_);

    // The spectral sea keeps a fifth of itself as chop in the surf zone and none on the sand.
    const f32 wet = ramp(0.0F, 0.6F, depth);
    out.keep = (1.0F - (0.8F * out.weight)) * wet;
    const f32 surf = (sea * out.keep) + (out.weight * shape.elevation);
    out.height = surf;
    out.foam = out.weight * shape.foam * ramp(0.0F, 0.1F, depth);
    if (lay_swash(bed, gain, out)) {
        return out;
    }
    const f32 slope = std::hypot(bed.slope_x, bed.slope_z);
    if (slope <= 1.0e-4F) {
        return out;
    }
    // The surface's slope along the bed's: the profile's rate in phase, times the phase's rate
    // in depth, times the depth's in space.
    constexpr f32 kStep = 0.02F;
    const f32 ahead = water::surf_profile(state, phase + kStep, plunge_).elevation;
    const f32 behind = water::surf_profile(state, phase - kStep, plunge_).elevation;
    const f32 per_phase = (ahead - behind) / (2.0F * kStep);
    const f32 per_depth = water::surf_wavenumber(omega_, depth) / wave_.beach_slope;
    const f32 rise = out.weight * per_phase * per_depth;
    out.slope_x = rise * bed.slope_x;
    out.slope_z = rise * bed.slope_z;
    const f32 lean = out.weight * shape.forward / slope;
    out.forward_x = -bed.slope_x * lean;
    out.forward_z = -bed.slope_z * lean;
    return out;
}

bool ShoreSurf::lay_swash(const ShoreBed& bed, f32 gain, Point& out) const noexcept {
    // The swash is a thin lens on the sand: its tip climbs to the run-up and drains, and the
    // sheet thins toward it. Past the tip the same plane runs on under the sand, so it meets the
    // sand at a grazing angle and the film fades over a band rather than at a mesh edge; it
    // stops rising a little above the tip, where the sand hides it.
    const f32 ground = -bed.depth;
    const f32 tip = water::swash_level(runup_ * gain, clock_);
    const f32 sheet = std::min(ground + (kLens * (tip - ground)), tip + kSheetRise);
    const f32 film = std::max(sheet - ground, 0.0F);
    // Foam rides the sheet's thin leading edge; the body of the sheet runs clear.
    const f32 foam = 0.7F * ramp(0.0F, 0.03F, film) * (1.0F - ramp(0.06F, 0.3F, film));
    out.foam = std::max(out.foam, foam);
    if (sheet < out.height) {
        return false;
    }
    // The sheet follows the sand under it, a little flatter.
    out.height = sheet;
    out.keep = 0.0F;
    const bool follows_sand = sheet < tip + kSheetRise;
    out.slope_x = follows_sand ? -(1.0F - kLens) * bed.slope_x : 0.0F;
    out.slope_z = follows_sand ? -(1.0F - kLens) * bed.slope_z : 0.0F;
    return true;
}

}  // namespace cy::sample::world
