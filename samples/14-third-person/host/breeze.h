// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_THIRD_PERSON_BREEZE_H
#define CY_SAMPLE_THIRD_PERSON_BREEZE_H
// breeze.h — the one wind over the hillside. The trees and the grass both take it from here, so
// they lean the same way and sway to the same clock.
//
// IT IS STEADY. A plant sways at `seconds` times a rate that grows with the wind's speed, so a
// speed that came and went would sweep the sway's phase by more the longer the game had run, and
// after ten minutes the leaves would shake instead of sway. The gusts are in the response's own
// terms and, for the grass, in its phase across the ground.

#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>

namespace sample::tps {

struct Breeze {
    /// Metres a second, in world axes.
    cy::Vec3 wind{0.0F, 0.0F, 0.0F};
    cy::f32 seconds = 0.0F;
};

/// The air at one of the run's sixty frames a second.
[[nodiscard]] constexpr Breeze breeze_at(cy::u64 frame) noexcept {
    return {cy::Vec3{2.8F, 0.0F, 1.6F}, static_cast<cy::f32>(frame) / 60.0F};
}

}  // namespace sample::tps

#endif  // CY_SAMPLE_THIRD_PERSON_BREEZE_H
