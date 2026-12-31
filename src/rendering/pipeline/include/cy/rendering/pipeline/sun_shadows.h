// SPDX-License-Identifier: MIT
#pragma once
// The sun's shadow maps in one texture: the whole world's, and before it the cascades fitted to
// what the camera sees. `rendering-lighting-and-shadows` — "Directional shadow cascades".
//
// WHAT THE MAPS SHOW is `cy::rendering::fit_sun_shadows` (lighting/cascades.h). This is where they
// are kept, how they are drawn and what the shaders are told:
//
//     SunShadowAtlas atlas;
//     atlas.create(device);                                       // once
//     const SunShadowFit fit = fit_sun_shadows(...);              // per frame
//     atlas.make_room(fit.cascade_count);                         // before `atlas.view()` is bound
//     const SunShadowTargets targets = atlas.import_into(graph);
//     recorder.set_shadow_targets(targets.color, targets.depth, kSunWorldTile);
//     recorder.set_sun_atlas(atlas.grown(), fit.cascade_count);
//     view.shadow_casters = &casters;                             // the world's map's
//     view.sun_cascade_casters = ...one `sun_cascade_casters(...)` each...
//     assembly.assemble(...);
//     upload.sun_cascades = ...one `sun_cascade_clip(cascade, fit.relative_to_clip)` each...
//     write_sun_shadows(slot, light, fit, settings.blend, atlas.grown(), upload.view);
//
// A WORLD WITHOUT CASCADES PAYS FOR NONE: the texture is the world's map alone until a frame first
// asks for more. A frame that sets `shadow_control` itself and names no cascades has one map that
// fills its texture, as before.
//
// READERS: the forward pass, plants, grass (`cySunShadowMaps` in cy/frame.slang) and volumetric fog
// (`fog::FogShadow`).

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/culling/cull.h>
#include <cy/rendering/forward/frame.h>
#include <cy/rendering/graph/frame_timestamps.h>
#include <cy/rendering/graph/graph.h>
#include <cy/rendering/lighting/cascades.h>
#include <cy/rendering/pipeline/frame_pipelines.h>
#include <cy/rendering/pipeline/soft_shadows.h>

