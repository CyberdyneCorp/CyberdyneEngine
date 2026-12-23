// SPDX-License-Identifier: MIT
// image_textures.cpp — the texture unit's part, on the processor: wrapping, trilinear, isotropic.

#include <cy/rendering/layered_surface/layered_surface.h>

#include <algorithm>
#include <cmath>

namespace cy::rendering::layered {
namespace {

[[nodiscard]] f32 to_linear(f32 encoded) noexcept {
    return encoded <= 0.04045F ? encoded / 12.92F : std::pow((encoded + 0.055F) / 1.055F, 2.4F);
}

[[nodiscard]] Vec4 lerp4(Vec4 a, Vec4 b, f32 t) noexcept {
    return a + ((b - a) * t);
}

/// Texel (x, y) of a level starting at byte `first`. Alpha is never sRGB-encoded.
[[nodiscard]] Vec4 texel(const TexelImage& image, usize first, u32 width, u32 x, u32 y) noexcept {
    const u8* at = image.pixels.data() + first + (((static_cast<usize>(y) * width) + x) * 4U);
    const Vec4 raw{static_cast<f32>(at[0]) / 255.0F, static_cast<f32>(at[1]) / 255.0F,
                   static_cast<f32>(at[2]) / 255.0F, static_cast<f32>(at[3]) / 255.0F};
    return image.srgb ? Vec4{to_linear(raw.x), to_linear(raw.y), to_linear(raw.z), raw.w} : raw;
}

[[nodiscard]] Vec4 bilinear(const TexelImage& image, u32 level, Vec2 uv) noexcept {
    usize first = 0;
    for (u32 above = 0; above < level; ++above) {
        first += static_cast<usize>(std::max(image.width >> above, 1U)) *
                 std::max(image.height >> above, 1U) * 4U;
    }
    const u32 width = std::max(image.width >> level, 1U);
    const u32 height = std::max(image.height >> level, 1U);
    const f32 x = ((uv.x - std::floor(uv.x)) * static_cast<f32>(width)) - 0.5F;
    const f32 y = ((uv.y - std::floor(uv.y)) * static_cast<f32>(height)) - 0.5F;
    const f32 left = std::floor(x);
    const f32 top = std::floor(y);
    // Minus one is the last texel: half a texel before the first, the wrap reads across the edge.
    const u32 x0 = (static_cast<u32>(static_cast<i32>(left) + static_cast<i32>(width))) % width;
    const u32 y0 = (static_cast<u32>(static_cast<i32>(top) + static_cast<i32>(height))) % height;
    const u32 x1 = (x0 + 1U) % width;
    const u32 y1 = (y0 + 1U) % height;
    const f32 across = x - left;
    return lerp4(
        lerp4(texel(image, first, width, x0, y0), texel(image, first, width, x1, y0), across),
        lerp4(texel(image, first, width, x0, y1), texel(image, first, width, x1, y1), across),
        y - top);
}

}  // namespace

Vec4 ImageLayerTextures::map_texel(u32 slot, u32 x, u32 y) const noexcept {
    const TexelImage& image = images_[slot];
    return texel(image, 0, image.width, std::min(x, image.width - 1U),
                 std::min(y, image.height - 1U));
}

Vec4 ImageLayerTextures::sample_grad(u32 slot, Vec2 uv, Vec2 ddx, Vec2 ddy) const noexcept {
    const TexelImage& image = images_[slot];
    const Vec2 size{static_cast<f32>(image.width), static_cast<f32>(image.height)};
    const f32 footprint = std::max(length(cwise_mul(ddx, size)), length(cwise_mul(ddy, size)));
    const f32 level = std::clamp(std::log2(std::max(footprint, 1.0e-8F)), 0.0F,
                                 static_cast<f32>(image.mips - 1U));
    const auto fine = static_cast<u32>(level);
    const u32 coarse = std::min(fine + 1U, image.mips - 1U);
    return lerp4(bilinear(image, fine, uv), bilinear(image, coarse, uv),
                 level - static_cast<f32>(fine));
}

}  // namespace cy::rendering::layered
