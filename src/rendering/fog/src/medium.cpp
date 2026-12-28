// SPDX-License-Identifier: MIT
#include <cy/rendering/fog/medium.h>

#include <cy/core/math/scalar.h>
#include <cy/rendering/post/effects.h>

#include <cmath>

namespace cy::rendering::fog {
namespace {

/// The signed distance inward from a volume's boundary, metres: positive inside. Not a Euclidean
/// distance for the cone, whose slanted side is measured horizontally — the edge ramp is a few
/// froxels wide, and what it has to be is continuous and zero on the boundary.
[[nodiscard]] f32 inside_distance(const FogVolume& volume, Vec3 world) noexcept {
    const Vec3 local = conjugate(volume.rotation) * (world - volume.centre);
    const f32 radial = std::sqrt((local.x * local.x) + (local.z * local.z));
    switch (volume.shape) {
        case FogVolumeShape::Box:
            return math::min(
                volume.size.x - std::fabs(local.x),
                math::min(volume.size.y - std::fabs(local.y), volume.size.z - std::fabs(local.z)));
        case FogVolumeShape::Sphere:
            return volume.size.x - length(local);
        case FogVolumeShape::Cylinder:
            return math::min(volume.size.x - radial, volume.size.y - std::fabs(local.y));
        case FogVolumeShape::Cone: {
            const f32 height = math::max(volume.size.y, 1e-6F);
            const f32 radius = volume.size.x * (1.0F - (local.y / height));
            return math::min(math::min(local.y, height - local.y), radius - radial);
        }
    }
    return -1.0F;
}

void add_medium(MediumSample& sample, f32 extinction, Vec3 albedo, f32 anisotropy, Vec3 emission,
                f32 cos_to_sun) noexcept {
    sample.emission += emission;
    if (extinction <= 0.0F) {
        return;
    }
    const Vec3 scattering = albedo * extinction;
    const f32 phase = henyey_greenstein(anisotropy, cos_to_sun);
    sample.extinction += extinction;
    sample.scattering += scattering;
    sample.sun_scattering += scattering * phase;
    const f32 scattered = (scattering.x + scattering.y + scattering.z) / 3.0F;
    sample.scattered += scattered;
    sample.scattered_anisotropy += scattered * anisotropy;
}

/// `hashPcg3d` in cy/noise.slang, its first word as a number in [0, 1).
[[nodiscard]] f32 lattice_value(u32 x, u32 y, u32 z) noexcept {
    x = (x * 1664525U) + 1013904223U;
    y = (y * 1664525U) + 1013904223U;
    z = (z * 1664525U) + 1013904223U;
    x += y * z;
    y += z * x;
    z += x * y;
    x ^= x >> 16U;
    y ^= y >> 16U;
    z ^= z >> 16U;
    x += y * z;
    return static_cast<f32>(x >> 8U) * (1.0F / 16777216.0F);
}

/// Value noise on a lattice that comes round after `kFogNoisePeriod`.
[[nodiscard]] f32 value_noise(Vec3 at) noexcept {
    constexpr u32 kMask = static_cast<u32>(kFogNoisePeriod) - 1U;
    const Vec3 cell{std::floor(at.x), std::floor(at.y), std::floor(at.z)};
    const Vec3 t = at - cell;
    const auto ease = [](f32 f) { return f * f * (3.0F - (2.0F * f)); };
    const Vec3 weight{ease(t.x), ease(t.y), ease(t.z)};
    const auto low = [](f32 value) { return static_cast<u32>(static_cast<i32>(value)); };
    const u32 x = low(cell.x);
    const u32 y = low(cell.y);
    const u32 z = low(cell.z);
    f32 sum = 0.0F;
    for (u32 corner = 0; corner < 8; ++corner) {
        const u32 dx = corner & 1U;
        const u32 dy = (corner >> 1U) & 1U;
        const u32 dz = corner >> 2U;
        const f32 share = (dx != 0U ? weight.x : 1.0F - weight.x) *
                          (dy != 0U ? weight.y : 1.0F - weight.y) *
                          (dz != 0U ? weight.z : 1.0F - weight.z);
        sum += lattice_value((x + dx) & kMask, (y + dy) & kMask, (z + dz) & kMask) * share;
    }
    return sum;
}

}  // namespace

Vec3 fog_noise_drift(Vec3 velocity, f64 seconds, f32 scale) noexcept {
    const f64 period = static_cast<f64>(kFogNoisePeriod) * static_cast<f64>(scale);
    const auto along = [&](f32 speed) {
        return static_cast<f32>(std::fmod(static_cast<f64>(speed) * seconds, period));
    };
    return Vec3{along(velocity.x), along(velocity.y), along(velocity.z)};
}

f32 fog_noise_factor(const FogNoise& noise, Vec3 world) noexcept {
    if (noise.strength <= 0.0F) {
        return 1.0F;
    }
    const Vec3 moved = (world - noise.drift) / math::max(noise.scale, 1.0e-2F);
    const Vec3 at{moved.x, moved.y * 2.0F, moved.z};
    // Two sizes of it, the smaller a third, and drawn out to fill the range: averaged, noise is
    // seldom far from its middle.
    const f32 mixed = (value_noise(at) * (2.0F / 3.0F)) + (value_noise(at * 2.0F) / 3.0F);
    const f32 bank = math::clamp((mixed - 0.5F) * 3.2F, -1.0F, 1.0F);
    return 1.0F + (noise.strength * bank);
}

f32 extinction_for_visibility(f32 metres) noexcept {
    return -std::log(kKoschmiederContrast) / math::max(metres, 1e-3F);
}

f32 height_fog_extinction(const HeightFog& fog, f32 altitude) noexcept {
    if (fog.extinction <= 0.0F) {
        return 0.0F;
    }
    const f32 above = math::max(altitude - fog.base_height, 0.0F);
    return fog.extinction * std::exp(-above / math::max(fog.scale_height, 1e-3F));
}

f32 fog_volume_coverage(const FogVolume& volume, Vec3 world) noexcept {
    const f32 inside = inside_distance(volume, world);
    if (inside <= 0.0F) {
        return 0.0F;
    }
    if (volume.edge <= 0.0F) {
        return 1.0F;
    }
    return math::saturate(inside / volume.edge);
}

MediumSample sample_medium(const FogMedium& medium, Vec3 world, f32 cos_to_sun) noexcept {
    MediumSample sample;
    add_medium(sample,
               height_fog_extinction(medium.height, world.y) *
                   fog_noise_factor(medium.height.noise, world),
               medium.height.albedo, medium.height.anisotropy, Vec3{0.0F, 0.0F, 0.0F}, cos_to_sun);
    const u32 count = math::min(medium.volume_count, kMaxFogVolumes);
    for (u32 index = 0; index < count; ++index) {
        const FogVolume& volume = medium.volumes[index];
        const f32 inside = fog_volume_coverage(volume, world);
        if (inside <= 0.0F) {
            continue;
        }
        const f32 coverage = inside * fog_noise_factor(volume.noise, world);
        add_medium(sample, volume.extinction * coverage, volume.albedo, volume.anisotropy,
                   volume.emission * coverage, cos_to_sun);
    }
    return sample;
}

bool medium_is_empty(const FogMedium& medium) noexcept {
    if (medium.height.extinction > 0.0F) {
        return false;
    }
    const u32 count = math::min(medium.volume_count, kMaxFogVolumes);
    for (u32 index = 0; index < count; ++index) {
        const FogVolume& volume = medium.volumes[index];
        if (volume.extinction > 0.0F || max_component(volume.emission) > 0.0F) {
            return false;
        }
    }
    return true;
}

}  // namespace cy::rendering::fog
