// SPDX-License-Identifier: MIT
// map_layers.cpp — the terrain's layers as textures. See map_layers.h.

#include "map_layers.h"

#include <cy/import/image_codecs.h>
#include <cy/rendering/layered_surface/layered_surface.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "map_blocks.h"
#include "map_math.h"

namespace sample::rts::map {
namespace {

using cy::Status;
using cy::usize;
using cy::Vec4;
namespace layered = cy::rendering::layered;

static_assert(kMaxSurfaceLayers == layered::kMaxRegionLayers);

/// How many lengths of its declared detail one repeat of a computed layer covers. At two, the
/// coarsest octave is four values and the eye finds the grid whatever the tiling break does.
constexpr u32 kDetailsPerRepeat = 4;
/// The depth, in metres, a computed height's zero to one spans.
constexpr f32 kNoiseRelief = 0.05F;
constexpr f32 kRowsRelief = 0.12F;

/// One layer over one repeat, before it is encoded. Row-major, `width * height` each.
struct LayerField {
    u32 width = 0;
    u32 height = 0;
    std::vector<Vec4> colour_height;
    std::vector<Vec4> surface;
};

[[nodiscard]] Vec3 scaled(Vec3 colour, f32 factor) noexcept {
    return Vec3{colour.x * factor, colour.y * factor, colour.z * factor};
}

/// Seven octaves of periodic noise in [0, 1], from the length of the layer's detail down.
[[nodiscard]] f32 periodic_fractal(f32 u, f32 v, u32 seed) noexcept {
    f32 total = 0.0F;
    f32 reach = 0.0F;
    f32 weight = 1.0F;
    for (u32 octave = 0; octave < 7U; ++octave) {
        total += weight * periodic_noise(u, v, kDetailsPerRepeat << octave, seed + octave);
        reach += weight;
        weight *= 0.55F;
    }
    return total / reach;
}

/// A normal's x and y as stored, from the slope of a height in metres.
[[nodiscard]] Vec2 encode_normal(f32 along_u, f32 along_v) noexcept {
    const f32 scale = 0.5F / std::sqrt((along_u * along_u) + (along_v * along_v) + 1.0F);
    return Vec2{0.5F - (along_u * scale), 0.5F - (along_v * scale)};
}

/// Fill the surface from the field's own heights: the slope as the normal, hollows occluded.
void surface_from_height(LayerField& field, f32 metres, f32 relief) {
    const auto height_at = [&](u32 x, u32 y) {
        return field
            .colour_height[(static_cast<usize>(y % field.height) * field.width) + (x % field.width)]
            .w;
    };
    const f32 per_u = relief * static_cast<f32>(field.width) / (2.0F * metres);
    const f32 per_v = relief * static_cast<f32>(field.height) / (2.0F * metres);
    field.surface.clear();
    for (u32 y = 0; y < field.height; ++y) {
        for (u32 x = 0; x < field.width; ++x) {
            const f32 along_u = height_at(x + 1U, y) - height_at(x + field.width - 1U, y);
            const f32 along_v = height_at(x, y + 1U) - height_at(x, y + field.height - 1U);
            const Vec2 normal = encode_normal(along_u * per_u, along_v * per_v);
            const f32 h = height_at(x, y);
            field.surface.push_back(
                Vec4{normal.x, normal.y, 0.95F - (0.1F * h), 0.75F + (0.25F * h)});
        }
    }
}

/// One repeat of noise whose mean is exactly a half. The coarsest octave has sixteen lattice
/// values, so without this a layer's ground would be lighter or darker than the colour it declares.
[[nodiscard]] std::vector<f32> centred_noise(u32 edge, u32 seed) {
    std::vector<f32> noise;
    f64 total = 0.0;
    for (u32 texel = 0; texel < edge * edge; ++texel) {
        const u32 column = texel % edge;
        const u32 row = texel / edge;
        const f32 u = (static_cast<f32>(column) + 0.5F) / static_cast<f32>(edge);
        const f32 v = (static_cast<f32>(row) + 0.5F) / static_cast<f32>(edge);
        noise.push_back(periodic_fractal(u, v, seed));
        total += static_cast<f64>(noise.back());
    }
    const auto shift = static_cast<f32>(0.5 - (total / static_cast<f64>(noise.size())));
    for (f32& value : noise) {
        value += shift;
    }
    return noise;
}

/// A `noise` or `rows` layer: its declared detail, made to repeat.
[[nodiscard]] LayerField computed_field(const LayerBake& layer, u32 edge, u32 seed) {
    LayerField field;
    field.width = edge;
    field.height = edge;
    const std::vector<f32> centred = centred_noise(edge, seed);
    for (u32 texel = 0; texel < edge * edge; ++texel) {
        const f32 noise = centred[texel];
        f32 height = noise;
        f32 factor = 1.0F + (layer.contrast * 2.0F * (noise - 0.5F));
        if (layer.rows) {
            const f32 u = (static_cast<f32>(texel % edge) + 0.5F) / static_cast<f32>(edge);
            const f32 furrow = portable_sin_turns(static_cast<f64>(u) * kDetailsPerRepeat);
            height = 0.5F + (0.4F * furrow) + (0.2F * (noise - 0.5F));
            factor = 1.0F + (layer.contrast * 0.5F * furrow) + (0.15F * (noise - 0.5F));
        }
        const Vec3 colour = scaled(layer.colour, factor);
        field.colour_height.push_back(
            Vec4{colour.x, colour.y, colour.z, std::clamp(height, 0.0F, 1.0F)});
    }
    surface_from_height(field, layer.metres * static_cast<f32>(kDetailsPerRepeat),
                        layer.rows ? kRowsRelief : kNoiseRelief);
    return field;
}

/// A layer with a content image: the bake's colour, texel for texel, its brightness as the height.
[[nodiscard]] LayerField image_field(const LayerBake& layer) {
    const Image& image = *layer.texture;
    LayerField field;
    field.width = image.width;
    field.height = image.height;
    for (const Vec3& texel : image.linear) {
        const f32 relative = luminance(texel) / image.mean_luminance;
        const Vec3 colour = scaled(layer.colour, 1.0F + (layer.contrast * (relative - 1.0F)));
        field.colour_height.push_back(
            Vec4{colour.x, colour.y, colour.z, std::clamp(relative * 0.5F, 0.0F, 1.0F)});
    }
    surface_from_height(field, layer.metres, kNoiseRelief);
    return field;
}

/// A layer with photographed art: the photograph's variation about its own mean, carried on to the
/// colour the layer declares. The mean of the ground stays the bake's, channel by channel.
[[nodiscard]] LayerField art_field(const LayerBake& layer, const Image& art, f32 strength) {
    cy::f64 total[3] = {};
    for (const Vec3& texel : art.linear) {
        total[0] += static_cast<cy::f64>(texel.x);
        total[1] += static_cast<cy::f64>(texel.y);
        total[2] += static_cast<cy::f64>(texel.z);
    }
    const auto count = static_cast<cy::f64>(art.linear.size());
    f32 mean[3];
    for (u32 channel = 0; channel < 3U; ++channel) {
        mean[channel] = static_cast<f32>(std::max(total[channel] / count, 1.0e-4));
    }
    const auto about_mean = [&](f32 value, u32 channel) {
        return 1.0F + (strength * ((value / mean[channel]) - 1.0F));
    };
    LayerField field;
    field.width = art.width;
    field.height = art.height;
    field.colour_height.reserve(art.linear.size());
    for (const Vec3& texel : art.linear) {
        field.colour_height.push_back(Vec4{layer.colour.x * about_mean(texel.x, 0),
                                           layer.colour.y * about_mean(texel.y, 1),
                                           layer.colour.z * about_mean(texel.z, 2), 0.5F});
    }
    // Replaced by the companions; sized here because they are checked against it.
    field.surface.assign(field.colour_height.size(), Vec4{0.5F, 0.5F, 1.0F, 1.0F});
    return field;
}

/// Plough a photographed field: the furrows a `rows` layer declares, over the photograph's relief.
void add_furrows(const LayerBake& layer, f32 repeat, LayerField& field) {
    const f32 furrows = std::max(1.0F, std::round(repeat / layer.metres));
    const f32 turn = furrows * 6.2831853F;
    for (usize texel = 0; texel < field.surface.size(); ++texel) {
        const f32 u =
            (static_cast<f32>(texel % field.width) + 0.5F) / static_cast<f32>(field.width);
        const f64 along = static_cast<f64>(u) * static_cast<f64>(furrows);
        const f32 furrow = portable_sin_turns(along);
        const f32 slope = 0.4F * kRowsRelief * portable_cos_turns(along) * turn / repeat;
        Vec4& surface = field.surface[texel];
        const f32 nx = (surface.x * 2.0F) - 1.0F;
        const f32 ny = (surface.y * 2.0F) - 1.0F;
        const f32 nz = std::sqrt(std::max(1.0F - (nx * nx) - (ny * ny), 0.01F));
        const Vec2 normal = encode_normal(slope - (nx / nz), -(ny / nz));
        surface.x = normal.x;
        surface.y = normal.y;
        Vec4& colour = field.colour_height[texel];
        const f32 factor = 1.0F + (layer.contrast * 0.5F * furrow);
        colour = Vec4{colour.x * factor, colour.y * factor, colour.z * factor,
                      std::clamp(0.5F + (0.35F * furrow) + (0.3F * (colour.w - 0.5F)), 0.0F, 1.0F)};
    }
}

/// A companion map, whose texel under the colour's (x, y) is (x, y) / `step`.
struct Companion {
    cy::import::ImageData image;
    u32 step = 1;

