// SPDX-License-Identifier: MIT
#pragma once

#include "coastal_swash.h"

#include <array>

namespace cy::sample::world {

// Static fixture coordinates relative to World::centre(). Keep the packed
// row stride and scale in sync with wetSand() in world.slang.
struct WetSand {
    static constexpr int width = 48;
    static constexpr int rows = 160;
    using Field = std::array<float, width * rows>;
    Field depth{};
    Field coverage{};
    double last_seconds = -1.0;

    struct Point {
        float x, z, height, foam;
    };

    template <class Bed>
    bool begin(double seconds, float dt, Bed bed) noexcept {
        if (seconds == last_seconds) {
            return false;  // A held draw is not a step.
        }
        if (last_seconds < 0.0 || seconds < last_seconds) {
            coverage.fill(0.0F);
            for (int i = 0; i < width * rows; ++i) {
                depth[i] = bed((i % width - width / 2) * 0.25F, (i / width - rows / 2) * 0.25F);
            }
        }
        last_seconds = seconds;
        for (float& value : coverage) {
            value = std::max(0.0F, value - dt / 2.4F);
        }
        return true;
    }

    static Point point(float x, float z, float height, float foam) noexcept {
        return {x * 4 + width / 2, z * 4 + rows / 2, height, foam};
    }

    void contact(int i, float height, float foam) noexcept {
        const float column = depth[i] + height;
        if (!(column > 0.0F)) {
            return;  // Includes unresolved beds.
        }
        const float wet =
            coastal_ramp(0.0F, 0.065F, column) * (0.8F + 0.2F * std::clamp(foam, 0.0F, 1.0F));
        coverage[i] = std::max(coverage[i], wet);
    }

    // Scan only the triangle's clipped bounds. Interpolate the same surface
    // the depth test sees, including horizontal displacement and crest gain.
    void triangle(Point a, Point b, Point c) noexcept {
        const float left = std::max(0.0F, std::min({a.x, b.x, c.x}));
        const float right = std::min(float(width - 1), std::max({a.x, b.x, c.x}));
        const float top = std::max(0.0F, std::min({a.z, b.z, c.z}));
        const float bottom = std::min(float(rows - 1), std::max({a.z, b.z, c.z}));
        if (left > right || top > bottom) {
            return;
        }
        const float bx = b.x - a.x, bz = b.z - a.z, cx = c.x - a.x, cz = c.z - a.z;
        const float det = bx * cz - bz * cx;
        if (std::abs(det) < 1e-6F) {
            return;
        }
        for (int z = int(std::ceil(top)); z <= int(bottom); ++z) {
            for (int x = int(std::ceil(left)); x <= int(right); ++x) {
                const float u = ((x - a.x) * cz - (z - a.z) * cx) / det;
                const float v = ((z - a.z) * bx - (x - a.x) * bz) / det;
                const float w = 1 - u - v;
                if (std::min({u, v, w}) >= -1e-5F) {
                    contact(z * width + x, w * a.height + u * b.height + v * c.height,
                            w * a.foam + u * b.foam + v * c.foam);
                }
            }
        }
    }
};
}  // namespace cy::sample::world
