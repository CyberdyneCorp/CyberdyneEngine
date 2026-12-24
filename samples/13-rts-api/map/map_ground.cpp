// SPDX-License-Identifier: MIT
// map_ground.cpp — the ground's layers at a point. See map_ground.h.

#include "map_ground.h"

#include "map_math.h"

#include <cy/import/image_codecs.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace sample::rts::map {
namespace {

using cy::i32;
using cy::Status;
using cy::usize;
using cy::Vec4;

[[nodiscard]] u32 hash2(i32 x, i32 z, u32 seed) noexcept {
    u32 h = (static_cast<u32>(x) * 0x8DA6'B343U) ^ (static_cast<u32>(z) * 0xD816'3841U) ^
            (seed * 0xCB1A'B31FU);
    h ^= h >> 13U;
    h *= 0x5bd1'e995U;
    h ^= h >> 15U;
    return h;
}

[[nodiscard]] f32 lattice(i32 x, i32 z, u32 seed) noexcept {
    return static_cast<f32>(hash2(x, z, seed) & 0xFFFFU) / 65535.0F;
}

/// Smoothstep-weighted corners of the cell (tu, tv) lies in.
[[nodiscard]] f32 blend_cell(f32 a, f32 b, f32 c, f32 d, f32 tu, f32 tv) noexcept {
    tu = tu * tu * (3.0F - (2.0F * tu));
    tv = tv * tv * (3.0F - (2.0F * tv));
    return (a + ((b - a) * tu)) + (((c + ((d - c) * tu)) - (a + ((b - a) * tu))) * tv);
}

/// Three octaves of `value_noise`, in [0, 1].
[[nodiscard]] f32 fractal(f32 x, f32 z, f32 metres, u32 seed) noexcept {
    return (value_noise(x, z, metres, seed) * 0.57F) +
           (value_noise(x, z, metres * 0.5F, seed + 1U) * 0.29F) +
           (value_noise(x, z, metres * 0.25F, seed + 2U) * 0.14F);
}

[[nodiscard]] f32 smoothstep(f32 edge0, f32 edge1, f32 value) noexcept {
    if (edge1 <= edge0) {
        return value >= edge1 ? 1.0F : 0.0F;
    }
    const f32 t = std::clamp((value - edge0) / (edge1 - edge0), 0.0F, 1.0F);
    return t * t * (3.0F - (2.0F * t));
}

[[nodiscard]] f32 to_linear(u8 encoded) noexcept {
    return portable_to_linear(static_cast<f32>(encoded) / 255.0F);
}

/// The texel weights of quad (qi, qj), spread into one weight a layer.
void quad_weights(const TerrainData& terrain, u32 qi, u32 qj, std::vector<f32>& out) noexcept {
    const u32 quads = terrain.edge - 1U;
    qi = std::min(qi, quads - 1U);
    qj = std::min(qj, quads - 1U);
    const usize texel = ((static_cast<usize>(qj) * quads) + qi) * 4U;
    f32 total = 0.0F;
    for (u32 slot = 0; slot < 4U; ++slot) {
        total += static_cast<f32>(terrain.texel_weights[texel + slot]);
    }
    for (u32 slot = 0; slot < 4U; ++slot) {
        const u8 layer = terrain.texel_layers[texel + slot];
        const f32 weight = static_cast<f32>(terrain.texel_weights[texel + slot]);
        if (layer < out.size() && total > 0.0F) {
            out[layer] += weight / total;
        }
    }
    if (total <= 0.0F) {
        out[0] += 1.0F;
    }
}

[[nodiscard]] u8 exact_srgb(f32 linear) noexcept {
    const f32 encoded = portable_to_srgb(std::clamp(linear, 0.0F, 1.0F));
    return static_cast<u8>(std::lround(std::clamp(encoded, 0.0F, 1.0F) * 255.0F));
}

/// `exact_srgb` at the ends of 4096 equal cells of [0, 1]. The encoding only rises, so where a
/// cell's ends agree every value inside is theirs, and only a cell where the byte changes needs the
/// power: a cook encodes millions of texels, and the bytes are the same.
struct SrgbCells {
    static constexpr u32 kCells = 4096;
    u8 ends[kCells + 1U] = {};
    SrgbCells() noexcept {
        for (u32 cell = 0; cell <= kCells; ++cell) {
            ends[cell] = exact_srgb(static_cast<f32>(cell) / static_cast<f32>(kCells));
        }
    }
};

[[nodiscard]] u8 to_srgb(f32 linear) noexcept {
    static const SrgbCells cells;
    if (linear <= 0.0F || linear >= 1.0F) {
        return exact_srgb(linear);
    }
    const auto cell = static_cast<u32>(linear * static_cast<f32>(SrgbCells::kCells));
    const u8 low = cells.ends[cell];
    return low == cells.ends[cell + 1U] ? low : exact_srgb(linear);
}

[[nodiscard]] u8 to_unorm(f32 value) noexcept {
    return static_cast<u8>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
}

}  // namespace

Status read_file(const std::string& path, std::vector<u8>& out) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return cy::fail(cy::ErrorCode::NotFound, "the cook cannot open a file it was given");
    }
    // The size first, then one read of exactly that: a file that ends early is a failure.
    bool read = std::fseek(file, 0, SEEK_END) == 0;
    const long size = read ? std::ftell(file) : -1L;
    read = read && size >= 0 && std::fseek(file, 0, SEEK_SET) == 0;
    if (read) {
        out.resize(static_cast<usize>(size));
        read = out.empty() || std::fread(out.data(), 1, out.size(), file) == out.size();
    }
    (void)std::fclose(file);
    return read ? cy::ok()
                : cy::fail(cy::ErrorCode::Internal, "the cook could not read a file it opened");
}

