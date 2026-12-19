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

// The ocean stitches fine midpoints before the surf. Moving those points by
// the nonlinear surf independently opens the edge again: the surf lifts the
// surface and carries a plunging crest toward the beach, so all three
// coordinates are restitched.
template <class Vertex>
void stitch_swash(Vertex* vertices, std::size_t count) noexcept {
    constexpr std::size_t side = kOceanRingQuads + 1;
    constexpr std::size_t ring = side * side;
    const auto midpoint = [vertices](std::size_t i, std::size_t step) {
        auto& p = vertices[i].position;
        const auto& a = vertices[i - step].position;
        const auto& b = vertices[i + step].position;
        p.x = (a.x + b.x) * 0.5F;
        p.y = (a.y + b.y) * 0.5F;
        p.z = (a.z + b.z) * 0.5F;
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

inline float coastal_ramp(float lo, float hi, float x) noexcept {
    const float t = std::clamp((x - lo) / (hi - lo), 0.0F, 1.0F);
    return t * t * (3.0F - (2.0F * t));
}

struct CoastDroplet {
    float height;
    float radius;
    float drift;
};

/// Short deterministic bursts from the surf's whitewater. Stateless and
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
