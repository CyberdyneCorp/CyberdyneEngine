#pragma once
// Directional shadow cascades: splits, stabilisation, and the blend between them. Task 4.4.2.
//
// `rendering-lighting-and-shadows` — "Directional shadow cascades": a configurable count (default
// 4), splits "derived from a blend of logarithmic and uniform distributions, with an
// artist-controllable blend factor", cascades "**stabilised**: the shadow projection SHALL be
// snapped to texel increments and sized by a bounding sphere of the cascade frustum, so shadows do
// not swim as the camera rotates", transitions blended over a band, and the depth range maximised
// by fitting the near plane to the caster bounds.
//
// ================================================================================================
// WHY A BOUNDING SPHERE AND NOT A BOUNDING BOX — THE ONE THING THAT MAKES SHADOWS STOP CRAWLING
// ================================================================================================
//
// A box fitted to a cascade's frustum corners changes SIZE as the camera rotates, because the
// frustum is not rotationally symmetric. Every size change rescales the shadow projection, every
// rescale moves every texel, and the result is shadow edges that crawl continuously while the
// camera turns — the artefact everybody recognises and nobody can localise.
//
// A sphere fitted to the same corners has a radius that depends only on the split distances and the
// field of view. It is bigger than the box, so it wastes some resolution; it does not change when
// the camera rotates, which is the entire point. With a fixed radius the projection's scale is
// constant, so a texel is a fixed world size, and the remaining motion — the sphere's centre
// sliding with the camera — is removed by snapping that centre to whole texels.
//
// Both halves are needed. A fixed size with an unsnapped centre still crawls, at a texel's scale.
//
// ================================================================================================
// NO DEVICE, NO GRAPH
// ================================================================================================
//
// Everything here is matrices and distances. The shadow passes that consume them are forward/'s,
// and keeping the arithmetic here means the swimming test — rotate the camera, assert the
// projection did not move by less than a texel — needs no GPU at all.

#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/math/shapes.h>
#include <cy/core/math/transform.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>

