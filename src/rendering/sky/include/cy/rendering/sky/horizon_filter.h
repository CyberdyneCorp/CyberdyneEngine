// SPDX-License-Identifier: MIT

#pragma once

#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>

#include <algorithm>
#include <cmath>

namespace cy::rendering::sky {

/// Filter scene-linear clear sky before cloud composition. Each ring occupies
/// one contiguous row, ordered from zenith down. elevation_y returns the Y
/// component of a unit direction at the given vertex index.
template <class ElevationY>
void filter_sky_horizon(Span<Vec3> colours, usize stride, ElevationY elevation_y, f32 radius,
                        f32 altitude) noexcept {
    if (stride == 0 || colours.size() / stride < 3 || colours.size() % stride != 0 ||
        radius <= 0.0F) {
        return;
    }
    const f32 h = std::max(1.0F, altitude);
    const f32 dip = std::sqrt(h * ((2.0F * radius) + h)) / (radius + h);
    for (usize column = 0; column < stride; ++column) {
        Vec3 previous = colours[column];
        for (usize i = column + stride; i + stride < colours.size(); i += stride) {
            const Vec3 centre = colours[i];
            const f32 y = elevation_y(i);
            const f32 above = elevation_y(i - stride) - y;
            const f32 below = y - elevation_y(i + stride);
            const f32 width = std::min(0.10F, above + below);
            // Stabilise sub-ring motion near sea level where dip grows as sqrt(h).
            const f32 delta = std::abs(y + std::max(dip, width / 16.0F));
            if (delta < width && above > 0.0F && below > 0.0F) {
                const f32 x = delta / width;
                const f32 weight = 0.40F * (1.0F - (x * x * (3.0F - (2.0F * x))));
                const Vec3 linear =
                    (previous * below + colours[i + stride] * above) * (1.0F / (above + below));
                colours[i] = centre + (linear - centre) * weight;
            }
            // Keep the original neighbour so the filter never feeds back into itself.
            previous = centre;
        }
    }
}

}  // namespace cy::rendering::sky
