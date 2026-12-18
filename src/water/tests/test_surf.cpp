// SPDX-License-Identifier: MIT
// The surf: shoaling, breaking, refraction by travel time, the bore and the swash. See surf.h.
//
// These are the metric tests for the shore's waves: the height a wave gains as the depth falls,
// the depth ratio it breaks at, the wavelength and direction its crests take, and the run-up.

#include <cy/test/test.h>

#include <cy/water/displacement.h>
#include <cy/water/ocean.h>
#include <cy/water/surf.h>

#include <cmath>

using cy::f32;
using cy::u32;
using cy::water::SurfWave;

namespace {

constexpr f32 kTwoPi = 6.28318530718F;

[[nodiscard]] SurfWave beach_wave() noexcept {
    SurfWave wave;
    wave.height_metres = 1.2F;
    wave.period_seconds = 10.0F;
    wave.beach_slope = 0.04F;
    return wave;
}

}  // namespace

CY_TEST_CASE("surf: the dispersion relation is solved at every depth") {
    const f32 omega = kTwoPi / 8.0F;
    const f32 deep = (omega * omega) / cy::water::kGravity;
    CY_CHECK_NEAR(cy::water::surf_wavenumber(omega, 500.0F) / deep, 1.0F, 1e-4F);
    for (const f32 depth : {0.05F, 0.4F, 2.0F, 9.0F, 30.0F}) {
        const f32 k = cy::water::surf_wavenumber(omega, depth);
        const f32 residual = cy::water::kGravity * k * std::tanh(k * depth);
        CY_CHECK_NEAR(residual / (omega * omega), 1.0F, 1e-4F);
    }
    // In the shallows the wave travels at sqrt(g h) whatever its period.
    const f32 shallow = cy::water::surf_wavenumber(omega, 0.1F);
    CY_CHECK_NEAR((omega / shallow) / std::sqrt(cy::water::kGravity * 0.1F), 1.0F, 0.01F);
}

CY_TEST_CASE("surf: a shoaling wave slows, shortens and grows as the depth falls") {
    const SurfWave wave = beach_wave();
    const f32 break_depth = cy::water::breaking_depth(wave);
    // Deep water leaves the wave as it was.
    CY_CHECK_NEAR(cy::water::shoaling_coefficient(wave.period_seconds, 400.0F), 1.0F, 1e-3F);
    // From an intermediate depth to the break, every step shallower is taller and shorter.
    f32 previous_height = 0.0F;
    f32 previous_length = 1.0e9F;
    u32 steps = 0;
    for (u32 step = 0; step < 64; ++step) {
        const f32 depth = 0.08F * 156.0F * std::pow(0.9F, static_cast<f32>(step));
        if (depth <= break_depth * 1.02F) {
            break;
        }
        ++steps;
        const auto state = cy::water::surf_state(wave, break_depth, depth);
        CY_CHECK_GT(state.height, previous_height);
        CY_CHECK_LT(state.wavelength, previous_length);
        CY_CHECK_EQ(state.breaking, 0.0F);
        previous_height = state.height;
        previous_length = state.wavelength;
    }
    CY_CHECK_GT(steps, 5u);
    // Green's law in the shallows: the height grows as the inverse fourth root of the depth.
    const f32 ratio = cy::water::shoaling_coefficient(wave.period_seconds, 0.05F) /
                      cy::water::shoaling_coefficient(wave.period_seconds, 0.8F);
    CY_CHECK_NEAR(ratio, 2.0F, 0.05F);
    // At the break the wave stands taller than it arrived.
    CY_CHECK_GT(cy::water::surf_state(wave, break_depth, break_depth).height, wave.height_metres);
}

