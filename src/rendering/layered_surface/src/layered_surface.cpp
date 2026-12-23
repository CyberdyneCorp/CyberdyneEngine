// SPDX-License-Identifier: MIT
// layered_surface.cpp — cy/layered_surface.slang on the processor, in that file's order. The
// reasons are written there; what is here is the arithmetic the device is held to.

#include <cy/rendering/layered_surface/layered_surface.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>

namespace cy::rendering::layered {
namespace {

constexpr f32 kProjectionFloor = std::numbers::inv_sqrt3_v<f32>;

// --- cy/noise.slang ------------------------------------------------------------------------------

struct Hash3 {
    u32 x;
    u32 y;
    u32 z;
};

[[nodiscard]] Hash3 hash_pcg3d(Hash3 v) noexcept {
    const auto step = [](u32 value) { return (value * 1664525U) + 1013904223U; };
    v = Hash3{step(v.x), step(v.y), step(v.z)};
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    v = Hash3{v.x ^ (v.x >> 16U), v.y ^ (v.y >> 16U), v.z ^ (v.z >> 16U)};
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;
    return v;
}

[[nodiscard]] f32 unit(u32 hash) noexcept {
    return static_cast<f32>(hash >> 8U) * (1.0F / 16777216.0F);
}

[[nodiscard]] f32 value_noise(Vec3 position) noexcept {
    const Vec3 cell{std::floor(position.x), std::floor(position.y), std::floor(position.z)};
    const Vec3 fraction = position - cell;
    const auto ease = [](f32 t) { return t * t * (3.0F - (2.0F * t)); };
    const Vec3 weight{ease(fraction.x), ease(fraction.y), ease(fraction.z)};
    const auto base = [](f32 value) { return static_cast<u32>(static_cast<i32>(value) + 1024); };
    f32 result = 0.0F;
    for (u32 corner = 0; corner < 8U; ++corner) {
        const Hash3 offset{corner & 1U, (corner >> 1U) & 1U, (corner >> 2U) & 1U};
        const Hash3 hash = hash_pcg3d(
            Hash3{base(cell.x) + offset.x, base(cell.y) + offset.y, base(cell.z) + offset.z});
        const auto side = [](u32 high, f32 at) { return high != 0U ? at : 1.0F - at; };
        result += unit(hash.x) * side(offset.x, weight.x) * side(offset.y, weight.y) *
                  side(offset.z, weight.z);
    }
    return result;
}

// --- The table -----------------------------------------------------------------------------------

[[nodiscard]] f32 table_float(Span<const u32> table, u32 index) noexcept {
    return std::bit_cast<f32>(table[index]);
}

[[nodiscard]] f32 saturate(f32 value) noexcept {
    return std::clamp(value, 0.0F, 1.0F);
}

[[nodiscard]] f32 smoothstep(f32 from, f32 to, f32 value) noexcept {
    const f32 t = saturate((value - from) / (to - from));
    return t * t * (3.0F - (2.0F * t));
}

[[nodiscard]] f32 channel_of(Vec4 value, u32 channel) noexcept {
    const f32 channels[4] = {value.x, value.y, value.z, value.w};
    return channels[channel];
}

// --- Planes --------------------------------------------------------------------------------------

[[nodiscard]] Vec2 plane_of(Vec3 value, u32 axis) noexcept {
    if (axis == 0) {
        return Vec2{value.z, value.y};
    }
    return axis == 1 ? Vec2{value.x, value.z} : Vec2{value.x, value.y};
}

[[nodiscard]] Vec3 unplane(Vec2 slope, u32 axis) noexcept {
    if (axis == 0) {
        return Vec3{0.0F, slope.y, slope.x};
    }
    return axis == 1 ? Vec3{slope.x, 0.0F, slope.y} : Vec3{slope.x, slope.y, 0.0F};
}

// --- One layer -----------------------------------------------------------------------------------

struct Tap {
    Vec4 colour_height;
    Vec4 normal_roughness;
};

/// Where a layer is read: its record's word, the texture coordinate and its gradients.
struct TapCoordinate {
    u32 record = 0;
    Vec2 uv;
    Vec2 ddx;
    Vec2 ddy;
};

[[nodiscard]] Tap fetch(Span<const u32> table, const LayerTextures& textures,
                        const TapCoordinate& at, Vec2 offset) noexcept {
    const Vec2 uv = at.uv + offset;
    return Tap{textures.sample_grad(table[at.record], uv, at.ddx, at.ddy),
               textures.sample_grad(table[at.record + 1U], uv, at.ddx, at.ddy)};
}

[[nodiscard]] Vec2 patch_offset(u32 patch, u32 layer) noexcept {
    const Hash3 hash = hash_pcg3d(Hash3{patch, layer, 0x4C59U});
    return Vec2{unit(hash.x), unit(hash.y)};
}

[[nodiscard]] Tap sample_layer(Span<const u32> table, const LayerTextures& textures, u32 layer,
                               const TapCoordinate& at, f32 patch) noexcept {
    const bool breaks =
        (table[10] & kLayerTilingBreak) != 0U && (table[at.record + 7U] & kLayerKeepsPattern) == 0U;
    if (!breaks) {
        return fetch(table, textures, at, Vec2{});
    }
    const f32 here = std::floor(patch);
    const f32 fade = smoothstep(0.3F, 0.7F, patch - here);
    const auto index = static_cast<u32>(here);
    if (fade <= 0.0F) {
        return fetch(table, textures, at, patch_offset(index, layer));
    }
    const Tap next = fetch(table, textures, at, patch_offset(index + 1U, layer));
    if (fade >= 1.0F) {
        return next;
    }
    const Tap own = fetch(table, textures, at, patch_offset(index, layer));
    return Tap{own.colour_height + ((next.colour_height - own.colour_height) * fade),
               own.normal_roughness + ((next.normal_roughness - own.normal_roughness) * fade)};
}

[[nodiscard]] f32 patch_at(Vec2 plane, f32 period, u32 axis) noexcept {
    return value_noise(
               Vec3{plane.x / period, plane.y / period, (static_cast<f32>(axis) * 7.0F) + 0.5F}) *
           8.0F;
}

[[nodiscard]] Vec2 slope_of(f32 red, f32 green, f32 strength) noexcept {
    const f32 x = (red * 2.0F) - 1.0F;
    const f32 y = (green * 2.0F) - 1.0F;
    const f32 z = std::sqrt(std::max(1.0F - ((x * x) + (y * y)), 0.01F));
    return Vec2{-x / z * strength, -y / z * strength};
}

[[nodiscard]] f32 broad_variation(Span<const u32> table, Vec2 plane) noexcept {
    const auto around = [&](u32 period_word, f32 lane) {
        const f32 period = table_float(table, period_word);
        const f32 noise = value_noise(Vec3{plane.x / period, plane.y / period, lane});
        return ((noise * 2.0F) - 1.0F) * table_float(table, period_word + 1U);
    };
    return 1.0F + around(12, 31.5F) + around(14, 57.5F);
}

/// What one layer contributes at the receiver, before heights decide its share.
struct LayerSample {
    Vec4 colour_height;
    f32 roughness = 0.0F;
    f32 occlusion = 0.0F;
    Vec3 slope;
};

[[nodiscard]] LayerSample project_layer(Span<const u32> table, const LayerTextures& textures,
                                        u32 layer, const SurfaceReceiver& receiver,
                                        const SurfaceProjection& projection,
                                        const f32 (&patches)[2]) noexcept {
    const u32 record = table[4] + (layer * table[3]);
    const f32 repeats = table_float(table, record + 2U);
    const f32 strength = table_float(table, record + 3U);
    LayerSample out;
    for (u32 side = 0; side < 2U; ++side) {
        const f32 share = projection.weight[side];
        if (share <= 0.0F) {
            continue;
        }
        const u32 axis = projection.axis[side];
        const TapCoordinate at{record, plane_of(receiver.position, axis) * repeats,
                               plane_of(receiver.position_ddx, axis) * repeats,
                               plane_of(receiver.position_ddy, axis) * repeats};
        const Tap tap = sample_layer(table, textures, layer, at, patches[side]);
        const Vec4 surface = tap.normal_roughness;
        out.colour_height = out.colour_height + (tap.colour_height * share);
        out.roughness += surface.z * share;
        out.occlusion += surface.w * share;
        out.slope = out.slope + (unplane(slope_of(surface.x, surface.y, strength), axis) * share);
    }
    return out;
}

}  // namespace

void layer_weights(Span<const u32> table, const LayerTextures& textures, Vec2 position,
                   f32 (&weights)[kMaxRegionLayers]) noexcept {
    std::ranges::fill(weights, 0.0F);
    const u32 count = std::min(table[2], kMaxRegionLayers);
    const u32 edge = table[7];
    const auto last = static_cast<f32>(edge - 1U);
    const auto lattice = [&](f32 metres) {
        return std::clamp((metres / table_float(table, 8) * static_cast<f32>(edge)) - 0.5F, 0.0F,
                          last);
    };
    const Vec2 at{lattice(position.x), lattice(position.y)};
    const u32 base_x = std::min(static_cast<u32>(at.x), edge - 2U);
    const u32 base_y = std::min(static_cast<u32>(at.y), edge - 2U);
    const Vec2 blend{at.x - static_cast<f32>(base_x), at.y - static_cast<f32>(base_y)};
    for (u32 corner = 0; corner < 4U; ++corner) {
        const u32 right = corner & 1U;
        const u32 below = corner >> 1U;
        const Vec4 indices = textures.map_texel(table[5], base_x + right, base_y + below);
        const Vec4 shares = textures.map_texel(table[6], base_x + right, base_y + below);
        const f32 area =
            (right != 0U ? blend.x : 1.0F - blend.x) * (below != 0U ? blend.y : 1.0F - blend.y);
        for (u32 channel = 0; channel < 4U; ++channel) {
            const auto layer = static_cast<u32>(std::lround(channel_of(indices, channel) * 255.0F));
            if (layer < count) {
                weights[layer] += channel_of(shares, channel) * area;
            }
        }
    }
}

void bound_weights(f32 (&weights)[kMaxRegionLayers]) noexcept {
    f32 strongest[kLayersPerPixel + 1U] = {};
    for (const f32 weight : weights) {
        f32 carried = weight;
        for (f32& held : strongest) {
            const f32 kept = std::max(held, carried);
            carried = std::min(held, carried);
            held = kept;
        }
    }
    f32 total = 0.0F;
    for (f32& weight : weights) {
        weight = std::max(weight - strongest[kLayersPerPixel], 0.0F);
        total += weight;
    }
    if (total <= 1.0e-5F) {
        std::ranges::fill(weights, 0.0F);
        weights[0] = 1.0F;
        return;
    }
    for (f32& weight : weights) {
        weight /= total;
    }
}

SurfaceProjection project_surface(Vec3 normal, bool sides) noexcept {
    SurfaceProjection projection;
    if (!sides) {
        return projection;
    }
    const f32 size[3] = {std::fabs(normal.x), std::fabs(normal.y), std::fabs(normal.z)};
    u32 major = size[0] > size[1] ? 0U : 1U;
    major = size[2] > size[major] ? 2U : major;
    const u32 first = (major + 1U) % 3U;
    const u32 second = (major + 2U) % 3U;
    const u32 middle = size[first] >= size[second] ? first : second;
    const auto raw = [&](u32 axis) {
        return saturate((size[axis] - kProjectionFloor) / (1.0F - kProjectionFloor));
    };
    const f32 total = raw(major) + raw(middle);
    projection.axis[0] = major;
    projection.axis[1] = middle;
    if (total > 1.0e-5F) {
        projection.weight[0] = raw(major) / total;
        projection.weight[1] = raw(middle) / total;
    }
    return projection;
}

LayeredSurface evaluate_layered_surface(Span<const u32> table, const LayerTextures& textures,
                                        const SurfaceReceiver& receiver) noexcept {
    f32 weights[kMaxRegionLayers];
    layer_weights(table, textures, Vec2{receiver.position.x, receiver.position.z}, weights);
    bound_weights(weights);

    const u32 count = std::min(table[2], kMaxRegionLayers);
    const u32 features = table[10];
    const f32 sharpness = table_float(table, 9);
    const SurfaceProjection projection =
        project_surface(receiver.normal, (features & kLayerSideProjection) != 0U);
    f32 patches[2] = {};
    for (u32 side = 0; side < 2U; ++side) {
        if ((features & kLayerTilingBreak) != 0U && projection.weight[side] > 0.0F) {
            const u32 axis = projection.axis[side];
            patches[side] =
                patch_at(plane_of(receiver.position, axis), table_float(table, 11), axis);
        }
    }

    Vec3 albedo;
    f32 roughness = 0.0F;
    f32 occlusion = 0.0F;
    Vec3 slope;
    f32 total = 0.0F;
    for (u32 layer = 0; layer < count; ++layer) {
        if (weights[layer] <= 0.0F) {
            continue;
        }
        const LayerSample sample =
            project_layer(table, textures, layer, receiver, projection, patches);
        const f32 claim = weights[layer] * std::exp2(sharpness * sample.colour_height.w);
        const u32 record = table[4] + (layer * table[3]);
        const Vec3 tint{table_float(table, record + 4U), table_float(table, record + 5U),
                        table_float(table, record + 6U)};
        const Vec3 colour{sample.colour_height.x, sample.colour_height.y, sample.colour_height.z};
        albedo = albedo + (cwise_mul(colour, tint) * claim);
        roughness += sample.roughness * claim;
        occlusion += sample.occlusion * claim;
        slope = slope + (sample.slope * claim);
        total += claim;
    }

    LayeredSurface surface;
    const f32 scale = 1.0F / total;
    const Vec3 lit =
        albedo * (scale * broad_variation(table, Vec2{receiver.position.x, receiver.position.z}));
    surface.albedo = Vec3{saturate(lit.x), saturate(lit.y), saturate(lit.z)};
    surface.roughness = std::clamp(roughness * scale, 0.02F, 1.0F);
    surface.occlusion = saturate(occlusion * scale);
    surface.normal = receiver.normal;
    if ((features & kLayerNormalMaps) != 0U) {
        const Vec3 gradient = slope * scale;
        const Vec3 along = gradient - (receiver.normal * dot(receiver.normal, gradient));
        surface.normal = normalize(receiver.normal - along);
    }
    return surface;
}

}  // namespace cy::rendering::layered
