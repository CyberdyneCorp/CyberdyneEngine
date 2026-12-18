#pragma once
// SPDX-License-Identifier: MIT
// The surf: what a deep-water wave does as the bed rises under it, for a renderer to draw.
//
// ================================================================================================
// LINEAR THEORY TO THE BREAK, A SATURATED BORE AFTER IT, A SWASH SHEET ON THE BEACH
// ================================================================================================
//
// A wave of period T keeps its frequency as it crosses a shelf; the bed changes its wavenumber
// through the linear dispersion relation w^2 = g k tanh(k h), so it SLOWS and SHORTENS. Energy
// flux is conserved along a ray, so its height grows as the group velocity falls: H = H0 Ks with
// the shoaling coefficient Ks = sqrt(cg0 / cg). It BREAKS where the height reaches the breaker
// index of the depth, H = 0.78 h (McCowan), and inside the surf zone it is a bore whose height
// stays saturated at that fraction of the falling depth. What reaches the still waterline runs up
// the beach as a thin sheet to Hunt's run-up R = xi H0, and drains back.
//
// The type of break follows the Iribarren number xi = tan(beta) / sqrt(H0 / L0): spilling on a
// gentle beach (xi < 0.4), plunging with a curling lip on a steeper one (0.4 to 2), surging up a
// steep one. It sets how far the crest leans over its front face.
//
// ================================================================================================
// THE PHASE IS A TRAVEL TIME, SO CRESTS FOLLOW THE CONTOURS
// ================================================================================================
//
// A crest's phase at depth h is w (t + tau(h)), where tau is the time the wave takes from depth h
// to the waterline over a beach of slope m: tau(h) = integral from 0 to h of dh' / (m c(h')). Its
// gradient is k(h) along the bed's slope, so crests lie along depth contours, have the local
// wavelength, and turn toward the beach as the water shallows: the refraction Snell's law gives,
// without tracing a ray. A smooth bed gives smooth crests; the caller smooths the depth it reads.
//
// Everything here is presentation: no function feeds a `DisplacementModel`, so neither buoyancy
// nor any gameplay query feels the surf, and `water`'s authoritative answer is unchanged by it.

#include <cy/core/base/types.h>
#include <cy/water/ocean.h>

#include <array>

namespace cy::water {

/// McCowan's breaker index: a solitary wave breaks when its height reaches this share of the depth.
inline constexpr f32 kBreakerIndex = 0.78F;

/// The deep-water wave a beach receives, and the beach.
struct SurfWave {
    /// Deep-water wave height, crest to trough, metres. `surf_wave_of()` uses the sea's
    /// root-mean-square height.
    f32 height_metres = 1.0F;
    /// The wave's period, seconds; it is kept as the wave shoals.
    f32 period_seconds = 9.0F;
    /// The beach's mean slope, rise over run. Fixes the travel-time phase and the break type.
    f32 beach_slope = 0.05F;
};

/// How a wave breaks on its beach, which decides whether its crest spills foam down the face,
/// curls over as a plunging lip, or surges up the beach without breaking.
enum class BreakerType : u8 { Spilling = 0, Plunging = 1, Surging = 2 };

/// The wave a sea sends to a beach of `beach_slope`: the root-mean-square height of the wind sea
/// and swell together (the significant height over sqrt 2), at the swell's period when the swell
/// carries more of the height than the wind sea does and at the wind sea's peak period otherwise. A
/// sea `build_ocean_model()` refuses sends no wave: zero height.
[[nodiscard]] SurfWave surf_wave_of(const OceanParams& sea, f32 beach_slope) noexcept;

/// The wavenumber, rad/m, of angular frequency `omega` over water `depth` metres deep: the linear
/// dispersion relation solved by Newton's method from Eckart's approximation. Deep water returns
/// w^2 / g; a non-positive depth returns the deep-water value of the shallowest resolvable column.
[[nodiscard]] f32 surf_wavenumber(f32 omega, f32 depth) noexcept;

/// Ks = sqrt(cg0 / cg): how much taller a wave of this period stands at this depth, before it
/// breaks. One in deep water, dipping just below one at intermediate depth, rising as it shoals.
[[nodiscard]] f32 shoaling_coefficient(f32 period_seconds, f32 depth) noexcept;

/// tan(beta) / sqrt(H0 / L0), with L0 the deep-water wavelength g T^2 / 2 pi.
[[nodiscard]] f32 iribarren_number(const SurfWave& wave) noexcept;
/// The breaker an Iribarren number gives (Battjes 1974): spilling below 0.4, plunging to 2.0,
/// surging above.
[[nodiscard]] BreakerType breaker_type(f32 iribarren) noexcept;

/// The depth at which the shoaling wave reaches the breaker index, metres.
[[nodiscard]] f32 breaking_depth(const SurfWave& wave) noexcept;

/// Hunt's run-up above the still waterline, metres: xi H0, capped where a surging wave reflects.
[[nodiscard]] f32 swash_runup(const SurfWave& wave) noexcept;

/// The phase w tau(h) a crest has left to travel from `depth` to the waterline, radians.
/// Zero at the waterline, increasing seaward; its gradient is the local wavenumber over the bed's
/// slope divided by the beach slope.
[[nodiscard]] f32 surf_travel_phase(const SurfWave& wave, f32 depth) noexcept;

/// `surf_travel_phase()` tabulated against the square root of the depth, for a renderer that asks
/// for it at every vertex of a shore. Linear between entries; beyond the tabulated depth it
/// continues with the deepest entry's gradient.
class SurfPhaseTable {
public:
    static constexpr u32 kEntries = 128;