namespace cy::rendering::pipeline {

/// The side of the world's map and of a cascade's, texels.
inline constexpr u32 kSunWorldTile = 2048;
inline constexpr u32 kSunCascadeTile = 1536;
/// Three cascades stand in a row; the fourth is beside the world's map below them.
inline constexpr u32 kSunAtlasWidth = 3U * kSunCascadeTile;
inline constexpr u32 kSunAtlasHeight = kSunCascadeTile + kSunWorldTile;

/// The settings that go with those tiles. `soft` for a sun that has a size.
[[nodiscard]] constexpr SunCascadeSettings sun_cascade_settings(bool soft = false) noexcept {
    SunCascadeSettings settings;
    settings.step_texels = soft ? kSoftShadowStep : 1U;
    settings.resolution = kSunCascadeTile;
    settings.world_resolution = kSunWorldTile;
    return settings;
}

/// Where cascade `index`'s map is in the texture.
[[nodiscard]] constexpr rhi::Rect2D sun_cascade_tile(u32 index) noexcept {
    const bool below = index == 3U;
    return rhi::Rect2D{static_cast<i32>(below ? kSunWorldTile : index * kSunCascadeTile),
                       static_cast<i32>(below ? kSunCascadeTile : 0U), kSunCascadeTile,
                       kSunCascadeTile};
}

/// Where the world's map is in a texture that holds `cascades` others.
[[nodiscard]] constexpr rhi::Rect2D sun_world_tile(bool cascades) noexcept {
    return rhi::Rect2D{0, static_cast<i32>(cascades ? kSunCascadeTile : 0U), kSunWorldTile,
                       kSunWorldTile};
}

/// What the world's map takes, and cascade `index` of it: everything there, or beside the picture,
/// whose shadow falls into the picture.
[[nodiscard]] ShadowCullView sun_world_casters(const SunShadowFit& fit,
                                               const Frustum& camera) noexcept;
[[nodiscard]] ShadowCullView sun_cascade_casters(const SunShadowFit& fit, u32 index,
                                                 const Frustum& camera) noexcept;

/// Who looks at the sun's maps.
struct SunShadowReader {
    Vec3 eye;
    /// Of the picture: half its height over the tangent of half its field of view.
    f32 pixels_per_radian = 0.0F;
    /// `SunCascadeSettings::blend`, and whether the sun has a size (`sun_softness`).
    f32 blend = 0.0F;
    bool soft = false;
    /// The lowest place that receives a shadow, metres.
    f32 floor = 0.0F;
};

/// Take out of `casters`, the view of cascade `index` or of the world's map for
/// `fit.cascade_count`, those whose shadow nobody sees there: a place reads one map by its distance
/// from the eye, and what is near reads a finer one; and those whose shadow is smaller than one of
/// the map's texels or one of the picture's pixels.
void leave_out_unseen(ShadowCullView& casters, const SunShadowFit& fit, u32 index,
                      const SunShadowReader& reader) noexcept;

/// Have the frame's shaders read the maps `fit` describes, from the texture bound at
/// `texture_slot`, for directional light `light`. `atlas_grown` is `SunShadowAtlas::grown`,
/// `softness` is `sun_softness` of the light, which needs the texture's `ShadowBlocks` at
/// `blocks_slot`.
void write_sun_shadows(rhi::BindlessIndex texture_slot, u32 light, const SunShadowFit& fit,
                       f32 blend, bool atlas_grown, FrameViewData& view, f32 softness = 0.0F,
                       rhi::BindlessIndex blocks_slot = kNoMaterialTexture) noexcept;

/// One texture under both names: the maps are depth alone (`PipelineSetup::shadow_depth_only`).
struct SunShadowTargets {
    ResourceId color = kInvalidResource;
    ResourceId depth = kInvalidResource;
};

class SunShadowAtlas {
public:
    SunShadowAtlas() = default;
    ~SunShadowAtlas();
    SunShadowAtlas(const SunShadowAtlas&) = delete;
    SunShadowAtlas& operator=(const SunShadowAtlas&) = delete;
    SunShadowAtlas(SunShadowAtlas&&) = delete;
    SunShadowAtlas& operator=(SunShadowAtlas&&) = delete;

    /// The world's map alone.
    [[nodiscard]] Status create(rhi::Device& device) noexcept;
    void destroy() noexcept;
    [[nodiscard]] bool created() const noexcept { return device_ != nullptr; }

    /// Hold cascades from now on, if `cascades` is not zero. The first time the texture is made
    /// again, and `view()` is another: call it with no frame in flight, before the view is bound.
    [[nodiscard]] Status make_room(u32 cascades) noexcept;
    [[nodiscard]] rhi::Extent3D extent() const noexcept;
    /// Whether the texture has the cascades' tiles.
    [[nodiscard]] bool grown() const noexcept { return grown_; }

    /// The depths as a shader reads them.
    [[nodiscard]] rhi::TextureViewHandle view() const noexcept { return view_; }
    /// This frame's name for the target of the shadow pass.
    [[nodiscard]] SunShadowTargets import_into(RenderGraph& graph) const noexcept;
    /// `pass`, the frame's shadow pass, with its time on the device taken. Once a frame.
    [[nodiscard]] FramePassCallback timed(const FramePassCallback& pass) noexcept;
    /// That time in the newest frame known to have ended, milliseconds; 0 for none.
    [[nodiscard]] f64 device_ms() const noexcept;
    /// Device memory of the texture, bytes.
    [[nodiscard]] u64 bytes() const noexcept;

private:
    [[nodiscard]] Status create_targets(bool grown) noexcept;
    void destroy_targets() noexcept;
    static void record(const PassContext& context, void* user) noexcept;

    rhi::Device* device_ = nullptr;
    rhi::TextureHandle depth_;
    rhi::TextureViewHandle view_;
    FrameTimestamps timer_;
    FramePassCallback pass_;
    bool grown_ = false;
};

}  // namespace cy::rendering::pipeline
