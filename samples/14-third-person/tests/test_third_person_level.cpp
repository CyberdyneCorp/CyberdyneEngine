// SPDX-License-Identifier: MIT
// The hillside's package as the host loads it: the stone its pieces are drawn in, and its paving.

#include <cy/core/memory/system_allocator.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "map_load.h"

namespace {

using namespace sample::rts::map;

/// The longest normal in the full-size level of `texture`, whose texels are RGBA8.
[[nodiscard]] cy::f32 longest_normal(const TextureData& texture) {
    const std::size_t texels = static_cast<std::size_t>(texture.width) * texture.height;
    cy::f32 longest = 0.0F;
    for (std::size_t texel = 0; texel < texels; ++texel) {
        cy::f32 squared = 0.0F;
        for (std::size_t channel = 0; channel < 3; ++channel) {
            const cy::u8 byte = texture.pixels[(texel * 4U) + channel];
            const cy::f32 value = (static_cast<cy::f32>(byte) / 127.5F) - 1.0F;
            squared += value * value;
        }
        longest = std::max(longest, std::sqrt(squared));
    }
    return longest;
}

}  // namespace

CY_TEST_CASE("the hillside's package: its stone keeps its relief, and its paving its pattern") {
    MapContent content;
    LoadReport report;
    std::string detail;
    CY_REQUIRE(load_map(cy::system_allocator(cy::MemoryDomain::Assets), CY_THIRD_PERSON_PACKAGE,
                        content, report, detail, LayerTexels::Blocks)
                   .has_value());

    cy::u32 carved = 0;
    for (const MapMaterial& material : content.layout.materials) {
        if (material.normal == kNoTexture) {
            continue;
        }
        carved += 1;
        for (const cy::u32 image : {material.texture, material.normal, material.data}) {
            CY_REQUIRE(image < content.textures.size());
        }
        CY_CHECK(content.textures[material.texture].format == PixelFormat::Bc7);
        CY_CHECK(content.textures[material.data].format == PixelFormat::Bc7);
        // REGRESSION. The photographs' normals hold 255 for z. Read as it is, a sloped texel is
        // longer than one and leans too little, and the stone's relief flattens.
        const TextureData& normal = content.textures[material.normal];
        CY_REQUIRE(normal.format == PixelFormat::Rgba8);
        CY_CHECK_LT(longest_normal(normal), 1.02F);
    }
    CY_CHECK_EQ(carved, 3U);

    for (const LayerSurface& layer : content.layers.layers) {
        CY_CHECK_EQ(layer.keeps_pattern, layer.name == "flagstone");
    }
}