    void build(const SurfWave& wave, f32 max_depth) noexcept;
    [[nodiscard]] f32 phase(f32 depth) const noexcept;

private:
    std::array<f32, kEntries + 1> table_{};
    f32 max_depth_ = 0.0F;
    f32 root_step_ = 1.0F;
    f32 slope_beyond_ = 0.0F;
};

/// The surf at one depth, before the phase picks a point on the wave.
struct SurfState {
    /// Crest-to-trough height, metres: H0 Ks before the break, kBreakerIndex h after it.
    f32 height = 0.0F;
    /// The local wavelength, metres.
    f32 wavelength = 0.0F;
    /// 0 unbroken, 1 a fully broken bore, ramping over the last 15% of the depth to the break.
    f32 breaking = 0.0F;
    /// How close the unbroken wave is to breaking, H / (kBreakerIndex h), at most one.
    f32 steepness = 0.0F;
};

/// The state at `depth` metres. A non-positive depth is the waterline: no height.
[[nodiscard]] SurfState surf_state(const SurfWave& wave, f32 breaking_depth_metres,
                                   f32 depth) noexcept;

/// One point on the wave.
struct SurfShape {
    /// Height above the still level, metres; the cycle's mean is zero.
    f32 elevation = 0.0F;
    /// How far the point is carried toward the beach, metres: the crest leaning over its front.
    f32 forward = 0.0F;
    /// Whitewater coverage in [0, 1]: the breaking crest, the bore's face and the foam behind it.
    f32 foam = 0.0F;
};

/// The wave's shape at `phase` radians, crest at zero, the front face (shoreward) just below a
/// whole turn. Peaked crests and flat troughs as the wave steepens, a front that steepens toward
/// a bore's step as it breaks, and a lean of the crest over the front scaled by `plunge` in [0, 1].
[[nodiscard]] SurfShape surf_profile(const SurfState& state, f32 phase, f32 plunge) noexcept;

/// How far the crest of a breaking wave leans, from the Iribarren number: none for spilling, the
/// most for a plunging break near xi = 1, less again as it surges.
[[nodiscard]] f32 plunge_amount(f32 iribarren) noexcept;

/// The swash sheet's level above the still waterline at the waterline's phase `phase`, metres: a
/// quick uprush to `runup` over the first 30% of the cycle and a slower drain back to zero.
[[nodiscard]] f32 swash_level(f32 runup, f32 phase) noexcept;

}  // namespace cy::water
