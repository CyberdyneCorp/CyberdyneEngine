// SPDX-License-Identifier: MIT
#pragma once
// Point and spot lights in the fog, spots with the shadows of what stands in them.
// `rendering-post-processing` — "Volumetric fog", "Light shafts".
//
// ================================================================================================
// WHICH LIGHTS A FROXEL TAKES
// ================================================================================================
//
// Those of its cluster: the lists the frame's surfaces are shaded from, out of the same buffers.
// The march looks its cluster up as a fragment does and walks at most `kMaxFogLampsPerFroxel`
// entries, or the grid's own maximum when that is less. The count in a cluster's header only
// shortens the walk.
//
// ================================================================================================
// WHAT A LAMP ADDS OVER A SUB-STEP
// ================================================================================================
//
//     J = scattering * phase(g, cos) * colour * intensity * window * cone * V * <1 / d^2>
//
// THE INVERSE SQUARE IS A MEAN OVER THE SUB-STEP, in closed form, and everything else is taken at
// its middle. A sub-step far from the eye is metres long; the value at its middle would make a lamp
// between two samples dark and one on a sample glare, and the glow would jump as the camera moves:
//
//     <1 / d^2> = atan2(h * s, h^2 + a * b) / (h * s)
//
// with h the ray's distance from the lamp, s the sub-step's length, and a and b its two ends
// measured from the point nearest the lamp. h is never less than half a froxel's width, which is
// what a column stands for.
//
// A MIXTURE'S ANISOTROPY is the mean of its media's, by how much each scatters: a phase function
// for each of them and each lamp would cost their product.
//
// ================================================================================================
// SHADOWS
// ================================================================================================
//
// `GpuLight::shadow_slot` names a tile of the frame's spot shadow atlas
// (`pipeline/spot_shadows.h`), and for a point light one of the cells of the lamps
// (`pipeline/lamp_shadows.h`), in the same texture. A lamp without one shines through what stands
// in its way: a point light with no size, and those past the atlas' tiles. Area and baked lights
// are not in the fog.

#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/fog/medium.h>
#include <cy/rendering/forward/cluster.h>
#include <cy/rendering/lighting/lights.h>

namespace cy::rendering::fog {

inline constexpr u32 kMaxFogLampShadows = 8;
/// The most lamps one froxel takes, whatever a grid or a buffer says. `kCyFogMaxLamps`.
inline constexpr u32 kMaxFogLampsPerFroxel = 64;
/// The nearest a sub-step comes to a lamp, metres: a lamp has a size.
inline constexpr f32 kFogLampRadius = 0.05F;

/// One spot's tile of the shadow atlas.
struct FogLampShadow {
    /// The march's space to the TILE's texture space and the stored reversed-Z depth, as
    /// `FogShadow::relative_to_uv`.
    Mat4 relative_to_uv = Mat4::identity();
    /// The tile's corner and its side, texels.
    u32 x = 0;
    u32 y = 0;
    u32 size = 0;
    /// How far towards the lamp a point is moved before it is compared, metres.
    f32 bias = 0.05F;
};

/// The most point lamps with shadows: `pipeline::kMaxLampShadows`.
inline constexpr u32 kMaxFogPointShadows = 32;
/// The nearest a caster is to a point lamp, metres, and what a face sees past its quarter of the
/// sphere on each side, of its own: `pipeline::kLampShadowNear` and `kLampShadowGuard`.
inline constexpr f32 kFogPointNear = 0.1F;
inline constexpr f32 kFogPointGuard = 10.0F / 256.0F;

/// One point lamp's six faces of the shadow atlas, three across and two down.
struct FogPointShadow {
    u32 x = 0;
    u32 y = 0;
    /// A face's side, texels; zero for none.
    u32 size = 0;
    /// How much of the shadow is used.
    f32 strength = 1.0F;
};

/// The frame's lamps.
struct FogLamps {
    /// The frame's light records, camera-relative, in the order its cluster lists index them.
    Span<const GpuLight> lights;
    FogLampShadow shadows[kMaxFogLampShadows];
    u32 shadow_count = 0;
    FogPointShadow points[kMaxFogPointShadows];
    u32 point_count = 0;
    /// The grid the lists were assigned on, and how long the two buffers are.
    ClusterGrid grid{};
    u32 header_count = 0;
    u32 index_count = 0;
    /// THE PROCESSOR'S HALF ONLY: the atlas as the device drew it, row-major, or empty for one
    /// where nothing stands in any lamp's way.
    Span<const f32> atlas;
    u32 atlas_width = 0;
};

/// A stretch of a ray, as the march takes it.
struct FogStretch {
    /// Its middle, in the march's space.
    Vec3 middle{0.0F, 0.0F, 0.0F};
    /// The ray's direction, normalised.
    Vec3 direction{0.0F, 0.0F, -1.0F};
    f32 length = 0.0F;
    /// Half a froxel's width there: the nearest it comes to a lamp.
    f32 radius = kFogLampRadius;
};

/// The mean of 1 / d^2 over a stretch. `towards` is the lamp from the stretch's middle.
[[nodiscard]] f32 mean_inverse_square(Vec3 towards, const FogStretch& stretch) noexcept;

/// Whether the fog takes a light of this kind (`GpuLight::kind`): a point, a spot or an emitter.
[[nodiscard]] bool fog_takes_light(u32 kind) noexcept;

/// 1 where `shadow_slot`'s lamp reaches `relative`, 0 behind an occluder: four comparisons,
/// blended.
[[nodiscard]] f32 fog_lamp_visibility(const FogLamps& lamps, const GpuLight& lamp,
                                      Vec3 relative) noexcept;

/// What every lamp scatters towards the eye over a stretch, per metre. This walks all of them,
/// where the device walks a cluster's.
[[nodiscard]] Vec3 fog_lamp_light(const FogLamps& lamps, const MediumSample& medium,
                                  const FogStretch& stretch) noexcept;

/// The words the march reads the lamps from: four, five for each spot's shadow and one for each
/// point lamp's.
inline constexpr u32 kFogLampHeaderWords = 4;
inline constexpr u32 kFogLampShadowWords = 5;
inline constexpr u32 kFogLampWords =
    kFogLampHeaderWords + (kFogLampShadowWords * kMaxFogLampShadows) + kMaxFogPointShadows;

/// Pack them. The grid's exact fields are small enough for a float to hold.
void pack_fog_lamps(const FogLamps& lamps, Span<Vec4> words) noexcept;

}  // namespace cy::rendering::fog
