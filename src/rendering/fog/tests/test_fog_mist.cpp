// SPDX-License-Identifier: MIT
// The density that makes a fog a mist, on the processor. `unit.rendering_fog`.
#include <cy/rendering/fog/medium.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>

using namespace cy::rendering::fog;
using cy::f32;
using cy::f64;
using cy::u32;
using cy::Vec3;

namespace {

/// The `index`th of a run of points that share no coordinate and no phase with the lattice.
Vec3 place(u32 index) {
    const f32 at = static_cast<f32>(index);
    return Vec3{at * 7.31F, at * 1.77F, at * -4.93F};
}

}  // namespace

CY_TEST_CASE("mist without strength is the even fog, exactly") {
    FogNoise noise;
    noise.drift = Vec3{5.0F, 0.0F, 1.0F};
    FogMedium medium;
    medium.height.extinction = 0.02F;
    const MediumSample even = sample_medium(medium, place(3), 0.3F);
    medium.height.noise = noise;
    const MediumSample same = sample_medium(medium, place(3), 0.3F);
    CY_CHECK_EQ(fog_noise_factor(noise, place(3)), 1.0F);
    CY_CHECK_EQ(same.extinction, even.extinction);
    CY_CHECK(same.sun_scattering == even.sun_scattering);
}

CY_TEST_CASE("mist is as dense as its fog on the whole, clear between banks and never negative") {
    FogNoise noise;
    noise.strength = 1.0F;
    noise.scale = 6.0F;
    constexpr u32 kPlaces = 1500;
    f32 sum = 0.0F;
    f32 least = 2.0F;
    f32 most = 0.0F;
    for (u32 index = 0; index < kPlaces; ++index) {
        const f32 factor = fog_noise_factor(noise, place(index));
        sum += factor;
        least = std::min(least, factor);
        most = std::max(most, factor);
    }
    CY_CHECK_NEAR(sum / static_cast<f32>(kPlaces), 1.0F, 0.06F);
    CY_CHECK(least >= 0.0F);
    CY_CHECK(least < 0.05F);
    CY_CHECK(most <= 2.0F);
    CY_CHECK(most > 1.9F);
    // Half the strength is half as far from even, at every place.
    FogNoise half = noise;
    half.strength = 0.5F;
    CY_CHECK_NEAR(fog_noise_factor(half, place(11)) - 1.0F,
                  (fog_noise_factor(noise, place(11)) - 1.0F) * 0.5F, 1.0e-5F);
}

CY_TEST_CASE("mist is smooth, across the lattice and across zero") {
    FogNoise noise;
    noise.strength = 1.0F;
    noise.scale = 4.0F;
    f32 last = fog_noise_factor(noise, Vec3{-9.0F, 0.3F, 0.7F});
    f32 steepest = 0.0F;
    for (u32 index = 1; index < 400; ++index) {
        const f32 now =
            fog_noise_factor(noise, Vec3{-9.0F + (static_cast<f32>(index) * 0.05F), 0.3F, 0.7F});
        steepest = std::max(steepest, std::fabs(now - last));
        last = now;
    }
    CY_CHECK(steepest < 0.1F);
}

CY_TEST_CASE("the wind carries mist whole, for days, and comes round without a seam") {
    FogNoise noise;
    noise.strength = 1.0F;
    noise.scale = 8.0F;
    const Vec3 wind{2.6F, 0.0F, -1.5F};
    // What was at a place is, ten seconds on, where the wind has taken it.
    FogNoise later = noise;
    later.drift = fog_noise_drift(wind, 10.0, noise.scale);
    const Vec3 moved = place(5) + (wind * 10.0F);
    CY_CHECK_NEAR(fog_noise_factor(later, moved), fog_noise_factor(noise, place(5)), 1.0e-3F);
    // A period of the pattern on, the pattern is where it was.
    const f64 round = static_cast<f64>(kFogNoisePeriod * noise.scale) / 2.0;
    const Vec3 before = fog_noise_drift(Vec3{2.0F, 0.0F, 0.0F}, round - 0.001, noise.scale);
    const Vec3 after = fog_noise_drift(Vec3{2.0F, 0.0F, 0.0F}, round + 0.001, noise.scale);
    CY_CHECK(before.x > after.x);
    noise.drift = before;
    later.drift = after;
    CY_CHECK_NEAR(fog_noise_factor(noise, place(9)), fog_noise_factor(later, place(9)), 5.0e-3F);
    // Three days on it is no further than a period away, and still moves smoothly.
    const f64 days = 3.0 * 86400.0;
    const Vec3 now = fog_noise_drift(wind, days, noise.scale);
    const Vec3 next = fog_noise_drift(wind, days + (1.0 / 60.0), noise.scale);
    CY_CHECK(std::fabs(now.x) < kFogNoisePeriod * noise.scale);
    CY_CHECK_NEAR(next.x - now.x, wind.x / 60.0F, 1.0e-3F);
}
