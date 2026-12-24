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
constexpr f32 kCellBand = 0.25F;
constexpr f32 kShoreLimit = 3.0F;
constexpr f32 kClimbLimit = 4.0F;
constexpr Vec3 kWetDarkening{0.45F, 0.42F, 0.30F};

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

[[nodiscard]] Vec2 slope_of(Vec4 normal, f32 strength) noexcept {
    const f32 x = (normal.x * 2.0F) - 1.0F;
    const f32 y = (normal.y * 2.0F) - 1.0F;
    const f32 z = std::sqrt(std::max(1.0F - ((x * x) + (y * y)), 0.01F));
    return Vec2{-x / z * strength, -y / z * strength};
}

struct Tap {
    Vec3 colour;
    /// Roughness, occlusion, height.
    Vec3 data;
    Vec2 slope;
};

/// Where a layer is read: its record's word, the texture coordinate and its gradients.
struct TapCoordinate {
    u32 record = 0;
    Vec2 uv;
    Vec2 ddx;
    Vec2 ddy;
};

[[nodiscard]] Vec3 colour_of(Vec4 texel) noexcept {
    return Vec3{texel.x, texel.y, texel.z};
}

[[nodiscard]] Vec2 turned(Vec2 value, Vec2 turn) noexcept {
    return Vec2{(value.x * turn.x) - (value.y * turn.y), (value.x * turn.y) + (value.y * turn.x)};
}

[[nodiscard]] Tap fetch(Span<const u32> table, const LayerTextures& textures,
                        const TapCoordinate& at, Vec2 offset, Vec2 turn) noexcept {
    const Vec2 uv = turned(at.uv, turn) + offset;
    const Vec2 ddx = turned(at.ddx, turn);
    const Vec2 ddy = turned(at.ddy, turn);
    Tap tap;
    tap.colour = colour_of(textures.sample_grad(table[at.record], uv, ddx, ddy));
    tap.data = colour_of(textures.sample_grad(table[at.record + 2U], uv, ddx, ddy));
    if ((table[10] & kLayerNormalMaps) != 0U) {
        const Vec4 normal = textures.sample_grad(table[at.record + 1U], uv, ddx, ddy);
        tap.slope =
            turned(slope_of(normal, table_float(table, at.record + 4U)), Vec2{turn.x, -turn.y});
    }
    return tap;
}

struct Cell {
    i32 x = 0;
    i32 y = 0;
    f32 weight = 0.0F;
};

void cells_round(Vec2 at, Cell (&cells)[3]) noexcept {
    const Vec2 skewed{at.x - (at.y * std::numbers::inv_sqrt3_v<f32>),
                      at.y * 2.0F * std::numbers::inv_sqrt3_v<f32>};
    const auto x = static_cast<i32>(std::floor(skewed.x));
    const auto y = static_cast<i32>(std::floor(skewed.y));
    const Vec2 within{skewed.x - std::floor(skewed.x), skewed.y - std::floor(skewed.y)};
    const f32 rest = 1.0F - within.x - within.y;
    const bool upper = rest < 0.0F;
    cells[0] = upper ? Cell{x + 1, y + 1, -rest} : Cell{x, y, rest};
    cells[1] = Cell{x + 1, y, upper ? 1.0F - within.y : within.x};
    cells[2] = Cell{x, y + 1, upper ? 1.0F - within.x : within.y};
    const f32 reach = std::max({cells[0].weight, cells[1].weight, cells[2].weight}) - kCellBand;
    f32 total = 0.0F;
    for (Cell& cell : cells) {
        cell.weight = std::max(cell.weight - reach, 0.0F);
        total += cell.weight;
    }
    for (Cell& cell : cells) {
        cell.weight /= total;
    }
}

[[nodiscard]] Tap sample_layer(Span<const u32> table, const LayerTextures& textures,
                               const TapCoordinate& at, u32 lane) noexcept {
    const bool breaks =
        (table[10] & kLayerTilingBreak) != 0U && (table[at.record + 8U] & kLayerKeepsPattern) == 0U;
    if (!breaks) {
        return fetch(table, textures, at, Vec2{}, Vec2{1.0F, 0.0F});
    }
    Cell cells[3];
    cells_round(at.uv * (1.0F / table_float(table, 11)), cells);
    Tap mixed;
    f32 total = 0.0F;
    for (const Cell& cell : cells) {
        if (cell.weight <= 0.0F) {
            continue;
        }
        const Hash3 hash = hash_pcg3d(
            Hash3{static_cast<u32>(cell.x + 1024), static_cast<u32>(cell.y + 1024), lane});
        const f32 tangent = (unit(hash.z) * 2.0F) - 1.0F;
        const f32 sign = (hash.x & 1U) == 0U ? 1.0F : -1.0F;
        const f32 scale = sign / (1.0F + (tangent * tangent));
        const Tap tap = fetch(table, textures, at, Vec2{unit(hash.x), unit(hash.y)},
                              Vec2{(1.0F - (tangent * tangent)) * scale, 2.0F * tangent * scale});
        const f32 claim = cell.weight * std::exp2(table_float(table, 9) * tap.data.z);
        mixed.colour = mixed.colour + (tap.colour * claim);
        mixed.data = mixed.data + (tap.data * claim);
        mixed.slope = mixed.slope + (tap.slope * claim);
        total += claim;
    }
    const f32 share = 1.0F / total;
    return Tap{mixed.colour * share, mixed.data * share, mixed.slope * share};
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
    Vec3 colour;
    Vec3 data;
    Vec3 slope;
};