namespace cy::rendering {

inline constexpr u32 kMaxShadowCascades = 8;

struct CascadeSettings {
    /// `rendering-lighting-and-shadows`' default.
    u32 count = 4;
    /// Texels on a side, per cascade. What the texel snapping is quantised to.
    u32 resolution = 2048;
    /// 0 gives uniform splits, 1 gives logarithmic ones. The "artist-controllable blend factor";
    /// 0.75 is the usual compromise, favouring the logarithmic distribution that matches how
    /// perspective actually distributes detail.
    f32 split_blend = 0.75F;
    /// How far the shadowed range extends. Cascades cover [near, shadow_distance], not the whole
    /// view frustum: shadowing the far plane of an infinite projection is not a thing that can be
    /// done.
    f32 shadow_distance = 150.0F;
    /// The transition band between two cascades, as a fraction of the nearer one's extent. Both
    /// cascades are sampled inside it and blended.
    f32 transition_fraction = 0.1F;
    /// Where the last cascade starts fading out, as a fraction of `shadow_distance`. "WHEN a
    /// fragment is beyond the last cascade THEN shadowing SHALL fade out over a configurable
    /// distance rather than ending abruptly."
    f32 fade_start_fraction = 0.85F;
    /// How far behind the cascade's sphere the light's near plane is pulled, in units of the
    /// sphere's radius, so that casters outside the cascade still project into it. Larger keeps
    /// more casters and spends depth precision.
    f32 caster_extent_scale = 1.0F;
};

/// One cascade, fully derived.
struct ShadowCascade {
    /// The view-space depth range this cascade covers, in metres along the view direction.
    f32 near_distance = 0.0F;
    f32 far_distance = 0.0F;
    /// The stabilised bounding sphere, in world space.
    Vec3 center{0.0F, 0.0F, 0.0F};
    f32 radius = 0.0F;
    Mat4 view = Mat4::identity();
    /// Reversed-Z orthographic, like every other projection this engine builds.
    Mat4 projection = Mat4::identity();
    Mat4 view_projection = Mat4::identity();
    /// The world size of one shadow texel. What the normal-offset bias is scaled by, and the
    /// quantum the centre was snapped to.
    f32 texel_world_size = 0.0F;
};

/// The camera the cascades are fitted to. Semantic, for the same reason `render::Projection` is.
struct CascadeCamera {
    Vec3 position{0.0F, 0.0F, 0.0F};
    /// Normalised, orthonormal. The camera's own basis: `forward` is its −Z.
    Vec3 forward{0.0F, 0.0F, -1.0F};
    Vec3 up{0.0F, 1.0F, 0.0F};
    Vec3 right{1.0F, 0.0F, 0.0F};
    f32 fov_y_radians = 1.0471975512F;
    f32 aspect = 16.0F / 9.0F;
    f32 near_plane = 0.1F;
};

/// The split distances, blended between uniform and logarithmic.
///
/// `out` receives `settings.count` distances: the FAR distance of each cascade. The near distance
/// of cascade i is the far distance of cascade i−1, and of cascade 0 it is the camera's near plane.
[[nodiscard]] Status compute_cascade_splits(const CascadeSettings& settings, f32 near_plane,
                                            Span<f32> out) noexcept;

/// Fit, stabilise and snap every cascade. `out` must hold `settings.count` entries.
///
/// `light_direction` is the direction the light TRAVELS, normalised — the same convention
/// `GpuLight::direction` uses, so a caller cannot pass one and mean the other.
[[nodiscard]] Status compute_cascades(const CascadeSettings& settings, const CascadeCamera& camera,
                                      Vec3 light_direction, Span<ShadowCascade> out) noexcept;

/// Which cascade a view-space depth falls in, and how far through its transition band it is.
///
/// `blend` is 0 outside the band and rises to 1 at the far edge of it, where the NEXT cascade takes
/// over entirely. A shader samples both and lerps by it, which is what removes the seam.
struct CascadeLookup {
    u32 index = 0;
    f32 blend = 0.0F;
    /// 1 inside the shadowed range, falling to 0 past `fade_start_fraction · shadow_distance`.
    f32 fade = 1.0F;
};

[[nodiscard]] CascadeLookup select_cascade(const CascadeSettings& settings,
                                           Span<const ShadowCascade> cascades,
                                           f32 view_depth) noexcept;

// ================================================================================================
// THE SUN'S SHADOWS OVER A WORLD OF KNOWN SIZE
// ================================================================================================
//
// `compute_cascades` divides a depth range between a near plane and a shadow distance, which suits
// a camera that stands in what it looks at. A camera high over a map has nothing in its first tens
// of metres, and a world has an end: past it there is nothing to shadow. `fit_sun_shadows` is for
// those. One map holds the whole world, as coarse as the world is large, and before it stand up to
// four finer ones fitted to the camera:
//
//   A LADDER OF DISTANCES that never moves: 8, 16, 32 ... metres. Cascade i shadows what is nearer
//   the eye than its rung. The first in use is the first that reaches the world's box, so a
//   camera that rises lets go of the low ones when nothing is left below them. Nothing in the
//   picture changes at that moment, and the size of a texel never changes gradually, which would
//   make every shadow's edge crawl.
//
//   THE BOX, AND NOT WHAT IS IN THE PICTURE. A thing close to the eye that comes into the picture
//   would call for low rungs, take them from the far end, and every distant shadow would coarsen in
//   that frame. The eye's distance to the box changes only as the eye does. What the picture holds
//   decides how many rungs are worth drawing, and the ones left out are past all of it.
//
//   ONE LIGHT SPACE. Every map has the same axes and the same depth range, the world's own, so what
//   casts from outside the picture is in each of them, and a cascade is the world's map scaled and
//   moved: three numbers.
//
//   NEVER COARSER THAN THE WORLD'S MAP. A cascade that would be is left out, so a small world has
//   its one map and nothing else.

inline constexpr u32 kMaxSunCascades = 4;

struct SunCascadeSettings {
    /// How many cascades stand before the world's map, at most `kMaxSunCascades`.
    u32 count = kMaxSunCascades;
    /// Texels on a side: a cascade's, and the world's map's.
    u32 resolution = 1536;
    u32 world_resolution = 2048;
    /// The first rung of the ladder, metres. Each next one is twice as far.
    f32 nearest_reach = 8.0F;
    /// The last part of a cascade's reach, as a fraction of it, over which the next takes over.
    f32 blend = 0.15F;
    /// A cascade follows the camera by so many of its texels at a time. More than one for a filter
    /// that reads every so-manieth texel, which would otherwise see others after each step.
    u32 step_texels = 1;
};

/// What the shadows are fitted to.
struct SunShadowScene {
    /// Everything that casts or receives.
    Aabb bounds;
    /// The box the first rung is chosen by: `bounds`, or less of it. What stands out of it is
    /// shadowed as finely as what is inside, by the first rung there is.
    Aabb body;
    /// How far from the eye the farthest thing in the picture is, metres; 0 for an empty picture.
    f32 farthest_seen = 0.0F;
};

struct SunCascade {
    /// It shadows what is nearer the eye than this, metres.
    f32 reach = 0.0F;
    /// From the world's map's clip space to this one's: `xy * scale + (offset_x, offset_y)`.
    f32 scale = 1.0F;
    f32 offset_x = 0.0F;
    f32 offset_y = 0.0F;
    f32 texel_world_size = 0.0F;
};

struct SunShadowFit {
    /// The way the light travels.
    Vec3 direction{0.0F, -1.0F, 0.0F};
    /// Half the width of the world's map, and the depth every map covers, metres.
    f32 radius = 1.0F;
    f32 depth_range = 1.0F;
    f32 texel_world_size = 0.0F;
    /// The world's map: from the world, and from camera-relative space.
    Mat4 world_to_clip = Mat4::identity();
    Mat4 relative_to_clip = Mat4::identity();
    u32 cascade_count = 0;
    SunCascade cascades[kMaxSunCascades];
    /// How much of the last cascade is used, 0 to 1. A camera that rises lets go of the lowest rung
    /// and gains one at the far end; that one comes in by degrees.
    f32 last_strength = 1.0F;
};

/// Fit the sun's maps. `light_direction` is the direction the light TRAVELS.
[[nodiscard]] SunShadowFit fit_sun_shadows(const SunCascadeSettings& settings,
                                           const CascadeCamera& camera, Vec3 light_direction,
                                           const SunShadowScene& scene) noexcept;

/// `to_clip`, one of the fit's two matrices, taken on to a cascade's clip space.
[[nodiscard]] Mat4 sun_cascade_clip(const SunCascade& cascade, const Mat4& to_clip) noexcept;

/// Where a receiver `distance` metres from the eye is looked up, as the shader does it: cascade
/// `index`, or the world's map for `index == cascade_count`, and how much of the next one.
[[nodiscard]] CascadeLookup select_sun_cascade(const SunCascadeSettings& settings,
                                               const SunShadowFit& fit, f32 distance) noexcept;

}  // namespace cy::rendering
