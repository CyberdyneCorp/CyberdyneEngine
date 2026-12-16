// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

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

struct CoastDroplet {
    float height;
    float radius;
    float drift;
};

/// Short deterministic bursts from the actual incoming swash coverage. Stateless and
/// presentation only; callers reject troughs, distant anchors and enforce a budget.
inline CoastDroplet coast_droplet(float foam, float seconds, std::uint32_t index) noexcept {
    if (foam < 0.065F || !std::isfinite(seconds)) {
        return {};
    }
    const std::uint32_t hash = index * 2654435761U;
    const float jitter = static_cast<float>((hash >> 16U) & 1023U) / 1024.0F;
    const float phase = seconds * 1.7F + jitter;
    const float age = (phase - std::floor(phase)) / 0.58F;
    if (age >= 1.0F) {
        return {};
    }
    const float envelope = coastal_ramp(0.0F, 0.11F, age) * (1.0F - coastal_ramp(0.58F, 1.0F, age));
    return {0.04F + (0.65F + foam * 0.60F) * (4.0F * age * (1.0F - age)),
            (0.10F + 0.09F * jitter) * envelope, (jitter - 0.5F) * age * 0.58F};
}

}  // namespace cy::sample::world
