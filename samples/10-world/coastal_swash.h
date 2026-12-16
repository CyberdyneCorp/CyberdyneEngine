// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>
#include <cmath>

namespace cy::sample::world {

struct CoastalSwash {
    float height;
    float normal_scale;
    float foam;
};

inline float coastal_ramp(float lo, float hi, float x) noexcept {
    const float t = std::clamp((x - lo) / (hi - lo), 0.0F, 1.0F);
    return t * t * (3.0F - 2.0F * t);
}

/// Visual only. Depth is positive below mean sea level and comes from resolved terrain.
inline CoastalSwash coastal_swash(float depth, float wave, float breaker) noexcept {
    if (!std::isfinite(depth) || depth >= 4.0F) {
        return {wave, 1.0F, 0.0F};
    }
    const float shelf = 1.0F - coastal_ramp(1.2F, 4.0F, depth);
    const float wet = coastal_ramp(-0.26F, 0.85F, depth);
    const float scale = wet * (1.0F + 0.23F * shelf);
    // A narrow positive crest can climb the bed; a trough never wets dry terrain.
    const float runup = std::clamp(wave, 0.0F, 0.32F) * (1.0F - coastal_ramp(0.0F, 0.65F, depth)) *
                        coastal_ramp(-0.32F, -0.10F, depth);
    const float height = wave * scale + runup;
    const float column = depth + height;
    const float crest = coastal_ramp(0.01F, 0.22F, wave);
    const float band =
        coastal_ramp(0.01F, 0.08F, column) * (1.0F - coastal_ramp(0.11F, 0.55F, column));
    const float foam =
        shelf * band * std::max(0.82F * crest, 0.44F * std::clamp(breaker, 0.0F, 1.0F));
    return {height, scale, foam};
}

}  // namespace cy::sample::world
