// SPDX-License-Identifier: MIT
// The surf: shoaling, breaking, the bore and the swash. See surf.h.

#include <cy/water/surf.h>

#include <cy/water/displacement.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace cy::water {

namespace {

constexpr f32 kTwoPi = 2.0F * std::numbers::pi_v<f32>;
/// The shallowest column the dispersion relation is solved for, metres.
constexpr f32 kShallowest = 1.0e-3F;

[[nodiscard]] f32 ramp(f32 lo, f32 hi, f32 x) noexcept {
    const f32 t = std::clamp((x - lo) / (hi - lo), 0.0F, 1.0F);
    return t * t * (3.0F - (2.0F * t));
}

[[nodiscard]] f32 omega_of(const SurfWave& wave) noexcept {
    return kTwoPi / wave.period_seconds;
}

[[nodiscard]] f32 deep_wavelength(const SurfWave& wave) noexcept {
    return (kGravity * wave.period_seconds * wave.period_seconds) / kTwoPi;
}

/// The fraction of the cycle a phase has covered, in [0, 1), crest at zero.
[[nodiscard]] f32 cycle(f32 phase) noexcept {
    const f32 turns = phase / kTwoPi;
    return turns - std::floor(turns);
}

/// The mean over a cycle of ((1 + cos) / 2)^p, Gamma(p + 1/2) / (sqrt(pi) Gamma(p + 1)), within
/// half a percent by 1 / sqrt(pi (p + 1/4)) for p >= 1.
[[nodiscard]] f32 raised_cosine_mean(f32 power) noexcept {
    return 1.0F / std::sqrt(std::numbers::pi_v<f32> * (power + 0.25F));
}

}  // namespace

SurfWave surf_wave_of(const OceanParams& sea, f32 beach_slope) noexcept {
    SurfWave wave;
    wave.beach_slope = beach_slope;
    OceanParams wind_only = sea;
    wind_only.swell_height_metres = 0.0F;
    OceanReport wind;
    OceanReport whole;
    if (!build_ocean_model(wind_only, 0, wind).has_value() ||
        !build_ocean_model(sea, 0, whole).has_value()) {
        wave.height_metres = 0.0F;
        return wave;
    }
    // The representative wave of a sea is its root-mean-square height, Hs / sqrt 2 for a
    // Rayleigh sea; the sets a renderer lays over it reach the significant height.
    wave.height_metres = whole.significant_height_metres * 0.70710678F;
    const bool swell_leads = sea.swell_height_metres > wind.significant_height_metres;
    wave.period_seconds = swell_leads ? sea.swell_period_seconds : wind.peak_period_seconds;
    return wave;
}

f32 surf_wavenumber(f32 omega, f32 depth) noexcept {
    const f32 h = std::max(depth, kShallowest);
    const f32 deep = (omega * omega) / kGravity;
    const f32 y = deep * h;
    if (y > 20.0F) {
        return deep;
    }
    // Eckart's approximation, then Newton on g k tanh(k h) - w^2, which converges in two steps.
    f32 k = y / (h * std::sqrt(std::tanh(y)));
    for (u32 step = 0; step < 3; ++step) {
        const f32 t = std::tanh(k * h);
        const f32 f = (kGravity * k * t) - (omega * omega);
        const f32 slope = kGravity * (t + (k * h * (1.0F - (t * t))));
        k -= f / slope;
    }
    return k;
}

f32 shoaling_coefficient(f32 period_seconds, f32 depth) noexcept {
    const f32 omega = kTwoPi / period_seconds;
    const f32 k = surf_wavenumber(omega, depth);
    const f32 kh = k * std::max(depth, kShallowest);
    // n = cg / c = (1 + 2 k h / sinh 2 k h) / 2, one half in deep water.
    const f32 n = kh > 10.0F ? 0.5F : 0.5F * (1.0F + ((2.0F * kh) / std::sinh(2.0F * kh)));
    const f32 group = n * omega / k;
    const f32 deep_group = kGravity / (2.0F * omega);
    return std::sqrt(deep_group / group);
}

f32 iribarren_number(const SurfWave& wave) noexcept {
    return wave.beach_slope / std::sqrt(wave.height_metres / deep_wavelength(wave));
}

BreakerType breaker_type(f32 iribarren) noexcept {
    if (iribarren < 0.4F) {
        return BreakerType::Spilling;
    }
    return iribarren < 2.0F ? BreakerType::Plunging : BreakerType::Surging;
}

f32 breaking_depth(const SurfWave& wave) noexcept {
    // H0 Ks(h) - 0.78 h is positive in the shallows, where Ks grows as h^-1/4, and negative once
    // 0.78 h exceeds the deep-water height. Bisect between the two.
    f32 shallow = kShallowest;
    f32 deep = (4.0F * wave.height_metres / kBreakerIndex) + 1.0F;
    for (u32 step = 0; step < 40; ++step) {
        const f32 middle = 0.5F * (shallow + deep);
        const f32 excess =
            (wave.height_metres * shoaling_coefficient(wave.period_seconds, middle)) -
            (kBreakerIndex * middle);
        (excess > 0.0F ? shallow : deep) = middle;
    }
    return 0.5F * (shallow + deep);
}

f32 swash_runup(const SurfWave& wave) noexcept {
    // Hunt (1959), R / H0 = xi, which holds up to the surging limit; beyond it the wave reflects.
    return std::min(iribarren_number(wave), 2.3F) * wave.height_metres;
}

