// SPDX-License-Identifier: MIT
// coverage_mips.cpp — see coverage_mips.h.

#include <cy/rendering/foliage_surface/coverage_mips.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>
#include <iterator>

namespace cy::rendering::foliage {
namespace {

/// One level in linear light, four floats a texel.
struct Level {
    u32 width = 0;
    u32 height = 0;
    std::vector<f32> texels;
};

/// An sRGB value in [0, 1] in linear light, out of nothing but what IEEE 754 rounds exactly. A C
/// library's `pow` differs in its last bits from one platform to the next, and a cook's bytes may
/// not.
[[nodiscard]] f32 to_linear(f64 encoded) noexcept {
    if (encoded <= 0.04045) {
        return static_cast<f32>(encoded / 12.92);
    }
    // x^2.4 is x^2 * (x^0.2)^2. Newton's method for the fifth root only falls from one, until
    // rounding stops it.
    const f64 x = (encoded + 0.055) / 1.055;
    f64 fifth = 1.0;
    for (u32 step = 0; step < 40U; ++step) {
        const f64 fourth = fifth * fifth * fifth * fifth;
        const f64 next = ((4.0 * fifth) + (x / fourth)) / 5.0;
        if (next >= fifth) {
            break;
        }
        fifth = next;
    }
    return static_cast<f32>(x * x * fifth * fifth);
}

/// Both directions of the curve, a byte at a time.
struct SrgbCurve {
    f32 linear[256] = {};
    /// The linear value halfway between each byte and the next.
    f32 between[255] = {};

    SrgbCurve() noexcept {
        for (u32 byte = 0; byte < 256U; ++byte) {
            linear[byte] = to_linear(static_cast<f64>(byte) / 255.0);
        }
        for (u32 byte = 0; byte < 255U; ++byte) {
            between[byte] = to_linear((static_cast<f64>(byte) + 0.5) / 255.0);
        }
    }

    [[nodiscard]] u8 encode(f32 value) const noexcept {
        return static_cast<u8>(std::ranges::upper_bound(between, value) - std::begin(between));
    }
};

[[nodiscard]] const SrgbCurve& srgb_curve() noexcept {
    static const SrgbCurve curve;
    return curve;
}

[[nodiscard]] u8 to_byte(f32 value) noexcept {
    return static_cast<u8>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
}

[[nodiscard]] Level decode(Span<const u8> rgba, u32 width, u32 height, bool srgb) {
    Level level{width, height, std::vector<f32>(rgba.size())};
    for (usize at = 0; at < rgba.size(); ++at) {
        level.texels[at] = srgb && at % 4U != 3U ? srgb_curve().linear[rgba[at]]
                                                 : static_cast<f32>(rgba[at]) / 255.0F;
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
            out.push_back(srgb ? srgb_curve().encode(value) : to_byte(value));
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
