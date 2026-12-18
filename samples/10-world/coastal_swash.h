// SPDX-License-Identifier: MIT
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace cy::sample::world {

// The pipeline warmup draws after configure() creates ring topology but
// before the first build() supplies vertices. Neither the CPU contact pass
// nor the draw may consume those indices until the surface exists.
template <class Indices>
[[nodiscard]] Indices drawable_ocean_indices(std::size_t vertex_count, Indices indices) noexcept {
    return vertex_count == 0 ? Indices{} : indices;
}

inline constexpr std::uint32_t kOceanRingQuads = 32;

// The ocean stitches fine midpoints before swash. Applying nonlinear runup
// independently at those points opens the edge again. Only y changed.
template <class Vertex>
void stitch_swash(Vertex* vertices, std::size_t count) noexcept {
    constexpr std::size_t side = kOceanRingQuads + 1;
    constexpr std::size_t ring = side * side;
    const auto midpoint = [vertices](std::size_t i, std::size_t step) {
        vertices[i].position.y =
            (vertices[i - step].position.y + vertices[i + step].position.y) * 0.5F;
    };
    for (std::size_t base = 0; base + (2 * ring) <= count; base += ring) {
        for (std::size_t odd = 1; odd < kOceanRingQuads; odd += 2) {
            midpoint(base + odd, 1);
            midpoint(base + (kOceanRingQuads * side) + odd, 1);
            midpoint(base + (odd * side), side);
            midpoint(base + (odd * side) + kOceanRingQuads, side);
        }
    }
}

struct CoastalSwash {
    float height;
    float normal_scale;
    float foam;
};

inline float coastal_ramp(float lo, float hi, float x) noexcept {
    const float t = std::clamp((x - lo) / (hi - lo), 0.0F, 1.0F);
    return t * t * (3.0F - (2.0F * t));
}

/// Visual only. Depth is positive below mean sea level and comes from resolved terrain.
inline CoastalSwash coastal_swash(float depth, float wave, float breaker) noexcept {
    if (!std::isfinite(depth) || depth >= 4.0F) {
        return {wave, 1.0F, 0.0F};
    }
    const float shelf = 1.0F - coastal_ramp(1.2F, 4.0F, depth);
    const float wet = coastal_ramp(-0.26F, 0.85F, depth);
    const float scale = wet * (1.0F + (0.23F * shelf));
    // A narrow positive crest can climb the bed; a trough never wets dry terrain.
    const float runup = std::clamp(wave, 0.0F, 0.32F) * (1.0F - coastal_ramp(0.0F, 0.65F, depth)) *
                        coastal_ramp(-0.32F, -0.10F, depth);
    const float height = (wave * scale) + runup;
    const float column = depth + height;
    const float crest = coastal_ramp(0.01F, 0.22F, wave);
    const float band =
        coastal_ramp(0.01F, 0.08F, column) * (1.0F - coastal_ramp(0.11F, 0.55F, column));
    const float foam =
        shelf * band * std::max(0.82F * crest, 0.44F * std::clamp(breaker, 0.0F, 1.0F));
    return {height, scale, foam};
}

/// Modulate incoming crests in displaced, scene-local metres. Two oblique bands
/// move with the surface without a per-frame random seed or a second wave clock.
inline CoastalSwash varied_coastal_swash(float depth, float wave, float breaker, float x,
                                         float z) noexcept {
    // Written so that a NaN depth is not eligible.
    const bool eligible = depth > -0.32F && depth < 2.4F && wave > 0.0F;
    if (!eligible) {
        return coastal_swash(depth, wave, breaker);
    }
    const float envelope =
        coastal_ramp(0.0F, 0.18F, wave) * (1.0F - coastal_ramp(0.55F, 2.4F, depth));
    const float group = (0.63F * std::sin((0.38F * x) + (0.69F * z))) +
                        (0.37F * std::sin((1.17F * x) - (0.91F * z)));
    const float gain = 1.0F + (0.24F * envelope * group);
    auto shore = coastal_swash(depth, wave * gain, breaker);
    shore.normal_scale *= gain;
    // Thin weak sections of the same wet band, retaining the original dry cutoff.
    shore.foam *= 1.0F - (envelope * 0.88F * (1.0F - coastal_ramp(-0.58F, 0.28F, group)));
    return shore;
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
    const float phase = (seconds * 1.7F) + jitter;
    const float age = (phase - std::floor(phase)) / 0.58F;
    if (age >= 1.0F) {
        return {};
    }
    const float envelope = coastal_ramp(0.0F, 0.11F, age) * (1.0F - coastal_ramp(0.58F, 1.0F, age));
    return {0.04F + ((0.65F + (foam * 0.60F)) * (4.0F * age * (1.0F - age))),
            (0.10F + (0.09F * jitter)) * envelope, (jitter - 0.5F) * age * 0.58F};
}

}  // namespace cy::sample::world