f32 surf_travel_phase(const SurfWave& wave, f32 depth) noexcept {
    if (depth <= 0.0F) {
        return 0.0F;
    }
    // w tau = (1 / m) integral of k(h') dh' over [0, h], with h' = u^2 so the shallow end, where k
    // grows as h^-1/2, is an ordinary integrand: (2 / m) integral of u k(u^2) du over [0, sqrt h].
    constexpr u32 kSteps = 64;
    const f32 omega = omega_of(wave);
    const f32 step = std::sqrt(depth) / static_cast<f32>(kSteps);
    f32 total = 0.0F;
    for (u32 index = 0; index < kSteps; ++index) {
        const f32 u = step * (static_cast<f32>(index) + 0.5F);
        total += u * surf_wavenumber(omega, u * u) * step;
    }
    return (2.0F / wave.beach_slope) * total;
}

void SurfPhaseTable::build(const SurfWave& wave, f32 max_depth) noexcept {
    max_depth_ = std::max(max_depth, kShallowest);
    root_step_ = std::sqrt(max_depth_) / static_cast<f32>(kEntries);
    // Accumulate the same integral entry by entry: each slice is one midpoint step.
    const f32 omega = omega_of(wave);
    table_[0] = 0.0F;
    for (u32 index = 1; index <= kEntries; ++index) {
        const f32 u = root_step_ * (static_cast<f32>(index) - 0.5F);
        table_[index] = table_[index - 1] + ((2.0F / wave.beach_slope) * u *
                                             surf_wavenumber(omega, u * u) * root_step_);
    }
    slope_beyond_ = surf_wavenumber(omega, max_depth_) / wave.beach_slope;
}

f32 SurfPhaseTable::phase(f32 depth) const noexcept {
    if (depth <= 0.0F) {
        return 0.0F;
    }
    if (depth >= max_depth_) {
        return table_[kEntries] + ((depth - max_depth_) * slope_beyond_);
    }
    const f32 position = std::sqrt(depth) / root_step_;
    const auto lower = std::min(static_cast<u32>(position), kEntries - 1U);
    const f32 t = position - static_cast<f32>(lower);
    return table_[lower] + ((table_[lower + 1U] - table_[lower]) * t);
}

SurfState surf_state(const SurfWave& wave, f32 breaking_depth_metres, f32 depth) noexcept {
    SurfState state;
    if (!(depth > 0.0F)) {
        state.breaking = 1.0F;
        return state;
    }
    const f32 k = surf_wavenumber(omega_of(wave), depth);
    state.wavelength = kTwoPi / k;
    const f32 shoaled = wave.height_metres * shoaling_coefficient(wave.period_seconds, depth);
    const f32 saturated = kBreakerIndex * depth;
    state.height = std::min(shoaled, saturated);
    state.steepness = std::min(1.0F, shoaled / saturated);
    state.breaking = 1.0F - ramp(0.85F, 1.0F, depth / breaking_depth_metres);
    return state;
}

SurfShape surf_profile(const SurfState& state, f32 phase, f32 plunge) noexcept {
    const f32 u = cycle(phase);
    const f32 s = state.steepness;
    const f32 b = state.breaking;
    // The front face's share of the cycle: half for a sine, a third as the wave steepens, a tenth
    // for a bore's step.
    const f32 front = ((0.5F + ((0.3F - 0.5F) * s)) * (1.0F - b)) + (0.1F * b);
    const bool on_front = u > 1.0F - front;
    const f32 x = on_front ? (1.0F - u) / front : u / (1.0F - front);
    const f32 rounded = 0.5F + (0.5F * std::cos(std::numbers::pi_v<f32> * x));
    // Peaked crests over flat troughs as the wave steepens; a bore's back face falls linearly.
    const f32 power = 1.0F + (2.5F * s);
    const f32 unbroken = std::pow(rounded, power);
    const f32 bore = on_front ? rounded : 1.0F - x;
    const f32 shape = unbroken + ((bore - unbroken) * b);
    const f32 mean = raised_cosine_mean(power) + ((0.5F - raised_cosine_mean(power)) * b);

    SurfShape out;
    out.elevation = state.height * (shape - mean);
    // The crest leans over its front as it nears the break; the lip falls once the bore forms.
    const f32 crest = rounded * rounded * rounded * rounded;
    out.forward = plunge * s * s * (1.0F - (0.7F * b)) * 0.6F * state.height * crest;
    const f32 face = on_front ? 1.0F : 0.0F;
    const f32 trail = on_front ? 0.0F : 0.55F * (1.0F - x) * (1.0F - x);
    out.foam = b * std::max({rounded * rounded * rounded, face, trail});
    return out;
}

f32 plunge_amount(f32 iribarren) noexcept {
    return ramp(0.3F, 0.6F, iribarren) * (1.0F - ramp(1.5F, 2.5F, iribarren));
}

f32 swash_level(f32 runup, f32 phase) noexcept {
    const f32 u = cycle(phase);
    constexpr f32 kUprush = 0.3F;
    if (u < kUprush) {
        return runup * std::sin(0.5F * std::numbers::pi_v<f32> * (u / kUprush));
    }
    const f32 drain = (u - kUprush) / (1.0F - kUprush);
    return runup * 0.5F * (1.0F + std::cos(std::numbers::pi_v<f32> * drain));
}

}  // namespace cy::water
