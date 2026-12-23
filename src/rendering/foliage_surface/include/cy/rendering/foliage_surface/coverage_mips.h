// SPDX-License-Identifier: MIT
#pragma once
// A cut-out texture's mip chain. An averaged alpha loses its extremes, so a leaf that covers half
// its texels at level 0 covers a tenth of them at level 5 and the tree goes bald with distance.
// Each level here has its alpha scaled until the cutoff keeps the share of texels level 0 keeps.

#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>

#include <vector>

namespace cy::rendering::foliage {

/// The share of an RGBA8 image's texels whose alpha the cutoff keeps.
[[nodiscard]] f32 alpha_coverage(Span<const u8> rgba, f32 cutoff) noexcept;

/// Every level of `rgba`, level 0 first and unchanged, tightly packed, down to one texel. `srgb`
/// averages the colour in linear light. Empty when the extents are zero, are not powers of two or
/// do not match the pixels. A cutoff of zero averages alpha and leaves it.
[[nodiscard]] std::vector<u8> build_coverage_mips(Span<const u8> rgba, u32 width, u32 height,
                                                  f32 cutoff, bool srgb);

/// How many levels that is.
[[nodiscard]] u32 mip_count(u32 width, u32 height) noexcept;

}  // namespace cy::rendering::foliage