f32 value_noise(f32 x, f32 z, f32 metres, u32 seed) noexcept {
    const f32 u = x / metres;
    const f32 v = z / metres;
    const f32 fu = std::floor(u);
    const f32 fv = std::floor(v);
    const auto i = static_cast<i32>(fu);
    const auto j = static_cast<i32>(fv);
    return blend_cell(lattice(i, j, seed), lattice(i + 1, j, seed), lattice(i, j + 1, seed),
                      lattice(i + 1, j + 1, seed), u - fu, v - fv);
}

f32 periodic_noise(f32 u, f32 v, u32 period, u32 seed) noexcept {
    const f32 x = u * static_cast<f32>(period);
    const f32 y = v * static_cast<f32>(period);
    const f32 fx = std::floor(x);
    const f32 fy = std::floor(y);
    const auto n = static_cast<i32>(period);
    const auto wrap = [n](i32 cell) { return ((cell % n) + n) % n; };
    const i32 i = wrap(static_cast<i32>(fx));
    const i32 j = wrap(static_cast<i32>(fy));
    const i32 right = wrap(i + 1);
    const i32 below = wrap(j + 1);
    return blend_cell(lattice(i, j, seed), lattice(right, j, seed), lattice(i, below, seed),
                      lattice(right, below, seed), x - fx, y - fy);
}

Vec3 Image::sample(f32 u, f32 v) const noexcept {
    const f32 x = ((u - std::floor(u)) * static_cast<f32>(width)) - 0.5F;
    const f32 y = ((v - std::floor(v)) * static_cast<f32>(height)) - 0.5F;
    const f32 fx = std::floor(x);
    const f32 fy = std::floor(y);
    const f32 tx = x - fx;
    const f32 ty = y - fy;
    const auto wrap = [](i32 value, u32 extent) {
        const auto n = static_cast<i32>(extent);
        return static_cast<u32>(((value % n) + n) % n);
    };
    const u32 x0 = wrap(static_cast<i32>(fx), width);
    const u32 x1 = wrap(static_cast<i32>(fx) + 1, width);
    const u32 y0 = wrap(static_cast<i32>(fy), height);
    const u32 y1 = wrap(static_cast<i32>(fy) + 1, height);
    const auto at = [&](u32 px, u32 py) { return linear[(static_cast<usize>(py) * width) + px]; };
    const auto mix = [](Vec3 a, Vec3 b, f32 t) {
        return Vec3{a.x + ((b.x - a.x) * t), a.y + ((b.y - a.y) * t), a.z + ((b.z - a.z) * t)};
    };
    return mix(mix(at(x0, y0), at(x1, y0), tx), mix(at(x0, y1), at(x1, y1), tx), ty);
}

f32 luminance(Vec3 c) noexcept {
    return (0.2126F * c.x) + (0.7152F * c.y) + (0.0722F * c.z);
}

