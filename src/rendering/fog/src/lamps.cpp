// SPDX-License-Identifier: MIT
#include <cy/rendering/fog/lamps.h>

#include <cy/core/math/scalar.h>
#include <cy/rendering/post/effects.h>

#include <cmath>

namespace cy::rendering::fog {
namespace {

[[nodiscard]] Vec3 vec3_of(const f32 (&values)[3]) noexcept {
    return Vec3{values[0], values[1], values[2]};
}

[[nodiscard]] Vec4 transform(const Mat4& rows, Vec3 point) noexcept {
    const Vec4 p{point.x, point.y, point.z, 1.0F};
    return Vec4{dot(rows.row(0), p), dot(rows.row(1), p), dot(rows.row(2), p), dot(rows.row(3), p)};
}

/// `distanceAttenuation`'s window in cy/light.slang: smooth to zero at the range.
[[nodiscard]] f32 range_window(f32 distance_squared, f32 range) noexcept {
    const f32 factor = distance_squared / math::max(range * range, 1e-6F);
    const f32 window = math::saturate(1.0F - (factor * factor));
    return window * window;
}

/// The cone of a spot or an emitter, as cy/light.slang shapes it. 1 for a point light.
[[nodiscard]] f32 cone_of(const GpuLight& lamp, Vec3 to_lamp) noexcept {
    if (lamp.kind == kGpuLightPoint) {
        return 1.0F;
    }
    const f32 cosine = -dot(to_lamp, vec3_of(lamp.direction));
    const f32 cone = math::saturate((cosine * lamp.spot_scale) + lamp.spot_bias);
    return lamp.kind == kGpuLightSpot ? cone * cone : cone;
}

}  // namespace

bool fog_takes_light(u32 kind) noexcept {
    return kind == kGpuLightPoint || kind == kGpuLightSpot || kind == kGpuLightEmitter;
}

f32 mean_inverse_square(Vec3 towards, const FogStretch& stretch) noexcept {
    const f32 along = dot(towards, stretch.direction);
    const f32 across = math::max(dot(towards, towards) - (along * along), 0.0F);
    const f32 h = math::max(std::sqrt(across), stretch.radius);
    const f32 s = math::max(stretch.length, 1e-4F);
    const f32 a = (-0.5F * s) - along;
    const f32 b = (0.5F * s) - along;
    return std::atan2(h * s, (h * h) + (a * b)) / (h * s);
}

namespace {

/// Four comparisons about a place of a tile, blended. `x`, `y` in texels from the middle of its
/// first.
[[nodiscard]] f32 lit_in_tile(const FogLamps& lamps, u32 left, u32 top_row, f32 size, f32 x, f32 y,
                              f32 reference) noexcept {
    const f32 fx = std::floor(x);
    const f32 fy = std::floor(y);
    const auto lit = [&](f32 at_x, f32 at_y) {
        const u32 column = left + static_cast<u32>(math::clamp(at_x, 0.0F, size - 1.0F));
        const u32 row = top_row + static_cast<u32>(math::clamp(at_y, 0.0F, size - 1.0F));
        const usize texel = (static_cast<usize>(row) * lamps.atlas_width) + column;
        return texel >= lamps.atlas.size() || reference >= lamps.atlas[texel] ? 1.0F : 0.0F;
    };
    const f32 top = math::lerp(lit(fx, fy), lit(fx + 1.0F, fy), x - fx);
    const f32 bottom = math::lerp(lit(fx, fy + 1.0F), lit(fx + 1.0F, fy + 1.0F), x - fx);
    return math::lerp(top, bottom, y - fy);
}

/// Where a direction from a point lamp is on the face it points at: `cyLampFace` in cy/frame.slang.
struct PointFace {
    f32 x = 0.0F;
    f32 y = 0.0F;
    f32 along = 0.0F;
    u32 index = 0;
};
[[nodiscard]] PointFace point_face(Vec3 from) noexcept {
    const Vec3 size{std::fabs(from.x), std::fabs(from.y), std::fabs(from.z)};
    if (size.x >= size.y && size.x >= size.z) {
        return {from.x >= 0.0F ? -from.z : from.z, from.y, size.x, from.x >= 0.0F ? 0U : 1U};
    }
    if (size.y >= size.z) {
        return {from.y >= 0.0F ? -from.x : from.x, from.z, size.y, from.y >= 0.0F ? 2U : 3U};
    }
    return {from.z >= 0.0F ? from.x : -from.x, from.y, size.z, from.z >= 0.0F ? 4U : 5U};
}

/// `fogPointVisibility` in fog_march.slang.
[[nodiscard]] f32 point_visibility(const FogLamps& lamps, const GpuLight& lamp,
                                   Vec3 relative) noexcept {
    if (lamp.shadow_slot >= math::min(lamps.point_count, kMaxFogPointShadows) ||
        lamps.atlas.empty()) {
        return 1.0F;
    }
    const FogPointShadow& shadow = lamps.points[lamp.shadow_slot];
    if (shadow.size == 0U) {
        return 1.0F;
    }
    const Vec3 from = relative - vec3_of(lamp.position_relative_to_camera);
    const f32 distance = math::max(length(from), 1e-4F);
    const PointFace face = point_face(from * (1.0F - (FogLampShadow{}.bias / distance)));
    if (distance <= FogLampShadow{}.bias || face.along <= kFogPointNear) {
        return 1.0F;
    }
    const f32 size = static_cast<f32>(shadow.size);
    const f32 focal = 1.0F - ((2.0F * kFogPointGuard) / size);
    const f32 reference =
        (kFogPointNear / (lamp.range - kFogPointNear)) * ((lamp.range / face.along) - 1.0F);
    const f32 x = (((face.x * focal / face.along) * 0.5F) + 0.5F) * size;
    const f32 y = (0.5F - ((face.y * focal / face.along) * 0.5F)) * size;
    const f32 seen = lit_in_tile(lamps, shadow.x + ((face.index % 3U) * shadow.size),
                                 shadow.y + ((face.index / 3U) * shadow.size), size, x - 0.5F,
                                 y - 0.5F, reference);
    return math::lerp(1.0F, seen, shadow.strength);
}

}  // namespace

f32 fog_lamp_visibility(const FogLamps& lamps, const GpuLight& lamp, Vec3 relative) noexcept {
    if (lamp.kind == kGpuLightPoint) {
        return point_visibility(lamps, lamp, relative);
    }
    if (lamp.shadow_slot >= math::min(lamps.shadow_count, kMaxFogLampShadows) ||
        lamps.atlas.empty()) {
        return 1.0F;
    }
    const FogLampShadow& shadow = lamps.shadows[lamp.shadow_slot];
    const Vec3 to_lamp = vec3_of(lamp.position_relative_to_camera) - relative;
    const f32 distance = math::max(length(to_lamp), 1e-4F);
    const Vec4 q =
        transform(shadow.relative_to_uv, relative + (to_lamp * (shadow.bias / distance)));
    if (q.w <= 0.0F) {
        return 1.0F;
    }
    const f32 u = q.x / q.w;
    const f32 v = q.y / q.w;
    if (u < 0.0F || u > 1.0F || v < 0.0F || v > 1.0F) {
        return 1.0F;
    }
    const f32 reference = q.z / q.w;
    const f32 size = static_cast<f32>(shadow.size);
    return lit_in_tile(lamps, shadow.x, shadow.y, size, (u * size) - 0.5F, (v * size) - 0.5F,
                       reference);
}

Vec3 fog_lamp_light(const FogLamps& lamps, const MediumSample& medium,
                    const FogStretch& stretch) noexcept {
    Vec3 arriving{0.0F, 0.0F, 0.0F};
    const f32 g = medium.anisotropy();
    for (const GpuLight& lamp : lamps.lights) {
        if (!fog_takes_light(lamp.kind)) {
            continue;
        }
        const Vec3 towards = vec3_of(lamp.position_relative_to_camera) - stretch.middle;
        const f32 squared = dot(towards, towards);
        const Vec3 to_lamp = towards * (1.0F / std::sqrt(math::max(squared, 1e-8F)));
        const f32 shape = range_window(squared, lamp.range) * cone_of(lamp, to_lamp);
        if (shape <= 0.0F) {
            continue;
        }
        const f32 strength = lamp.intensity * shape * mean_inverse_square(towards, stretch) *
                             henyey_greenstein(g, dot(stretch.direction, to_lamp)) *
                             fog_lamp_visibility(lamps, lamp, stretch.middle);
        arriving += vec3_of(lamp.color) * strength;
    }
    return cwise_mul(medium.scattering, arriving);
}

void pack_fog_lamps(const FogLamps& lamps, Span<Vec4> words) noexcept {
    if (words.size() < kFogLampWords) {
        return;
    }
    const u32 shadows = math::min(lamps.shadow_count, kMaxFogLampShadows);
    const u32 points = math::min(lamps.point_count, kMaxFogPointShadows);
    const u32 walked = math::min(lamps.grid.max_elements_per_cluster, kMaxFogLampsPerFroxel);
    words[0] = Vec4{static_cast<f32>(lamps.lights.size()), static_cast<f32>(shadows),
                    static_cast<f32>(walked), static_cast<f32>(kClusterElementTypeCount)};
    words[1] =
        Vec4{static_cast<f32>(lamps.grid.dimensions[0]), static_cast<f32>(lamps.grid.dimensions[1]),
             static_cast<f32>(lamps.grid.dimensions[2]), 0.0F};
    words[2] = Vec4{lamps.grid.near_plane, lamps.grid.far_plane, lamps.grid.slice_scale,
                    lamps.grid.slice_bias};
    words[3] = Vec4{static_cast<f32>(lamps.header_count), static_cast<f32>(lamps.index_count),
                    static_cast<f32>(points), 0.0F};
    for (u32 index = 0; index < shadows; ++index) {
        const FogLampShadow& shadow = lamps.shadows[index];
        const usize at = kFogLampHeaderWords + (static_cast<usize>(index) * kFogLampShadowWords);
        for (u32 row = 0; row < 4; ++row) {
            words[at + row] = shadow.relative_to_uv.row(row);
        }
        words[at + 4U] = Vec4{static_cast<f32>(shadow.x), static_cast<f32>(shadow.y),
                              static_cast<f32>(shadow.size), shadow.bias};
    }
    for (u32 index = 0; index < points; ++index) {
        const FogPointShadow& shadow = lamps.points[index];
        words[kFogLampHeaderWords + (kFogLampShadowWords * kMaxFogLampShadows) + index] =
            Vec4{static_cast<f32>(shadow.x), static_cast<f32>(shadow.y),
                 static_cast<f32>(shadow.size), shadow.strength};
    }
}

}  // namespace cy::rendering::fog
