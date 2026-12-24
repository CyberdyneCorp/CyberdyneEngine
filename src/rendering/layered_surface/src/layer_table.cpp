// SPDX-License-Identifier: MIT
// layer_table.cpp — the table's words. The layout is stated in cy/layered_surface.slang's header.

#include <cy/rendering/layered_surface/layered_surface.h>

#include <bit>
#include <cmath>

namespace cy::rendering::layered {
namespace {

[[nodiscard]] bool positive(f32 value) noexcept {
    return std::isfinite(value) && value > 0.0F;
}

[[nodiscard]] Status validate(const SurfaceRegion& region,
                              Span<const SurfaceLayer> layers) noexcept {
    if (layers.empty() || layers.size() > kMaxRegionLayers) {
        return fail(ErrorCode::InvalidArgument, "a region has between 1 and 16 surface layers");
    }
    if (region.map_edge < 2 || !positive(region.metres)) {
        return fail(ErrorCode::InvalidArgument,
                    "a region's layer map needs two texels an edge and a size in metres");
    }
    if (!positive(region.tiling_break_repeats) || !positive(region.macro_metres) ||
        !positive(region.meso_metres)) {
        return fail(ErrorCode::InvalidArgument,
                    "a region's variation period or tiling-break cell is not positive");
    }
    if (!std::isfinite(region.height_sharpness) || region.height_sharpness < 0.0F) {
        return fail(ErrorCode::InvalidArgument, "a region's height sharpness is negative");
    }
    if (!positive(region.shore.reach_metres) || !std::isfinite(region.shore.shallows_metres) ||
        region.shore.shallows_metres < 0.0F) {
        return fail(ErrorCode::InvalidArgument,
                    "a shore's reach is not positive or its shallows are negative");
    }
    for (const SurfaceLayer& layer : layers) {
        if (!positive(layer.metres)) {
            return fail(ErrorCode::InvalidArgument, "a layer's repeat is not a size in metres");
        }
    }
    return ok();
}

}  // namespace

Status pack_layer_table(const SurfaceRegion& region, Span<const SurfaceLayer> layers,
                        Array<u32>& out) noexcept {
    if (Status valid = validate(region, layers); !valid) {
        return valid;
    }
    out.clear();
    const auto bits = [](f32 value) { return std::bit_cast<u32>(value); };
    const u32 header[kLayerTableHeaderWords] = {
        kLayerTableMagic,
        kLayerTableVersion,
        static_cast<u32>(layers.size()),
        kLayerRecordWords,
        kLayerTableHeaderWords,
        region.index_slot,
        region.weight_slot,
        region.map_edge,
        bits(region.metres),
        bits(region.height_sharpness),
        region.features,
        bits(region.tiling_break_repeats),
        bits(region.macro_metres),
        bits(region.macro_amplitude),
        bits(region.meso_metres),
        bits(region.meso_amplitude),
        bits(region.shore.reach_metres),
        bits(region.shore.shallows_metres),
        bits(region.shore.water_colour.x),
        bits(region.shore.water_colour.y),
        bits(region.shore.water_colour.z),
        bits(region.shore.water_roughness),
    };
    if (Status written = out.append(Span<const u32>(header, kLayerTableHeaderWords)); !written) {
        return written;
    }
    for (const SurfaceLayer& layer : layers) {
        const u32 record[kLayerRecordWords] = {
            layer.colour_slot,         layer.normal_slot,           layer.data_slot,
            bits(1.0F / layer.metres), bits(layer.normal_strength), bits(layer.tint.x),
            bits(layer.tint.y),        bits(layer.tint.z),          layer.flags,
        };
        if (Status written = out.append(Span<const u32>(record, kLayerRecordWords)); !written) {
            return written;
        }
    }
    return ok();
}

bool layer_table_valid(Span<const u32> words) noexcept {
    if (words.size() < kLayerTableHeaderWords || words[0] != kLayerTableMagic ||
        words[1] != kLayerTableVersion || words[3] != kLayerRecordWords ||
        words[4] != kLayerTableHeaderWords) {
        return false;
    }
    const u32 layers = words[2];
    return layers >= 1 && layers <= kMaxRegionLayers && words[7] >= 2 &&
           words.size() ==
               kLayerTableHeaderWords + (static_cast<usize>(layers) * kLayerRecordWords);
}

}  // namespace cy::rendering::layered
