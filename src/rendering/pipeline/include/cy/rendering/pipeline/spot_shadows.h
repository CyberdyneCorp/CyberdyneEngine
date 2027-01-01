// SPDX-License-Identifier: MIT
#pragma once
// Spot shadow maps: what stands in a frame's spot lights, drawn from where they are.
// `rendering-lighting-and-shadows` — "Point and spot shadow projection": a spot's is "a single
// perspective projection matching the cone".
//
// One texture of eight tiles, drawn every frame by the pipelines that draw the sun's map, so a
// material's cut-outs, a plant's wind and a skinned mesh are in it as they are in the sun's. The
// depth stored is reversed Z, the largest nearest the lamp.
//
// WHICH EIGHT: the spots that cast, reach into the picture and rank highest by `light_importance`.
// They keep the order of the light list, so a tile's owner does not depend on the ranking.
//
//     SpotShadow chosen[kMaxSpotShadows];
//     const u32 count = choose_spot_shadows(lights, eye, frustum, chosen);
//     atlas.create(device);                                   // once
//     ResourceId map = atlas.declare(graph, recorder, count, vertex_reads);  // before `assemble`
//     view.spot_shadow_casters = ...one `spot_shadow_casters(chosen[i])` each...
//     assembly.assemble(...); assembly.set_light_shadow_slot(chosen[i].light, i);
//     upload.spot_shadows = ...one `chosen[i].relative_to_clip` each...
//     write_spot_shadows(slot, {chosen, count}, upload.view);  // `atlas.view()` is bound at `slot`
//
// READERS: the forward pass (`spotShadowVisibility` in cy/frame.slang) and volumetric fog
// (`fog/lamps.h`). A pass that reads the map declares it.

#include <cy/backends/rhi/device.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/math/matrix.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/culling/cull.h>
#include <cy/rendering/forward/frame.h>
#include <cy/rendering/graph/frame_timestamps.h>
#include <cy/rendering/graph/graph.h>
#include <cy/rendering/pipeline/frame_bindings.h>
#include <cy/servers/render/model.h>

namespace cy::rendering::pipeline {

class FrameRecorder;

/// `cy/frame.slang`'s `kCySpotShadowTile` and `kCySpotShadowColumns`.
inline constexpr u32 kSpotShadowTile = 512;
inline constexpr u32 kSpotShadowColumns = 4;
inline constexpr u32 kSpotShadowAtlasWidth = kSpotShadowTile * kSpotShadowColumns;
inline constexpr u32 kSpotShadowAtlasHeight =
    kSpotShadowTile * (kMaxSpotShadows / kSpotShadowColumns);

/// One spot's map.
struct SpotShadow {
    /// Its index in the light list it was chosen from.
    u32 light = 0;
    /// From camera-relative space, and from the world, to the map's clip space.
    Mat4 relative_to_clip = Mat4::identity();
    Mat4 world_to_clip = Mat4::identity();
    /// How wide the lamp itself is, metres: what makes its shadow's edge soft (`soft_shadows.h`).
    f32 size = 0.0F;
    /// Where the lamp is, and the least angle one of the map's texels covers from there.
    Vec3 position;
    f32 texel_angle = 0.0F;
};

/// Tile `index`'s corner, texels.
[[nodiscard]] constexpr rhi::Rect2D spot_shadow_tile(u32 index) noexcept {
    return rhi::Rect2D{static_cast<i32>((index % kSpotShadowColumns) * kSpotShadowTile),
                       static_cast<i32>((index / kSpotShadowColumns) * kSpotShadowTile),
                       kSpotShadowTile, kSpotShadowTile};
}

/// The map of one spot, seen from `eye`. A cone wider than 170 degrees is drawn as one of 170.
[[nodiscard]] SpotShadow spot_shadow_of(const render::LightDescription& light, u32 index,
                                        Vec3 eye) noexcept;

/// The spots of `lights` that get a map, at most `out.size()` of them. How many.
[[nodiscard]] u32 choose_spot_shadows(Span<const render::LightDescription> lights, Vec3 eye,
                                      const Frustum& view, Span<SpotShadow> out) noexcept;

/// The spots that cast and reach into the picture as the chosen ones do, and got no map: indices
/// into `lights`, in its order. They shine through what stands in their way.
[[nodiscard]] Status spots_without_map(Span<const render::LightDescription> lights,
                                       const Frustum& view, Span<const SpotShadow> chosen,
                                       Array<u32>& out) noexcept;

/// Have the forward pass read the maps `chosen` got, from the atlas bound at `texture_slot`. A lamp
/// with a size needs the atlas's `ShadowBlocks` at `blocks_slot`; without them it is taken for one
/// that has none.
void write_spot_shadows(rhi::BindlessIndex texture_slot, Span<const SpotShadow> chosen,
                        FrameViewData& view,
                        rhi::BindlessIndex blocks_slot = kNoMaterialTexture) noexcept;

/// What a map takes: everything in the cone, whether or not the camera sees it.
/// What is smaller than a texel of the map casts nothing into it.
[[nodiscard]] ShadowCullView spot_shadow_casters(const SpotShadow& shadow) noexcept;

class SpotShadowAtlas {
public:
    SpotShadowAtlas() = default;
    ~SpotShadowAtlas();
    SpotShadowAtlas(const SpotShadowAtlas&) = delete;
    SpotShadowAtlas& operator=(const SpotShadowAtlas&) = delete;
    SpotShadowAtlas(SpotShadowAtlas&&) = delete;
    SpotShadowAtlas& operator=(SpotShadowAtlas&&) = delete;

    [[nodiscard]] Status create(rhi::Device& device) noexcept;
    void destroy() noexcept;
    [[nodiscard]] bool created() const noexcept { return device_ != nullptr; }
    /// The atlas as a shader samples it.
    [[nodiscard]] rhi::TextureViewHandle view() const noexcept { return view_; }

    /// Declare the pass that draws `count` maps, which are depth alone
    /// (`PipelineSetup::shadow_depth_only`), and give the atlas to read. Before the frame is
    /// assembled; the recorder draws what the assembled frame holds. `vertex_reads` are the buffers
    /// skinned draws take their vertices from.
    [[nodiscard]] ResourceId declare(RenderGraph& graph, FrameRecorder& recorder, u32 count,
                                     Span<const ResourceId> vertex_reads) noexcept;
    /// Device time of the newest pass that is known to have ended, milliseconds; 0 for none.
    [[nodiscard]] f64 device_ms() const noexcept;

private:
    static void record(const PassContext& context, void* user) noexcept;
    void draw(const PassContext& context) const noexcept;

    rhi::Device* device_ = nullptr;
    rhi::TextureHandle depth_;
    rhi::TextureViewHandle view_;
    FrameTimestamps timer_;
    FrameRecorder* recorder_ = nullptr;
    ResourceId target_ = kInvalidResource;
    u32 count_ = 0;
};

}  // namespace cy::rendering::pipeline