CY_TEST_CASE("surf: the wave breaks at the breaker index of the depth and stays saturated") {
    for (const f32 height : {0.5F, 1.2F, 2.5F}) {
        SurfWave wave = beach_wave();
        wave.height_metres = height;
        const f32 break_depth = cy::water::breaking_depth(wave);
        const auto onset = cy::water::surf_state(wave, break_depth, break_depth);
        CY_CHECK_NEAR(onset.height / break_depth, cy::water::kBreakerIndex, 0.01F);
        CY_CHECK_EQ(onset.breaking, 0.0F);
        CY_CHECK_EQ(cy::water::surf_state(wave, break_depth, break_depth * 1.1F).breaking, 0.0F);
        CY_CHECK_EQ(cy::water::surf_state(wave, break_depth, break_depth * 0.85F).breaking, 1.0F);
        // Inside the surf zone the bore's height is the breaker index times the falling depth.
        for (const f32 share : {0.7F, 0.4F, 0.1F}) {
            const auto bore = cy::water::surf_state(wave, break_depth, break_depth * share);
            CY_CHECK_NEAR(bore.height / (break_depth * share), cy::water::kBreakerIndex, 1e-4F);
        }
        // A taller wave breaks in deeper water.
        if (height > 0.5F) {
            SurfWave smaller = wave;
            smaller.height_metres = height * 0.5F;
            CY_CHECK_GT(break_depth, cy::water::breaking_depth(smaller));
        }
        CY_CHECK_EQ(cy::water::surf_state(wave, break_depth, 0.0F).height, 0.0F);
    }
}

CY_TEST_CASE("surf: the travel-time phase has the local wavenumber, so crests follow contours") {
    const SurfWave wave = beach_wave();
    const f32 omega = kTwoPi / wave.period_seconds;
    cy::water::SurfPhaseTable table;
    table.build(wave, 12.0F);
    CY_CHECK_EQ(cy::water::surf_travel_phase(wave, 0.0F), 0.0F);
    for (const f32 depth : {0.3F, 1.0F, 3.0F, 8.0F}) {
        constexpr f32 kStep = 0.01F;
        const f32 gradient = (cy::water::surf_travel_phase(wave, depth + kStep) -
                              cy::water::surf_travel_phase(wave, depth - kStep)) /
                             (2.0F * kStep);
        // d(phase)/d(distance seaward) = (d phase / d h) * m = k(h): crests at the local spacing.
        const f32 k = cy::water::surf_wavenumber(omega, depth);
        CY_CHECK_NEAR((gradient * wave.beach_slope) / k, 1.0F, 0.02F);
        CY_CHECK_NEAR(table.phase(depth) / cy::water::surf_travel_phase(wave, depth), 1.0F, 0.01F);
    }
    // Beyond the table it continues with the deepest entry's gradient, without a step.
    CY_CHECK_NEAR(table.phase(12.001F), table.phase(12.0F), 0.01F);
    CY_CHECK_GT(table.phase(20.0F), table.phase(12.0F));
}

CY_TEST_CASE("surf: the beach's slope decides whether the wave spills, plunges or surges") {
    SurfWave wave = beach_wave();
    wave.beach_slope = 0.01F;
    CY_CHECK_EQ(static_cast<int>(cy::water::breaker_type(cy::water::iribarren_number(wave))),
                static_cast<int>(cy::water::BreakerType::Spilling));
    CY_CHECK_EQ(cy::water::plunge_amount(cy::water::iribarren_number(wave)), 0.0F);
    wave.beach_slope = 0.08F;
    const f32 plunging = cy::water::iribarren_number(wave);
    CY_CHECK_EQ(static_cast<int>(cy::water::breaker_type(plunging)),
                static_cast<int>(cy::water::BreakerType::Plunging));
    CY_CHECK_GT(cy::water::plunge_amount(plunging), 0.9F);
    wave.beach_slope = 0.4F;
    CY_CHECK_EQ(static_cast<int>(cy::water::breaker_type(cy::water::iribarren_number(wave))),
                static_cast<int>(cy::water::BreakerType::Surging));
}