Status decode_image(const std::string& path, Image& out, std::string& detail) {
    std::vector<u8> bytes;
    if (Status read = read_file(path, bytes); !read) {
        detail = path;
        return read;
    }
    cy::Expected<cy::import::ImageData, cy::Error> decoded =
        cy::import::decode_png(cy::Span<const u8>(bytes.data(), bytes.size()));
    if (!decoded) {
        detail = path;
        return cy::make_unexpected(decoded.error());
    }
    const cy::import::ImageData& image = *decoded;
    if (image.channels < 3) {
        detail = path;
        return cy::fail(cy::ErrorCode::Unsupported, "a map texture is not an RGB image");
    }
    out.width = image.width;
    out.height = image.height;
    out.linear.resize(static_cast<usize>(image.width) * image.height);
    // A channel has 256 values and a photograph a quarter of a million texels.
    f32 linear_of[256];
    for (u32 value = 0; value < 256U; ++value) {
        linear_of[value] = to_linear(static_cast<u8>(value));
    }
    f64 total = 0.0;
    for (usize pixel = 0; pixel < out.linear.size(); ++pixel) {
        const u8* texel = image.pixels.data() + (pixel * image.channels);
        out.linear[pixel] = Vec3{linear_of[texel[0]], linear_of[texel[1]], linear_of[texel[2]]};
        total += static_cast<f64>(luminance(out.linear[pixel]));
    }
    out.mean_luminance =
        std::max(static_cast<f32>(total / static_cast<f64>(out.linear.size())), 1e-3F);
    return cy::ok();
}

TextureData encode_mips(u32 width, u32 height, const std::vector<Vec4>& linear, bool srgb) {
    TextureData texture;
    texture.width = width;
    texture.height = height;
    texture.srgb = srgb;
    std::vector<Vec4> level = linear;
    u32 w = width;
    u32 h = height;
    while (true) {
        for (const Vec4& c : level) {
            texture.pixels.push_back(srgb ? to_srgb(c.x) : to_unorm(c.x));
            texture.pixels.push_back(srgb ? to_srgb(c.y) : to_unorm(c.y));
            texture.pixels.push_back(srgb ? to_srgb(c.z) : to_unorm(c.z));
            texture.pixels.push_back(to_unorm(c.w));
        }
        texture.mips += 1;
        if (w == 1 && h == 1) {
            break;
        }
        const u32 nw = std::max(w / 2U, 1U);
        const u32 nh = std::max(h / 2U, 1U);
        std::vector<Vec4> next(static_cast<usize>(nw) * nh);
        for (u32 y = 0; y < nh; ++y) {
            for (u32 x = 0; x < nw; ++x) {
                Vec4 sum{};
                for (u32 dy = 0; dy < 2U; ++dy) {
                    for (u32 dx = 0; dx < 2U; ++dx) {
                        const u32 sx = std::min((x * 2U) + dx, w - 1U);
                        const u32 sy = std::min((y * 2U) + dy, h - 1U);
                        const Vec4& c = level[(static_cast<usize>(sy) * w) + sx];
                        sum = sum + c;
                    }
                }
                next[(static_cast<usize>(y) * nw) + x] = sum * 0.25F;
            }
        }
        level = std::move(next);
        w = nw;
        h = nh;
    }
    return texture;
}

namespace {

/// A stored normal with its z worked out from x and y. The ground's images keep no z, and the mesh
/// material reads all three channels.
[[nodiscard]] Vec4 normal_texel(f32 red, f32 green) noexcept {
    const f32 x = (red * 2.0F) - 1.0F;
    const f32 y = (green * 2.0F) - 1.0F;
    const f32 z = std::sqrt(std::max(1.0F - (x * x) - (y * y), 0.0F));
    return Vec4{red, green, (z * 0.5F) + 0.5F, 1.0F};
}

}  // namespace

TextureData content_texture(const Image& image, TextureUse use) {
    std::vector<Vec4> texels;
    texels.reserve(image.linear.size());
    // `decode_image` read the bytes as sRGB. A normal and a roughness are the bytes themselves.
    const auto byte = [](f32 linear) { return static_cast<f32>(to_srgb(linear)) / 255.0F; };
    for (const Vec3& texel : image.linear) {
        switch (use) {
            case TextureUse::Colour:
                texels.push_back(Vec4{texel.x, texel.y, texel.z, 1.0F});
                break;
            case TextureUse::Normal:
                texels.push_back(normal_texel(byte(texel.x), 1.0F - byte(texel.y)));
                break;
            case TextureUse::Data:
                texels.push_back(Vec4{byte(texel.y), byte(texel.x), byte(texel.z), 1.0F});
                break;
        }
    }
    return encode_mips(image.width, image.height, texels, use == TextureUse::Colour);
}

