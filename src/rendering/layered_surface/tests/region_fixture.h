// SPDX-License-Identifier: MIT
#pragma once
// A small region with textures made of arithmetic, shared by the processor's suite and the
// device's.
//
// Every texture differs from every other and none is symmetric, so reading the wrong slot, channel,
// axis or mip gives a different answer rather than the same one.

#include <cy/rendering/layered_surface/layered_surface.h>

#include <cy/core/memory/system_allocator.h>

#include <algorithm>
#include <vector>

namespace cy::rendering::layered::test {

/// An RGBA8 image and its box-filtered mips, owned.
struct OwnedImage {
    std::vector<u8> pixels;
    u32 edge = 0;
    u32 mips = 0;

    [[nodiscard]] TexelImage view() const noexcept {
        return TexelImage{Span<const u8>(pixels.data(), pixels.size()), edge, edge, mips, false};
    }
};

template <class Texel>
[[nodiscard]] OwnedImage make_image(u32 edge, bool chain, Texel&& texel) {
    OwnedImage image;
    image.edge = edge;
    image.mips = 1;
    for (u32 y = 0; y < edge; ++y) {
        for (u32 x = 0; x < edge; ++x) {
            for (u32 channel = 0; channel < 4U; ++channel) {
                image.pixels.push_back(texel(x, y, channel));
            }
        }
    }
    usize above = 0;
    for (u32 size = edge; chain && size > 1U; size /= 2U) {
        const u32 half = size / 2U;
        const usize level = image.pixels.size();
        for (u32 at = 0; at < half * half * 4U; ++at) {
            const u32 channel = at % 4U;
            const u32 x = ((at / 4U) % half) * 2U;
            const u32 y = ((at / 4U) / half) * 2U;
            const auto from = [&](u32 px, u32 py) {
                return static_cast<u32>(
                    image.pixels[above + ((((py * size) + px) * 4U) + channel)]);
            };
            const u32 sum = from(x, y) + from(x + 1U, y) + from(x, y + 1U) + from(x + 1U, y + 1U);
            image.pixels.push_back(static_cast<u8>((sum + 2U) / 4U));
        }
        above = level;
        ++image.mips;
    }
    return image;
}

/// A region of `layer_count` layers over 32 m whose map mixes four neighbouring layers a texel.
/// Images 0 and 1 are the layer map; layer i reads images 2 + 3i, 3 + 3i and 4 + 3i.
struct RegionFixture {
    std::vector<OwnedImage> images;
    std::vector<TexelImage> views;
    std::vector<SurfaceLayer> layers;
    SurfaceRegion region;
    std::vector<u16> heights;
    Array<u32> table{system_allocator(MemoryDomain::Renderer)};

    explicit RegionFixture(u32 layer_count) {
        constexpr u32 kMapEdge = 16;
        images.push_back(make_image(kMapEdge, false, [&](u32 x, u32 y, u32 channel) {
            return static_cast<u8>(((x / 5U) + (y / 3U) + channel) % layer_count);
        }));
        images.push_back(make_image(kMapEdge, false, [](u32 x, u32 y, u32 channel) {
            const u32 shares[4] = {130U + ((x * 7U) % 40U), 60U, 30U + ((y * 5U) % 20U), 10U};
            return static_cast<u8>(shares[channel]);
        }));
        for (u32 layer = 0; layer < layer_count; ++layer) {
            images.push_back(make_image(16, true, [layer](u32 x, u32 y, u32 channel) {
                const u32 mixed = (x * (11U + (layer * 2U))) + (y * (23U + channel)) +
                                  (((x * y) + (layer * 31U)) % 17U) + (channel * 53U);
                return static_cast<u8>(mixed % 251U);
            }));
            images.push_back(make_image(16, true, [layer](u32 x, u32 y, u32 channel) {
                return static_cast<u8>(90U +
                                       (((x * (5U + layer)) + (y * 3U) + (channel * 41U)) % 75U));
            }));
            images.push_back(make_image(16, true, [layer](u32 x, u32 y, u32 channel) {
                const u32 mixed = (x * (9U + layer)) + (y * 7U) + (channel * 61U);
                return static_cast<u8>(60U + (mixed % 180U));
            }));
            SurfaceLayer entry;
            entry.colour_slot = 2U + (layer * 3U);
            entry.normal_slot = 3U + (layer * 3U);
            entry.data_slot = 4U + (layer * 3U);
            entry.metres = 1.5F + (static_cast<f32>(layer) * 0.7F);
            entry.normal_strength = 0.8F + (static_cast<f32>(layer) * 0.05F);
            entry.tint = Vec3{1.0F, 0.9F, 0.8F};
            entry.flags = layer == 1U ? kLayerKeepsPattern : 0U;
            layers.push_back(entry);
        }
        for (const OwnedImage& image : images) {
            views.push_back(image.view());
        }
        region.index_slot = 0;
        region.weight_slot = 1;
        region.map_edge = kMapEdge;
        region.metres = 32.0F;
    }

    /// Rolling ground under the region, `highest` metres at most, on a lattice with an odd number
    /// of heights, so rows begin in either half of a word.
    void add_heights(f32 highest, f32 reach_metres) {
        constexpr u32 kEdge = 17;
        heights.clear();
        for (u32 z = 0; z < kEdge; ++z) {
            for (u32 x = 0; x < kEdge; ++x) {
                heights.push_back(static_cast<u16>(((x * 7919U) + (z * 15013U)) % 65521U));
            }
        }
        region.ground.samples = Span<const u16>(heights.data(), heights.size());
        region.ground.edge = kEdge;
        region.ground.spacing = region.metres / static_cast<f32>(kEdge - 1U);
        region.ground.lowest = 0.0F;
        region.ground.highest = highest;
        region.ground.reach_metres = reach_metres;
    }

    [[nodiscard]] Status pack() {
        return pack_layer_table(region, Span<const SurfaceLayer>(layers.data(), layers.size()),
                                table);
    }
    [[nodiscard]] ImageLayerTextures textures() const noexcept {
        return ImageLayerTextures(Span<const TexelImage>(views.data(), views.size()));
    }
};

}  // namespace cy::rendering::layered::test
