// SPDX-License-Identifier: MIT
// coverage_mips.cpp — see coverage_mips.h.

#include <cy/rendering/foliage_surface/coverage_mips.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>

namespace cy::rendering::foliage {
namespace {

/// One level in linear light, four floats a texel.
struct Level {
    u32 width = 0;
    u32 height = 0;
    std::vector<f32> texels;
};

[[nodiscard]] f32 to_linear(f32 value) noexcept {
    return value <= 0.04045F ? value / 12.92F : std::pow((value + 0.055F) / 1.055F, 2.4F);
}

[[nodiscard]] f32 to_srgb(f32 value) noexcept {
    return value <= 0.0031308F ? value * 12.92F : (1.055F * std::pow(value, 1.0F / 2.4F)) - 0.055F;
}

[[nodiscard]] u8 to_byte(f32 value) noexcept {
    return static_cast<u8>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
}

[[nodiscard]] Level decode(Span<const u8> rgba, u32 width, u32 height, bool srgb) {
    Level level{width, height, std::vector<f32>(rgba.size())};
    for (usize at = 0; at < rgba.size(); ++at) {
        const f32 value = static_cast<f32>(rgba[at]) / 255.0F;
        level.texels[at] = srgb && at % 4U != 3U ? to_linear(value) : value;
    }
    return level;
}

[[nodiscard]] Level halved(const Level& from) {
    Level to{std::max(from.width / 2U, 1U), std::max(from.height / 2U, 1U), {}};
    to.texels.resize(static_cast<usize>(to.width) * to.height * 4U);
    const u32 step_x = from.width / to.width;
    const u32 step_y = from.height / to.height;
    const f32 share = 1.0F / static_cast<f32>(step_x * step_y);
    for (u32 y = 0; y < from.height; ++y) {
        for (u32 x = 0; x < from.width; ++x) {
            const usize source = ((static_cast<usize>(y) * from.width) + x) * 4U;
            const usize target = ((static_cast<usize>(y / step_y) * to.width) + (x / step_x)) * 4U;
            for (usize channel = 0; channel < 4U; ++channel) {
                to.texels[target + channel] += from.texels[source + channel] * share;
            }
        }
    }
    return to;
}

/// The alpha scale under which `cutoff` keeps nearest to `wanted` of a level: the cutoff over the
/// alpha of the last texel kept. Averages of a few texels take a few values, so the texels that
/// share that alpha are kept or dropped together, whichever is nearer.
[[nodiscard]] f32 alpha_scale(const Level& level, f32 cutoff, f32 wanted) {
    std::vector<f32> alphas;
    alphas.reserve(level.texels.size() / 4U);
    for (usize at = 3; at < level.texels.size(); at += 4U) {
        alphas.push_back(level.texels[at]);
    }
    std::ranges::sort(alphas, std::greater<>());
    const f32 keep = wanted * static_cast<f32>(alphas.size());
    if (keep < 0.5F) {
        return 1.0F;
    }
    const auto at = std::min(static_cast<usize>(std::ceil(keep)), alphas.size()) - 1U;
    const auto tied = std::ranges::equal_range(alphas, alphas[at], std::greater<>());
    const auto above = static_cast<f32>(tied.begin() - alphas.begin());
    const auto with = static_cast<f32>(tied.end() - alphas.begin());
    const bool drop = above > 0.0F && keep - above < with - keep;
    const f32 last = drop ? *(tied.begin() - 1) : alphas[at];
    // An empty texel stays empty, whatever share that costs. Half a step over the cutoff, so the
    // rounding to eight bits lands on the kept side.
    return last > 0.0F ? (cutoff + (0.51F / 255.0F)) / last : 1.0F;
}

void encode(const Level& level, f32 scale, bool srgb, std::vector<u8>& out) {
    for (usize at = 0; at < level.texels.size(); ++at) {
        const f32 value = level.texels[at];
        if (at % 4U == 3U) {
            out.push_back(to_byte(value * scale));
        } else {
            out.push_back(to_byte(srgb ? to_srgb(value) : value));
        }
    }
}

}  // namespace

f32 alpha_coverage(Span<const u8> rgba, f32 cutoff) noexcept {
    if (rgba.size() < 4U) {
        return 0.0F;
    }
    usize kept = 0;
    for (usize at = 3; at < rgba.size(); at += 4U) {
        kept += static_cast<f32>(rgba[at]) / 255.0F >= cutoff ? 1U : 0U;
    }
    const usize texels = rgba.size() / 4U;
    return static_cast<f32>(kept) / static_cast<f32>(texels);
}

u32 mip_count(u32 width, u32 height) noexcept {
    return static_cast<u32>(std::bit_width(std::max(width, height)));
}

std::vector<u8> build_coverage_mips(Span<const u8> rgba, u32 width, u32 height, f32 cutoff,
                                    bool srgb) {
    if (!std::has_single_bit(width) || !std::has_single_bit(height) ||
        rgba.size() != static_cast<usize>(width) * height * 4U) {
        return {};
    }
    const f32 wanted = alpha_coverage(rgba, cutoff);
    std::vector<u8> out(rgba.begin(), rgba.end());
    // Averaged from the UNSCALED level above, so one level's correction is not in the next.
    Level level = decode(rgba, width, height, srgb);
    while (level.width > 1U || level.height > 1U) {
        level = halved(level);
        encode(level, cutoff > 0.0F ? alpha_scale(level, cutoff, wanted) : 1.0F, srgb, out);
    }
    return out;
}

}  // namespace cy::rendering::foliage
