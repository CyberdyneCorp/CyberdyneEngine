// SPDX-License-Identifier: MIT
// map_layer_pack.cpp — the cooked layers packed into what the ground's shader reads: `pack_layers`
// of map_layers.h. Apart from the cook of them, because a game packs and never cooks.

#include <cy/rendering/layered_surface/layered_surface.h>

#include <algorithm>
#include <cmath>

#include "map_layers.h"

namespace sample::rts::map {

using cy::Status;
using cy::usize;
namespace layered = cy::rendering::layered;

Status pack_layers(const LayerSet& layers, const LayerSlots& slots, u32 features,
                   const layered::ShoreLook& shore, const TerrainData& terrain,
                   cy::Array<u32>& out) noexcept {
    layered::SurfaceRegion region;
    region.index_slot = slots.indices;
    region.weight_slot = slots.weights;
    region.map_edge = layers.indices.width;
    region.metres = layers.metres;
    region.features = features;
    region.shore = shore;
    region.ground.samples = cy::Span<const u16>(terrain.heights.data(), terrain.heights.size());
    region.ground.edge = terrain.edge;
    region.ground.spacing = terrain.spacing;
    region.ground.lowest = terrain.height_min;
    region.ground.highest = terrain.height_max;
    layered::SurfaceLayer packed[kMaxSurfaceLayers];
    const auto count = static_cast<u32>(std::min<usize>(layers.layers.size(), kMaxSurfaceLayers));
    for (u32 index = 0; index < count; ++index) {
        const LayerSurface& layer = layers.layers[index];
        const u32 first = slots.first_texture + (index * kTexturesPerLayer);
        packed[index].colour_slot = first;
        packed[index].normal_slot = first + 1U;
        packed[index].data_slot = first + 2U;
        packed[index].metres = layer.metres;
        packed[index].flags = layer.keeps_pattern ? layered::kLayerKeepsPattern : 0U;
    }
    return layered::pack_layer_table(region, cy::Span<const layered::SurfaceLayer>(packed, count),
                                     out);
}

}  // namespace sample::rts::map
