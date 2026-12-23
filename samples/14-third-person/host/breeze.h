// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_THIRD_PERSON_BREEZE_H
#define CY_SAMPLE_THIRD_PERSON_BREEZE_H
// breeze.h — the one wind over the hillside. The trees and the grass both take it from here, so
// they lean the same way, sway to the same clock and feel the same gusts.

#include <cy/core/base/types.h>
#include <cy/core/math/scalar.h>
#include <cy/core/math/vec.h>
#include <cy/foliage/wind.h>

#include <cmath>

namespace sample::tps {

struct Breeze {
    /// Metres a second, in world axes.
    cy::Vec3 wind{0.0F, 0.0F, 0.0F};
    /// The run's time, wrapped where the sway repeats so that it stays exact in an hour's play.
    cy::f32 seconds = 0.0F;
};

/// The air at one of the run's sixty frames a second.
[[nodiscard]] inline Breeze breeze_at(cy::u64 frame) noexcept {
    constexpr cy::Vec3 kMean{2.6F, 0.0F, 1.5F};
    constexpr cy::f32 kGust = 0.35F;
    /// Divides `kWindPeriodSeconds`, so the gusts wrap with the sway.
    constexpr cy::f32 kGustSeconds = 10.0F;
    constexpr auto kPeriodFrames = static_cast<cy::u64>(cy::foliage::kWindPeriodSeconds) * 60U;
    const cy::f32 seconds = static_cast<cy::f32>(frame % kPeriodFrames) / 60.0F;
    const cy::f32 gust = std::sin(seconds * cy::math::kTwoPi / kGustSeconds);
    return {kMean * (1.0F + (kGust * gust)), seconds};
}

}  // namespace sample::tps

#endif  // CY_SAMPLE_THIRD_PERSON_BREEZE_H