    /// The row under the colour's row `y`, and the texel of it under its column `x`.
    [[nodiscard]] const u8* row(u32 y) const noexcept {
        return image.pixels.data() + (static_cast<usize>(y / step) * image.width * image.channels);
    }
    [[nodiscard]] const u8* under(const u8* row, u32 x) const noexcept {
        return row + (static_cast<usize>(x / step) * image.channels);
    }
};

/// Read a companion of the colour's size, or of a whole fraction of it.
[[nodiscard]] Status decode_companion(const std::string& path, const LayerField& field,
                                      u32 channels, Companion& out, std::string& detail) {
    detail = path;
    std::vector<u8> bytes;
    if (Status read = read_file(path, bytes); !read) {
        return read;
    }
    cy::Expected<cy::import::ImageData, cy::Error> decoded =
        cy::import::decode_png(cy::Span<const u8>(bytes.data(), bytes.size()));
    if (!decoded) {
        return cy::make_unexpected(decoded.error());
    }
    const u32 step = std::max(field.width / std::max(decoded->width, 1U), 1U);
    if (decoded->channels < channels || decoded->width * step != field.width ||
        decoded->height * step != field.height) {
        return cy::fail(cy::ErrorCode::Unsupported,
                        "a layer's surface map is not the size and channels its colour needs");
    }
    out.image = std::move(*decoded);
    out.step = step;
    detail.clear();
    return cy::ok();
}

/// Replace an image layer's surface with its companion maps: content/beauty's normal (green up the
/// rows, which is this set's own convention) and data (roughness, occlusion, metalness, cavity).
/// The cavity is the nearest thing to a height those images record.
[[nodiscard]] Status read_companions(const SourceLayer& layer, const std::string& content_root,
                                     LayerField& field, std::string& detail) {
    Companion normal;
    Companion data;
    if (Status read =
            decode_companion(content_root + "/" + layer.normal_path, field, 3, normal, detail);
        !read) {
        return read;
    }
    if (Status read =
            decode_companion(content_root + "/" + layer.data_path, field, 4, data, detail);
        !read) {
        return read;
    }
    const auto unit = [](u8 value) { return static_cast<f32>(value) / 255.0F; };
    usize texel = 0;
    for (u32 y = 0; y < field.height; ++y) {
        const u8* normals = normal.row(y);
        const u8* rest = data.row(y);
        for (u32 x = 0; x < field.width; ++x, ++texel) {
            const u8* n = normal.under(normals, x);
            const u8* d = data.under(rest, x);
            field.surface[texel] = Vec4{unit(n[0]), unit(n[1]), unit(d[0]), unit(d[1])};
            field.colour_height[texel].w = unit(d[3]);
        }
    }
    return cy::ok();
}

/// Average pairs of texels each way until the field is at most `edge` wide.
void reduce_to(u32 edge, LayerField& field) {
    while (field.width > edge && field.width % 2U == 0U && field.height % 2U == 0U) {
        const u32 width = field.width / 2U;
        const u32 height = field.height / 2U;
        const auto halved = [&](const std::vector<Vec4>& from) {
            std::vector<Vec4> out;
            out.reserve(static_cast<usize>(width) * height);
            for (u32 y = 0; y < height; ++y) {
                const Vec4* top = from.data() + (static_cast<usize>(y) * 2U * field.width);
                const Vec4* below = top + field.width;
                for (u32 x = 0; x < width; ++x) {
                    const usize at = static_cast<usize>(x) * 2U;
                    out.push_back((top[at] + top[at + 1U] + below[at] + below[at + 1U]) * 0.25F);
                }
            }
            return out;
        };
        field.colour_height = halved(field.colour_height);
        field.surface = halved(field.surface);
        field.width = width;
        field.height = height;
    }
}

/// One layer's textures and the metres they repeat over: its art, its image, or its own detail.
[[nodiscard]] Status make_field(const SourceLayer& layer, const LayerBake& bake,
                                const std::string& content_root, u32 edge, u32 seed,
                                LayerField& field, f32& metres, std::string& detail) {
    const bool art = !layer.art_path.empty();
    if (art) {
        Image image;
        if (Status read = decode_image(content_root + "/" + layer.art_path, image, detail); !read) {
            return read;
        }
        field = art_field(bake, image, layer.art_strength);
        metres = layer.art_metres;
    } else if (bake.texture != nullptr) {
        field = image_field(bake);
        metres = bake.metres;
    } else {
        field = computed_field(bake, edge, seed);
        metres = bake.metres * static_cast<f32>(kDetailsPerRepeat);
    }
    if (!layer.normal_path.empty()) {
        if (Status read = read_companions(layer, content_root, field, detail); !read) {
            return read;
        }
    }
    if (art) {
        reduce_to(edge, field);
    }
    if (art && bake.rows) {
        add_furrows(bake, metres, field);
    }
    return cy::ok();
}

/// The field as the three textures a renderer samples.
[[nodiscard]] Status encode_layer(LayerField& field, std::vector<TextureData>& out) {
    std::vector<Vec4> texels;
    texels.reserve(field.surface.size());
    for (const Vec4& colour : field.colour_height) {
        texels.push_back(Vec4{colour.x, colour.y, colour.z, 1.0F});
    }
    TextureData colour = encode_mips(field.width, field.height, texels, true);
    texels.clear();
    for (const Vec4& surface : field.surface) {
        texels.push_back(Vec4{surface.x, surface.y, 0.0F, 1.0F});
    }
    TextureData normal = encode_mips(field.width, field.height, texels, false);
    reduce_to(std::max(field.width / 2U, 1U), field);
    texels.clear();
    for (usize texel = 0; texel < field.surface.size(); ++texel) {
        const Vec4& surface = field.surface[texel];
        texels.push_back(Vec4{surface.z, surface.w, field.colour_height[texel].w, 1.0F});
    }
    TextureData data = encode_mips(field.width, field.height, texels, false);
    if (Status made = compress_texture(PixelFormat::Bc7, colour); !made) {
        return made;
    }
    if (Status made = compress_texture(PixelFormat::Bc5, normal); !made) {
        return made;
    }
    if (Status made = compress_texture(PixelFormat::Bc7, data); !made) {
        return made;
    }
    for (TextureData* texture : {&colour, &normal, &data}) {
        out.push_back(std::move(*texture));
    }
    return cy::ok();
}

// --- The layer map -------------------------------------------------------------------------------

/// The least weight eight bits hold: a layer below it was never going to show.
constexpr f32 kSmallestWeight = 0.5F / 255.0F;

struct MapTexel {
    u8 layer[4] = {};
    u8 weight[4] = {};
};

/// The four strongest layers, strongest first, their weights rounded to sum to exactly 255. What
/// rounding leaves goes to the strongest, where it is the smallest change. `fifth` and
/// `fifth_layer` are the strongest layer left out.
[[nodiscard]] MapTexel strongest_four(const std::vector<f32>& weights, f32& fifth,
                                      u32& fifth_layer) noexcept {
    MapTexel texel;
    f32 held[4] = {};
    fifth = 0.0F;
    for (usize layer = 0; layer < weights.size(); ++layer) {
        f32 weight = weights[layer];
        auto index = static_cast<u8>(layer);
        for (u32 rank = 0; rank < 4U; ++rank) {
            if (weight > held[rank]) {
                std::swap(weight, held[rank]);
                std::swap(index, texel.layer[rank]);
            }
        }
        if (weight > fifth) {
            fifth = weight;
            fifth_layer = index;
        }
    }
    const f32 total = held[0] + held[1] + held[2] + held[3];
    u32 given = 0;
    for (u32 rank = 1; rank < 4U; ++rank) {
        texel.weight[rank] = static_cast<u8>(std::lround(held[rank] / total * 255.0F));
        given += texel.weight[rank];
    }
    texel.weight[0] = static_cast<u8>(255U - given);
    return texel;
}

void cook_layer_map(const MapSource& source, const TerrainData& terrain, u32 edge, LayerSet& out,
                    DroppedLayers& dropped) {
    GroundWeights ground(source, terrain);
    const f32 texel_metres = source.size / static_cast<f32>(edge);
    for (TextureData* map : {&out.indices, &out.weights}) {
        map->width = edge;
        map->height = edge;
        map->mips = 1;
        map->srgb = false;
    }
    for (u32 v = 0; v < edge; ++v) {
        for (u32 u = 0; u < edge; ++u) {
            const f32 x = source.origin_x + ((static_cast<f32>(u) + 0.5F) * texel_metres);
            const f32 z = source.origin_z + ((static_cast<f32>(v) + 0.5F) * texel_metres);
            f32 fifth = 0.0F;
            u32 fifth_layer = 0;
            const MapTexel texel = strongest_four(ground.at(x, z), fifth, fifth_layer);
            dropped.texels += fifth >= kSmallestWeight ? 1U : 0U;
            if (fifth >= kSmallestWeight && fifth > dropped.weight) {
                dropped.weight = fifth;
                dropped.layer = fifth_layer;
                dropped.x = x;
                dropped.z = z;
            }
            out.indices.pixels.insert(out.indices.pixels.end(), texel.layer, texel.layer + 4);
            out.weights.pixels.insert(out.weights.pixels.end(), texel.weight, texel.weight + 4);
        }
    }
}

}  // namespace

Status cook_layers(const MapSource& source, const std::vector<Image>& images,
                   const std::string& content_root, const LayerEdges& edges, MapContent& out,
                   DroppedLayers& dropped, std::string& detail) {
    if (source.layers.size() > kMaxSurfaceLayers) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "a map has more than sixteen layers");
    }
    std::vector<LayerBake> bakes;
    if (Status resolved = resolve_layers(source, images, bakes); !resolved) {
        return resolved;
    }
    LayerSet& set = out.layers;
    set = LayerSet{};
    dropped = DroppedLayers{};
    set.origin_x = source.origin_x;
    set.origin_z = source.origin_z;
    set.metres = source.size;
    for (usize index = 0; index < bakes.size(); ++index) {
        const LayerBake& bake = bakes[index];
        const SourceLayer& layer = source.layers[index];
        LayerField field;
        LayerSurface surface;
        surface.name = layer.name;
        surface.keeps_pattern = bake.rows || layer.pattern;
        const u32 seed = static_cast<u32>(source.seed) + (static_cast<u32>(index) * 17U);
        if (Status made = make_field(layer, bake, content_root, edges.texture, seed, field,
                                     surface.metres, detail);
            !made) {
            return made;
        }
        set.layers.push_back(surface);
        if (Status encoded = encode_layer(field, set.textures); !encoded) {
            detail = layer.name;
            return encoded;
        }
    }
    cook_layer_map(source, out.terrain, edges.map, set, dropped);
    return cy::ok();
}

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
