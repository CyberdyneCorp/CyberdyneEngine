// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_RTS_MAP_LAYERS_H
#define CY_SAMPLE_RTS_MAP_LAYERS_H
// map_layers.h — the terrain's layers as textures: cooked beside the baked albedo, and packed into
// the table `cy/layered_surface.slang` shades the ground from.
//
//   the layer map     which four layers each texel holds and their weights, from `GroundWeights`,
//                     the function the bake reads: the same roads, the same shore, the same rock
//   a layer's colour  the bake's own formula over one repeat
//   its surface       its normal, and its roughness, occlusion and height: the content image's
//                     companion normal and data maps where the source names them (`surface`), and
//                     otherwise the slope of the height itself
//
// The three are block compressed. The third is half the edge of the first two: a height decides
// which of two layers shows, a roughness and an occlusion shade one, and none of them draws detail.
//
// A layer whose detail is `noise` or `rows` has no image to read. Its textures are computed here,
// periodic, from the detail it declares, and stand in until there is art for it.

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>

#include <string>
#include <vector>

#include "map_format.h"
#include "map_ground.h"
#include "map_source.h"

namespace cy::rendering::layered {
struct ShoreLook;
}

namespace sample::rts::map {

/// What the bound of four layers a texel left out of the layer map.
struct DroppedLayers {
    /// Texels that lost a layer an eight-bit weight would have shown.
    u32 texels = 0;
    /// The heaviest loss: its weight, its layer, and where it is in world metres.
    f32 weight = 0.0F;
    u32 layer = 0;
    f32 x = 0.0F;
    f32 z = 0.0F;
};

/// Texels along an edge of the layer map, and of a layer's textures: what the cook computes one at,
/// and the most it keeps of a photographed one.
struct LayerEdges {
    u32 map = 512;
    u32 texture = 1024;
};

/// Cook `out.layers` from the source, its decoded textures and the cooked terrain.
[[nodiscard]] cy::Status cook_layers(const MapSource& source, const std::vector<Image>& images,
                                     const std::string& content_root, const LayerEdges& edges,
                                     MapContent& out, DroppedLayers& dropped, std::string& detail);

/// Where a renderer put the set's textures in the table its shaders index.
struct LayerSlots {
    u32 indices = 0;
    u32 weights = 0;
    /// The first layer texture; the rest follow in the set's order.
    u32 first_texture = 0;
};

/// The words `cy/layered_surface.slang` reads, for a set whose textures are at `slots`. `features`
/// is `cy::rendering::layered`'s, and is what a quality tier turns down. `shore` is how the lake
/// meets the ground, and `terrain` the heights a mesh standing on it meets it by.
[[nodiscard]] cy::Status pack_layers(const LayerSet& layers, const LayerSlots& slots, u32 features,
                                     const cy::rendering::layered::ShoreLook& shore,
                                     const TerrainData& terrain, cy::Array<u32>& out) noexcept;

}  // namespace sample::rts::map

#endif  // CY_SAMPLE_RTS_MAP_LAYERS_H
