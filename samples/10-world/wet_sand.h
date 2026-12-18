// SPDX-License-Identifier: MIT
#pragma once

#include "coastal_swash.h"

#include <array>
#include <cstddef>

namespace cy::sample::world {

// Static fixture coordinates relative to World::centre(). Keep the packed
// row stride and scale in sync with wetSand() in world.slang.
struct WetSand {
    static constexpr int width = 48;
    static constexpr int rows = 160;
    static constexpr int kHalfWidth = width / 2;
    static constexpr int kHalfRows = rows / 2;
    using Field = std::array<float, static_cast<std::size_t>(width) * rows>;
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
                const int column = (i % width) - kHalfWidth;
                const int row = (i / width) - kHalfRows;
                depth[static_cast<std::size_t>(i)] =
                    bed(static_cast<float>(column) * 0.25F, static_cast<float>(row) * 0.25F);
            }
        }
        last_seconds = seconds;
        for (float& value : coverage) {
            value = std::max(0.0F, value - (dt / 2.4F));
        }
        return true;
    }

    static Point point(float x, float z, float height, float foam) noexcept {
        return {(x * 4.0F) + static_cast<float>(kHalfWidth),
                (z * 4.0F) + static_cast<float>(kHalfRows), height, foam};
    }

    void contact(std::size_t i, float height, float foam) noexcept {
        const float column = depth[i] + height;
        if (!(column > 0.0F)) {
            return;  // Includes unresolved beds.
        }
        const float wet =
            coastal_ramp(0.0F, 0.065F, column) * (0.8F + (0.2F * std::clamp(foam, 0.0F, 1.0F)));
        coverage[i] = std::max(coverage[i], wet);
    }

    // Scan only the triangle's clipped bounds. Interpolate the same surface
    // the depth test sees, including horizontal displacement and crest gain.
    void triangle(Point a, Point b, Point c) noexcept {
        const float left = std::max(0.0F, std::min({a.x, b.x, c.x}));
        const float right = std::min(static_cast<float>(width - 1), std::max({a.x, b.x, c.x}));
        const float top = std::max(0.0F, std::min({a.z, b.z, c.z}));
        const float bottom = std::min(static_cast<float>(rows - 1), std::max({a.z, b.z, c.z}));
        if (left > right || top > bottom) {
            return;
        }
        const float bx = b.x - a.x;
        const float bz = b.z - a.z;
        const float cx = c.x - a.x;
        const float cz = c.z - a.z;
        const float det = (bx * cz) - (bz * cx);
        if (std::abs(det) < 1e-6F) {
            return;
        }
        for (int z = static_cast<int>(std::ceil(top)); z <= static_cast<int>(bottom); ++z) {
            for (int x = static_cast<int>(std::ceil(left)); x <= static_cast<int>(right); ++x) {
                const float px = static_cast<float>(x) - a.x;
                const float pz = static_cast<float>(z) - a.z;
                const float u = ((px * cz) - (pz * cx)) / det;
                const float v = ((pz * bx) - (px * bz)) / det;
                const float w = 1.0F - u - v;
                if (std::min({u, v, w}) >= -1e-5F) {
                    contact((static_cast<std::size_t>(z) * width) + static_cast<std::size_t>(x),
                            (w * a.height) + (u * b.height) + (v * c.height),
                            (w * a.foam) + (u * b.foam) + (v * c.foam));
                }
            }
        }
    }
};
}  // namespace cy::sample::world