CY_TEST_CASE("surf: the profile keeps its mean, peaks at the crest and steepens its front") {
    const SurfWave wave = beach_wave();
    const f32 break_depth = cy::water::breaking_depth(wave);
    for (const f32 share : {2.0F, 1.0F, 0.6F}) {
        const auto state = cy::water::surf_state(wave, break_depth, break_depth * share);
        constexpr u32 kSamples = 720;
        f32 mean = 0.0F;
        f32 steepest_front = 0.0F;
        f32 steepest_back = 0.0F;
        f32 previous = cy::water::surf_profile(state, 0.0F, 1.0F).elevation;
        for (u32 i = 1; i <= kSamples; ++i) {
            const f32 phase = kTwoPi * static_cast<f32>(i) / kSamples;
            const auto point = cy::water::surf_profile(state, phase, 1.0F);
            mean += point.elevation / kSamples;
            CY_CHECK_LE(point.elevation,
                        cy::water::surf_profile(state, 0.0F, 1.0F).elevation + 1e-5F);
            // The front is the end of the cycle, rising to the next crest.
            const f32 rise = point.elevation - previous;
            (i > kSamples / 2 ? steepest_front : steepest_back) =
                std::max(i > kSamples / 2 ? steepest_front : steepest_back, std::fabs(rise));
            previous = point.elevation;
            CY_CHECK_GE(point.foam, 0.0F);
            CY_CHECK_LE(point.foam, 1.0F);
        }
        CY_CHECK_LT(std::fabs(mean), 0.05F * state.height);
        if (share < 1.0F) {
            CY_CHECK_GT(steepest_front, 2.0F * steepest_back);
            CY_CHECK_GT(cy::water::surf_profile(state, -0.1F, 1.0F).foam, 0.5F);
        } else {
            CY_CHECK_EQ(cy::water::surf_profile(state, -0.1F, 1.0F).foam, 0.0F);
        }
    }
    // The crest leans toward the beach only for a plunging break.
    const auto near_break = cy::water::surf_state(wave, break_depth, break_depth * 1.01F);
    CY_CHECK_GT(cy::water::surf_profile(near_break, 0.0F, 1.0F).forward, 0.2F * near_break.height);
    CY_CHECK_EQ(cy::water::surf_profile(near_break, 0.0F, 0.0F).forward, 0.0F);
}

CY_TEST_CASE("surf: the swash runs up to Hunt's run-up and drains back") {
    const SurfWave wave = beach_wave();
    const f32 runup = cy::water::swash_runup(wave);
    CY_CHECK_NEAR(runup, cy::water::iribarren_number(wave) * wave.height_metres, 1e-5F);
    CY_CHECK_NEAR(cy::water::swash_level(runup, 0.0F), 0.0F, 1e-6F);
    CY_CHECK_NEAR(cy::water::swash_level(runup, 0.3F * kTwoPi), runup, 1e-4F);
    // The uprush is quicker than the drain.
    CY_CHECK_GT(cy::water::swash_level(runup, 0.15F * kTwoPi),
                cy::water::swash_level(runup, 0.85F * kTwoPi));
    for (u32 i = 0; i < 100; ++i) {
        const f32 level = cy::water::swash_level(runup, kTwoPi * static_cast<f32>(i) / 100.0F);
        CY_CHECK_GE(level, 0.0F);
        CY_CHECK_LE(level, runup + 1e-5F);
    }
}

CY_TEST_CASE("surf: the sea's rms height and period reach the beach, the swell's when it leads") {
    cy::water::OceanParams sea;
    sea.wind_speed_mps = 9.0F;
    cy::water::OceanReport report;
    CY_REQUIRE(cy::water::build_ocean_model(sea, 0, report).has_value());
    const auto wind = cy::water::surf_wave_of(sea, 0.05F);
    CY_CHECK_NEAR(wind.height_metres, report.significant_height_metres / std::sqrt(2.0F), 1e-5F);
    CY_CHECK_NEAR(wind.period_seconds, report.peak_period_seconds, 1e-5F);
    CY_CHECK_EQ(wind.beach_slope, 0.05F);

    cy::water::OceanParams swell = sea;
    swell.swell_height_metres = 2.5F;
    swell.swell_period_seconds = 14.0F;
    const auto long_period = cy::water::surf_wave_of(swell, 0.05F);
    CY_CHECK_GT(long_period.height_metres, wind.height_metres);
    CY_CHECK_EQ(long_period.period_seconds, 14.0F);

    cy::water::OceanParams storm = sea;
    storm.wind_speed_mps = 18.0F;
    CY_CHECK_GT(cy::water::surf_wave_of(storm, 0.05F).height_metres, wind.height_metres);
    cy::water::OceanParams dead = sea;
    dead.wind_speed_mps = 0.0F;
    CY_CHECK_EQ(cy::water::surf_wave_of(dead, 0.05F).height_metres, 0.0F);
}
