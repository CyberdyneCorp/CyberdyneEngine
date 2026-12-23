// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_MAP_MATH_H
#define CY_SAMPLE_RTS_MAP_MATH_H
// map_math.h — the sRGB curve and a sine, out of nothing but what IEEE 754 rounds exactly.
//
// A C library's `pow` and `sin` differ in their last bits from one platform to the next, and a last
// bit that crosses a rounding is another byte in a texture, then another block, then another
// digest. Addition, multiplication, division and square root are the same everywhere, so a layer
// cooked on any machine is one set of bytes. The build does not contract them (CMakeLists.txt).

#include <cy/core/base/types.h>

#include <cmath>

namespace sample::rts::map {

/// The cube root of a positive number at most one.
[[nodiscard]] inline cy::f64 portable_cube_root(cy::f64 value) noexcept {
    // Newton's method from above only falls, until rounding stops it: there it has the root.
    cy::f64 root = 1.0;
    for (cy::u32 step = 0; step < 40U; ++step) {
        const cy::f64 next = ((2.0 * root) + (value / (root * root))) / 3.0;
        if (next >= root) {
            break;
        }
        root = next;
    }
    return root;
}

/// An sRGB-encoded value in [0, 1] to linear.
[[nodiscard]] inline cy::f32 portable_to_linear(cy::f32 encoded) noexcept {
    const auto c = static_cast<cy::f64>(encoded);
    if (c <= 0.04045) {
        return static_cast<cy::f32>(c / 12.92);
    }
    // x^2.4 is x^2 * x^0.4, and x^0.4 = (x^0.2)^2, whose fifth root Newton's method finds.
    const cy::f64 x = (c + 0.055) / 1.055;
    cy::f64 fifth = 1.0;
    for (cy::u32 step = 0; step < 40U; ++step) {
        const cy::f64 fourth = fifth * fifth * fifth * fifth;
        const cy::f64 next = ((4.0 * fifth) + (x / fourth)) / 5.0;
        if (next >= fifth) {
            break;
        }
        fifth = next;
    }
    return static_cast<cy::f32>(x * x * fifth * fifth);
}

/// A linear value in [0, 1] to sRGB.
[[nodiscard]] inline cy::f32 portable_to_srgb(cy::f32 linear) noexcept {
    const auto c = static_cast<cy::f64>(linear);
    if (c <= 0.0031308) {
        return static_cast<cy::f32>(c * 12.92);
    }
    // x^(1/2.4) is x^(5/12): the twelfth root, to the fifth.
    const cy::f64 twelfth = portable_cube_root(std::sqrt(std::sqrt(c)));
    const cy::f64 squared = twelfth * twelfth;
    return static_cast<cy::f32>((1.055 * squared * squared * twelfth) - 0.055);
}

/// The sine of `turns` whole turns.
[[nodiscard]] inline cy::f32 portable_sin_turns(cy::f64 turns) noexcept {
    // Into [-1/2, 1/2), folded into the quarter turn about zero, then the series.
    cy::f64 at = turns - std::floor(turns + 0.5);
    if (std::abs(at) > 0.25) {
        at = (at > 0.0 ? 0.5 : -0.5) - at;
    }
    const cy::f64 x = at * 6.283185307179586;
    cy::f64 term = x;
    cy::f64 sum = x;
    for (cy::u32 order = 1; order < 10U; ++order) {
        const cy::f64 k = 2.0 * static_cast<cy::f64>(order);
        term *= -(x * x) / (k * (k + 1.0));
        sum += term;
    }
    return static_cast<cy::f32>(sum);
}

/// The cosine of `turns` whole turns.
[[nodiscard]] inline cy::f32 portable_cos_turns(cy::f64 turns) noexcept {
    return portable_sin_turns(turns + 0.25);
}

}  // namespace sample::rts::map

#endif  // CY_SAMPLE_RTS_MAP_MATH_H