Status resolve_layers(const MapSource& source, const std::vector<Image>& images,
                      std::vector<LayerBake>& out) {
    out.clear();
    for (const SourceLayer& layer : source.layers) {
        LayerBake bake;
        bake.colour = layer.colour;
        bake.metres = std::max(layer.metres, 0.05F);
        bake.contrast = layer.contrast;
        bake.rows = layer.detail == "rows";
        for (usize index = 0; index < source.textures.size(); ++index) {
            if (source.textures[index].name == layer.detail) {
                bake.texture = &images[index];
            }
        }
        if (bake.texture == nullptr && !bake.rows && layer.detail != "noise") {
            return cy::fail(cy::ErrorCode::NotFound,
                            "a layer's detail is not a texture the map declares");
        }
        out.push_back(bake);
    }
    return cy::ok();
}

Vec3 layer_colour(const LayerBake& layer, u32 index, f32 x, f32 z, u32 seed) noexcept {
    f32 factor = 1.0F;
    if (layer.texture != nullptr) {
        const Vec3 texel = layer.texture->sample(x / layer.metres, z / layer.metres);
        factor =
            1.0F + (layer.contrast * ((luminance(texel) / layer.texture->mean_luminance) - 1.0F));
    } else if (layer.rows) {
        const f32 furrow = std::sin((x / layer.metres) * 6.2831853F);
        factor = 1.0F + (layer.contrast * 0.5F * furrow) +
                 (0.15F * (value_noise(x, z, 0.6F, seed + index) - 0.5F));
    } else {
        factor = 1.0F + (layer.contrast * 2.0F *
                         (fractal(x, z, layer.metres, seed + (index * 17U)) - 0.5F));
    }
    return Vec3{layer.colour.x * factor, layer.colour.y * factor, layer.colour.z * factor};
}

GroundWeights::GroundWeights(const MapSource& source, const TerrainData& terrain)
    : source_(&source),
      terrain_(&terrain),
      weights_(source.layers.size()),
      corner_(source.layers.size()) {}

const std::vector<f32>& GroundWeights::at(f32 x, f32 z) noexcept {
    const auto seed = static_cast<u32>(source_->seed);
    const f32 spacing = terrain_->spacing;
    // A warped lookup, so a painted edge reads as a ragged boundary rather than a lattice.
    const f32 wx = x + (1.2F * (value_noise(x, z, 3.0F, seed + 91U) - 0.5F));
    const f32 wz = z + (1.2F * (value_noise(x, z, 3.0F, seed + 92U) - 0.5F));
    const f32 gu = std::clamp(((wx - terrain_->origin_x) / spacing) - 0.5F, 0.0F,
                              static_cast<f32>(terrain_->edge - 2U));
    const f32 gv = std::clamp(((wz - terrain_->origin_z) / spacing) - 0.5F, 0.0F,
                              static_cast<f32>(terrain_->edge - 2U));
    const auto qi = static_cast<u32>(gu);
    const auto qj = static_cast<u32>(gv);
    const f32 tu = gu - static_cast<f32>(qi);
    const f32 tv = gv - static_cast<f32>(qj);
    std::ranges::fill(weights_, 0.0F);
    const f32 bilinear[4] = {(1.0F - tu) * (1.0F - tv), tu * (1.0F - tv), (1.0F - tu) * tv,
                             tu * tv};
    for (u32 c = 0; c < 4U; ++c) {
        std::ranges::fill(corner_, 0.0F);
        quad_weights(*terrain_, qi + (c & 1U), qj + (c >> 1U), corner_);
        for (usize layer = 0; layer < weights_.size(); ++layer) {
            weights_[layer] += corner_[layer] * bilinear[c];
        }
    }
    // Steep ground is rock and the lake's rim is sand, whatever was painted.
    const f32 h = terrain_->height_at(x, z);
    const f32 hx = terrain_->height_at(x + spacing, z) - terrain_->height_at(x - spacing, z);
    const f32 hz = terrain_->height_at(x, z + spacing) - terrain_->height_at(x, z - spacing);
    const f32 slope = std::atan(std::sqrt((hx * hx) + (hz * hz)) / (2.0F * spacing)) * 57.29578F;
    const f32 steep = smoothstep(source_->slope_from, source_->slope_full, slope);
    const f32 shore = source_->shore_metres > 0.0F
                          ? 1.0F - smoothstep(source_->water_level + (source_->shore_metres * 0.3F),
                                              source_->water_level + source_->shore_metres, h)
                          : 0.0F;
    for (f32& weight : weights_) {
        weight *= (1.0F - steep) * (1.0F - shore);
    }
    weights_[source_->shore_layer] += shore * (1.0F - steep);
    weights_[source_->slope_layer] += steep;
    return weights_;
}

}  // namespace sample::rts::map