[[nodiscard]] LayerSample project_layer(Span<const u32> table, const LayerTextures& textures,
                                        u32 layer, const SurfaceReceiver& receiver,
                                        const SurfaceProjection& projection) noexcept {
    const u32 record = table[4] + (layer * table[3]);
    const f32 repeats = table_float(table, record + 3U);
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
        const Tap tap = sample_layer(table, textures, at, (layer * 3U) + axis);
        out.colour = out.colour + (tap.colour * share);
        out.data = out.data + (tap.data * share);
        out.slope = out.slope + (unplane(tap.slope, axis) * share);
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

namespace {

/// `CyLayerGround`.
struct Ground {
    Vec3 albedo;
    f32 roughness = 1.0F;
    Vec3 slope;
    Vec3 normal;
};

[[nodiscard]] f32 mix(f32 from, f32 to, f32 share) noexcept {
    return from + ((to - from) * share);
}

[[nodiscard]] Vec3 mix(Vec3 from, Vec3 to, f32 share) noexcept {
    return from + ((to - from) * share);
}

/// `cyLayerShore`.
void wet_shore(Span<const u32> table, const SurfaceReceiver& receiver, f32 height,
               Ground& ground) noexcept {
    const f32 above = receiver.position.y - receiver.water;
    const f32 reach = table_float(table, 16);
    if (above >= reach * kShoreLimit) {
        return;
    }
    const auto noise = [&](f32 metres, f32 lane) {
        const Vec3 at{receiver.position.x / metres, receiver.position.z / metres, lane};
        return (value_noise(at) * 2.0F) - 1.0F;
    };
    const f32 strays = 1.0F + (((height * 2.0F) - 1.0F) * 0.25F) - (noise(1.7F, 83.5F) * 0.3F) -
                       (noise(0.43F, 19.5F) * 0.1F);
    const f32 along = saturate(((above * strays) - (reach * 0.4F)) / (reach - (reach * 0.4F)));
    const f32 wet = 1.0F - (along * along * (3.0F - (2.0F * along)));
    ground.albedo = cwise_mul(ground.albedo,
                              Vec3{1.0F - (kWetDarkening.x * wet), 1.0F - (kWetDarkening.y * wet),
                                   1.0F - (kWetDarkening.z * wet)});
    ground.roughness *= 1.0F - (0.65F * wet);
    ground.slope = ground.slope * (1.0F - (0.5F * wet));
    const f32 shallows = table_float(table, 17);
    if (shallows <= 0.0F || above >= 0.0F) {
        return;
    }
    const f32 left = 1.0F - saturate(-above / shallows);
    const f32 cover = 1.0F - (left * left);
    const Vec3 water{table_float(table, 18), table_float(table, 19), table_float(table, 20)};
    ground.albedo = Vec3{mix(ground.albedo.x, water.x, 1.0F - (left * left * left * left)),
                         mix(ground.albedo.y, water.y, cover),
                         mix(ground.albedo.z, water.z, 1.0F - (left * left * left))};
    ground.roughness = mix(ground.roughness, table_float(table, 21), saturate(-above / 0.02F));
    ground.slope = ground.slope * (1.0F - cover);
    ground.normal = normalize(mix(ground.normal, Vec3{0.0F, 1.0F, 0.0F}, cover));
}

}  // namespace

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

    Vec3 albedo;
    f32 roughness = 0.0F;
    f32 occlusion = 0.0F;
    f32 height = 0.0F;
    Vec3 slope;
    f32 total = 0.0F;
    for (u32 layer = 0; layer < count; ++layer) {
        if (weights[layer] <= 0.0F) {
            continue;
        }
        const LayerSample sample = project_layer(table, textures, layer, receiver, projection);
        const f32 claim = weights[layer] * std::exp2(sharpness * sample.data.z);
        const u32 record = table[4] + (layer * table[3]);
        const Vec3 tint{table_float(table, record + 5U), table_float(table, record + 6U),
                        table_float(table, record + 7U)};
        albedo = albedo + (cwise_mul(sample.colour, tint) * claim);
        roughness += sample.data.x * claim;
        occlusion += sample.data.y * claim;
        height += sample.data.z * claim;
        slope = slope + (sample.slope * claim);
        total += claim;
    }

    LayeredSurface surface;
    const f32 scale = 1.0F / total;
    const Vec3 lit =
        albedo * (scale * broad_variation(table, Vec2{receiver.position.x, receiver.position.z}));
    Ground ground;
    ground.albedo = Vec3{saturate(lit.x), saturate(lit.y), saturate(lit.z)};
    ground.roughness = roughness * scale;
    ground.slope = slope * scale;
    ground.normal = receiver.normal;
    if ((features & kLayerWetShore) != 0U) {
        wet_shore(table, receiver, height * scale, ground);
    }
    surface.albedo = ground.albedo;
    surface.roughness = std::clamp(ground.roughness, 0.02F, 1.0F);
    surface.occlusion = saturate(occlusion * scale);
    surface.height = height * scale;
    surface.normal = ground.normal;
    if ((features & kLayerNormalMaps) != 0U) {
        const Vec3 along = ground.slope - (ground.normal * dot(ground.normal, ground.slope));
        surface.normal = normalize(ground.normal - along);
    }
    return surface;
}

