// SPDX-License-Identifier: MIT
#pragma once
// The motion `AuthoredFrame::motion_texels` captured, in pixels.

#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>

#include <cmath>

namespace cy::sample::editor_window {

[[nodiscard]] inline f32 half_value(u32 bits) noexcept {
    const f32 sign = (bits & 0x8000U) != 0U ? -1.0F : 1.0F;
    const auto exponent = static_cast<i32>((bits >> 10U) & 0x1FU);
    const auto mantissa = static_cast<f32>(bits & 0x3FFU);
    return exponent == 0 ? sign * std::ldexp(mantissa, -24)
                         : sign * std::ldexp(mantissa + 1024.0F, exponent - 25);
}

/// Where a pixel's surface was in the last frame, from where it is.
[[nodiscard]] inline Vec2 motion_pixels(u32 texel, u32 width, u32 height) noexcept {
    return {half_value(texel & 0xFFFFU) * static_cast<f32>(width),
            half_value(texel >> 16U) * static_cast<f32>(height)};
}

}  // namespace cy::sample::editor_window
