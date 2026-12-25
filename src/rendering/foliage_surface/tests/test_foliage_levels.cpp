// SPDX-License-Identifier: MIT
// unit.rendering_foliage_surface — a cut-out's mip chain and a plant's levels, with no device.

#include <cy/rendering/foliage_surface/coverage_mips.h>
#include <cy/rendering/foliage_surface/level_fade.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

using namespace cy::rendering::foliage;
using cy::f32;
using cy::Span;
using cy::u32;
using cy::u64;
using cy::u8;
using cy::usize;
using cy::render::MeshLod;
using cy::rendering::kInvalidLod;
using cy::rendering::LodSettings;

constexpr f32 kCutoff = 0.5F;

/// Leaves a few texels wide over an empty ground: what a spray of foliage does to an average.
[[nodiscard]] std::vector<u8> leaves(u32 edge) {
    std::vector<u8> image(static_cast<usize>(edge) * edge * 4U, 0U);
    for (u32 y = 0; y < edge; ++y) {
        for (u32 x = 0; x < edge; ++x) {
            u8* texel = &image[((static_cast<usize>(y) * edge) + x) * 4U];
            texel[0] = 60;
            texel[1] = 120;
            texel[2] = 30;
            // Three texels in sixteen, scattered.
            u32 scattered = ((x + (y * edge)) * 747796405U) + 2891336453U;
            scattered = ((scattered >> 13U) ^ scattered) * 277803737U;
            texel[3] = ((scattered >> 22U) ^ scattered) % 16U < 3U ? 255 : 0;
        }
    }
    return image;
}

[[nodiscard]] Span<const u8> level_of(const std::vector<u8>& chain, u32 edge, u32 level) {
    usize at = 0;
    for (u32 above = 0; above < level; ++above) {
        const usize side = edge >> above;
        at += side * side * 4U;
    }
    const usize side = edge >> level;
    return {chain.data() + at, side * side * 4U};
}

constexpr MeshLod lod(f32 threshold) noexcept {
    MeshLod level;
    level.screen_coverage_threshold = threshold;
    return level;
}

}  // namespace

CY_TEST_CASE("every level of a cut-out keeps the share of the leaf the first one keeps") {
    constexpr u32 kEdge = 64;
    const std::vector<u8> image = leaves(kEdge);
    const Span<const u8> pixels(image.data(), image.size());
    const f32 wanted = alpha_coverage(pixels, kCutoff);
    CY_REQUIRE(wanted > 0.1F);
    CY_REQUIRE(wanted < 0.3F);

    // Averaged as linear colour: the subject is alpha, and the sRGB curve was most of the cost.
    const std::vector<u8> kept = build_coverage_mips(pixels, kEdge, kEdge, kCutoff, false);
    CY_REQUIRE(kept.size() > image.size());
    CY_CHECK(std::equal(image.begin(), image.end(), kept.begin()));
    for (u32 level = 1; level <= 3U; ++level) {
        CY_CHECK_LE(std::fabs(alpha_coverage(level_of(kept, kEdge, level), kCutoff) - wanted),
                    0.06F);
    }
}

CY_TEST_CASE("a plain average loses the same leaf, which is why the levels keep its share") {
    constexpr u32 kEdge = 64;
    const std::vector<u8> image = leaves(kEdge);
    const Span<const u8> pixels(image.data(), image.size());
    const f32 wanted = alpha_coverage(pixels, kCutoff);
    const std::vector<u8> averaged = build_coverage_mips(pixels, kEdge, kEdge, 0.0F, false);
    CY_REQUIRE_FALSE(averaged.empty());
    CY_CHECK_LT(alpha_coverage(level_of(averaged, kEdge, 3), kCutoff), wanted * 0.25F);
}

CY_TEST_CASE("a cut-out's mips are the same bytes on every machine") {
    // Every byte in every channel, unrelated to its neighbours. A digest and not a second run: two
    // runs on one machine agree whatever its compiler fused and its C library rounds.
    constexpr u32 kEdge = 64;
    std::vector<u8> image(static_cast<usize>(kEdge) * kEdge * 4U);
    for (u32 at = 0; at < image.size(); ++at) {
        image[at] = static_cast<u8>((at * 2654435761U) >> 24U);
    }
    u64 digest = 0xCBF2'9CE4'8422'2325U;
    for (const u8 byte :
         build_coverage_mips({image.data(), image.size()}, kEdge, kEdge, kCutoff, true)) {
        digest = (digest ^ byte) * 0x0000'0100'0000'01B3U;
    }
    CY_CHECK_EQ(digest, 0x2F67'BFF5'487D'0CBAU);
}

CY_TEST_CASE("an empty cut-out stays empty and a whole one stays whole") {
    for (const u8 alpha : {u8{0}, u8{255}}) {
        std::vector<u8> image(static_cast<usize>(32U) * 32U * 4U, alpha);
        const std::vector<u8> chain =
            build_coverage_mips({image.data(), image.size()}, 32, 32, kCutoff, false);
        for (u32 level = 0; level < cy::rendering::foliage::mip_count(32, 32); ++level) {
            CY_CHECK_EQ(alpha_coverage(level_of(chain, 32, level), kCutoff),
                        alpha == 0 ? 0.0F : 1.0F);
        }
    }
}

CY_TEST_CASE("a mip chain refuses an image it cannot halve") {
    const std::vector<u8> image(static_cast<usize>(48U) * 32U * 4U, 255U);
    CY_CHECK(build_coverage_mips({image.data(), image.size()}, 48, 32, kCutoff, false).empty());
    CY_CHECK(build_coverage_mips({image.data(), image.size()}, 32, 32, kCutoff, false).empty());
}

CY_TEST_CASE("a receding plant hands each level over to the next with no jump between them") {
    const MeshLod chain[] = {lod(0.4F), lod(0.1F), lod(0.0F)};
    LodSettings settings;
    settings.hysteresis = 0.05F;
    settings.cross_fade_band = 0.3F;
    u32 previous = kInvalidLod;
    u32 faded = 0;
    f32 last_share[3] = {1.0F, 0.0F, 0.0F};
    for (u32 step = 0; step < 1000U; ++step) {
        const f32 coverage = 0.8F * std::exp2(-static_cast<f32>(step) / 200.0F);
        const LevelChoice choice = choose_levels({chain, 3}, coverage, settings, previous);
        // How much of the screen each level holds: the pair of a fade shares it out.
        f32 share[3] = {0.0F, 0.0F, 0.0F};
        CY_REQUIRE(choice.count >= 1U);
        if (choice.count == 1U) {
            CY_CHECK_EQ(choice.draws[0].fade, 0U);
            share[choice.draws[0].level] = 1.0F;
        } else {
            ++faded;
            CY_CHECK_EQ(choice.draws[0].fade & 0xFFU, choice.draws[1].fade & 0xFFU);
            CY_CHECK_EQ(choice.draws[0].fade & kFadeArriving, 0U);
            CY_CHECK_NE(choice.draws[1].fade & kFadeArriving, 0U);
            const f32 progress = static_cast<f32>(choice.draws[1].fade & 0xFFU) / 255.0F;
            share[choice.draws[0].level] = 1.0F - progress;
            share[choice.draws[1].level] = progress;
        }
        for (u32 level = 0; level < 3U; ++level) {
            CY_CHECK_LE(std::fabs(share[level] - last_share[level]), 0.35F);
            last_share[level] = share[level];
        }
    }
    CY_CHECK_GT(faded, 25U);
    CY_CHECK_EQ(previous, 2U);
}