namespace {

/// `cyLayerStoredHeight`.
[[nodiscard]] f32 stored_height(Span<const u32> table, u32 x, u32 z) noexcept {
    const u32 index = (z * table[23]) + x;
    const u32 pair = table[table[22] + (index >> 1U)];
    const u32 stored = (index & 1U) == 0U ? pair & 0xFFFFU : pair >> 16U;
    return table_float(table, 25) + (static_cast<f32>(stored) * table_float(table, 26));
}

/// `cyLayerClimb`.
[[nodiscard]] f32 climb_of(Vec3 position, f32 above, f32 reach) noexcept {
    if (above >= reach * kClimbLimit) {
        return 0.0F;
    }
    const auto noise = [&](f32 metres, f32 lane) {
        return (value_noise((position * (1.0F / metres)) + Vec3{0.0F, lane, 0.0F}) * 2.0F) - 1.0F;
    };
    const f32 strays = 1.0F - (noise(0.61F, 41.5F) * 0.5F) - (noise(0.13F, 77.5F) * 0.25F);
    const f32 along = saturate(above * strays / reach);
    return 1.0F - (along * along * (3.0F - (2.0F * along)));
}

/// `cyLayerFacing`.
[[nodiscard]] Vec3 facing_of(Vec3 own, Vec3 ground, f32 share) noexcept {
    const f32 close = saturate((share - 0.7F) / 0.3F);
    const f32 touching = close * close * (3.0F - (2.0F * close));
    const f32 turn = share * mix(saturate(1.0F + dot(own, ground)), 1.0F, touching);
    const Vec3 turned = mix(own, ground, turn);
    const f32 size = length(turned);
    return size > 1.0e-3F ? turned * (1.0F / size) : ground;
}

}  // namespace

GroundUnder ground_under(Span<const u32> table, Vec2 position) noexcept {
    const u32 edge = table[23];
    const f32 spacing = table_float(table, 24);
    const auto lattice = [&](f32 metres) {
        return std::clamp(metres / spacing, 0.0F, static_cast<f32>(edge - 1U));
    };
    const Vec2 at{lattice(position.x), lattice(position.y)};
    const u32 x = std::min(static_cast<u32>(at.x), edge - 2U);
    const u32 z = std::min(static_cast<u32>(at.y), edge - 2U);
    const Vec2 blend{at.x - static_cast<f32>(x), at.y - static_cast<f32>(z)};
    const Vec2 near{stored_height(table, x, z), stored_height(table, x + 1U, z)};
    const Vec2 far{stored_height(table, x, z + 1U), stored_height(table, x + 1U, z + 1U)};
    const Vec2 across{mix(near.x, far.x, blend.y), mix(near.y, far.y, blend.y)};
    GroundUnder ground;
    ground.height = mix(across.x, across.y, blend.x);
    const f32 along_z = mix(far.x - near.x, far.y - near.y, blend.x);
    ground.normal = normalize(Vec3{across.x - across.y, spacing, -along_z});
    return ground;
}

MetSurface meet_ground(Span<const u32> table, const LayerTextures& textures,
                       const SurfaceReceiver& receiver, const LayeredSurface& standing) noexcept {
    if (!layer_table_meets(table)) {
        return {standing, 0.0F};
    }
    const GroundUnder under = ground_under(table, Vec2{receiver.position.x, receiver.position.z});
    const f32 climb =
        climb_of(receiver.position, receiver.position.y - under.height, table_float(table, 27));
    if (climb <= 0.0F) {
        return {standing, 0.0F};
    }
    const LayeredSurface ground = evaluate_layered_surface(table, textures, receiver);
    MetSurface met;
    met.share = saturate(climb + (((ground.height * 2.0F) - 1.0F) * 2.0F * climb * (1.0F - climb)));
    met.surface.albedo = mix(standing.albedo, ground.albedo, met.share);
    met.surface.roughness = mix(standing.roughness, ground.roughness, met.share);
    met.surface.occlusion = mix(standing.occlusion, ground.occlusion, met.share);
    met.surface.height = ground.height;
    met.surface.normal = normalize(facing_of(standing.normal, under.normal, met.share) +
                                   ((ground.normal - receiver.normal) * met.share));
    return met;
}

}  // namespace cy::rendering::layered
