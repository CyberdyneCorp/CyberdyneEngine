// SPDX-License-Identifier: MIT
#include <cy/rendering/pipeline/sun_shadows.h>

#include <cy/rendering/pipeline/shadow_blocks.h>

#include <cy/core/math/scalar.h>

namespace cy::rendering::pipeline {
namespace {

[[nodiscard]] rhi::Extent3D extent_of(bool grown) noexcept {
    return grown ? rhi::Extent3D{kSunAtlasWidth, kSunAtlasHeight, 1}
                 : rhi::Extent3D{kSunWorldTile, kSunWorldTile, 1};
}

/// A tile's corner in one word, as `cySunPlace` in cy/frame.slang takes it apart.
[[nodiscard]] u32 packed_corner(const rhi::Rect2D& tile) noexcept {
    return static_cast<u32>(tile.x) | (static_cast<u32>(tile.y) << 16U);
}

}  // namespace

ShadowCullView sun_world_casters(const SunShadowFit& fit, const Frustum& camera) noexcept {
    ShadowCullView view;
    view.shadow_frustum = Frustum::from_view_projection(fit.world_to_clip);
    view.camera_frustum = camera;
    view.light_direction = fit.direction;
    view.sweep_distance = fit.radius * 4.0F;
    return view;
}

ShadowCullView sun_cascade_casters(const SunShadowFit& fit, u32 index,
                                   const Frustum& camera) noexcept {
    ShadowCullView view = sun_world_casters(fit, camera);
    view.shadow_frustum = Frustum::from_view_projection(
        sun_cascade_clip(fit.cascades[math::min(index, kMaxSunCascades - 1U)], fit.world_to_clip));
    return view;
}

namespace {

/// The nearest to the eye that a place is which reads map `index`: `cySunShadowMaps`.
[[nodiscard]] f32 read_beyond(const SunShadowFit& fit, u32 index, f32 blend) noexcept {
    if (index == 0U) {
        return 0.0F;
    }
    if (index == fit.cascade_count && fit.last_strength < 1.0F) {
        // The whole of the last cascade is mixed with the world's map.
        return index > 1U ? fit.cascades[index - 2U].reach : 0.0F;
    }
    return fit.cascades[index - 1U].reach * (1.0F - blend);
}

}  // namespace

void leave_out_unseen(ShadowCullView& casters, const SunShadowFit& fit, u32 index,
                      const SunShadowReader& reader) noexcept {
    // The widest filter: the tent of four texels, or the soft edge's and the blocks it asks.
    constexpr f32 kTent = 4.0F;
    constexpr f32 kSoft = 23.0F + (2.0F * static_cast<f32>(kShadowBlock));
    // A distance that the shader works out for itself is not the same to the last bit.
    constexpr f32 kRounding = 0.999F;
    const u32 map = math::min(index, fit.cascade_count);
    const f32 texel =
        map == fit.cascade_count ? fit.texel_world_size : fit.cascades[map].texel_world_size;
    casters.eye = reader.eye;
    casters.floor = reader.floor;
    casters.read_beyond = read_beyond(fit, map, reader.blend) * kRounding;
    casters.filter_width = texel * (reader.soft ? kSoft : kTent);
    casters.least_size = texel;
    casters.least_angle = reader.pixels_per_radian > 0.0F ? 1.0F / reader.pixels_per_radian : 0.0F;
}

void write_sun_shadows(rhi::BindlessIndex texture_slot, u32 light, const SunShadowFit& fit,
                       f32 blend, bool atlas_grown, FrameViewData& view, f32 softness,
                       rhi::BindlessIndex blocks_slot) noexcept {
    for (u32 row = 0; row < 4; ++row) {
        for (u32 column = 0; column < 4; ++column) {
            view.shadow_to_clip[(row * 4U) + column] = fit.relative_to_clip.at(row, column);
        }
    }
    view.shadow_control[0] = texture_slot;
    view.shadow_control[1] = light;
    view.shadow_control[2] = kSunWorldTile;
    view.shadow_control[3] = 1;

    const u32 count = math::min(fit.cascade_count, kMaxSunCascades);
    view.sun_cascade_control[0] = kSunShadowTiled | count;
    view.sun_cascade_control[1] = packed_corner(sun_world_tile(atlas_grown));
    view.sun_cascade_control[2] = kSunCascadeTile;
    view.sun_cascade_control[3] = blocks_slot;
    view.sun_cascade_blend[0] = blend;
    view.sun_cascade_blend[1] = fit.last_strength;
    view.sun_cascade_blend[2] = softness;
    // The world's map is as wide as half the depth it covers, and a cascade so much less.
    view.sun_cascade_blend[3] = kWidestSunEdge / (4.0F * math::max(fit.radius, 1e-3F));
    if (count != 0U) {
        const f32 texel = 0.5F / (fit.cascades[0].scale * static_cast<f32>(kSunCascadeTile));
        view.sun_cascade_blend[3] = math::min(view.sun_cascade_blend[3], kWidestSoftShadow * texel);
    }
    for (u32 index = 0; index < count; ++index) {
        const SunCascade& cascade = fit.cascades[index];
        view.sun_cascade_corners[index] = packed_corner(sun_cascade_tile(index));
        view.sun_cascades[index][0] = cascade.scale;
        view.sun_cascades[index][1] = cascade.offset_x;
        view.sun_cascades[index][2] = cascade.offset_y;
        view.sun_cascades[index][3] = cascade.reach;
    }
}

SunShadowAtlas::~SunShadowAtlas() {
    destroy();
}

Status SunShadowAtlas::create(rhi::Device& device) noexcept {
    if (created()) {
        return fail(ErrorCode::InvalidArgument, "the sun's shadow maps are already created");
    }
    device_ = &device;
    if (Status made = create_targets(false); !made) {
        destroy();
        return made;
    }
    timer_.create(device, "sun shadow timestamps", 2, device.frames_in_flight() - 1U);
    return ok();
}

void SunShadowAtlas::destroy() noexcept {
    if (created()) {
        timer_.destroy();
        destroy_targets();
        device_ = nullptr;
    }
}

Status SunShadowAtlas::make_room(u32 cascades) noexcept {
    if (!created()) {
        return fail(ErrorCode::Unavailable, "the sun's shadow maps are not created");
    }
    if (cascades == 0U || grown_) {
        return ok();
    }
    destroy_targets();
    return create_targets(true);
}

Status SunShadowAtlas::create_targets(bool grown) noexcept {
    rhi::TextureDescription texture;
    texture.name = "sun shadow maps";
    texture.extent = extent_of(grown);
    texture.format = rhi::Format::D32Sfloat;
    texture.usage = rhi::TextureUsage::DepthStencilAttachment | rhi::TextureUsage::Sampled;
    Expected<rhi::TextureHandle, Error> depth = device_->create_texture(texture);
    if (!depth.has_value()) {
        return make_unexpected(depth.error());
    }
    depth_ = *depth;
    rhi::TextureViewDescription sampled;
    sampled.name = "sun shadow maps sampled";
    sampled.texture = depth_;
    Expected<rhi::TextureViewHandle, Error> view = device_->create_texture_view(sampled);
    if (!view.has_value()) {
        return make_unexpected(view.error());
    }
    view_ = *view;
    grown_ = grown;
    return ok();
}

void SunShadowAtlas::destroy_targets() noexcept {
    if (!view_.is_null()) {
        device_->destroy_texture_view(view_);
    }
    if (!depth_.is_null()) {
        device_->destroy_texture(depth_);
    }
    view_ = {};
    depth_ = {};
    grown_ = false;
}

SunShadowTargets SunShadowAtlas::import_into(RenderGraph& graph) const noexcept {
    SunShadowTargets targets;
    if (!created()) {
        return targets;
    }
    const rhi::Extent3D extent = extent_of(grown_);
    TextureRequest request;
    request.name = "sun shadow maps";
    request.format = rhi::Format::D32Sfloat;
    request.width = extent.width;
    request.height = extent.height;
    targets.depth = graph.import_texture(request, depth_, rhi::ImageUse::Undefined);
    targets.color = targets.depth;
    return targets;
}

FramePassCallback SunShadowAtlas::timed(const FramePassCallback& pass) noexcept {
    if (!timer_.created() || pass.record == nullptr) {
        return pass;
    }
    timer_.advance();
    pass_ = pass;
    FramePassCallback wrapped = pass;
    wrapped.record = &record;
    wrapped.user = this;
    return wrapped;
}

void SunShadowAtlas::record(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<SunShadowAtlas*>(user);
    // Reset before the pass opens its rendering scope: a reset is not allowed within one.
    self.timer_.reset(*context.commands);
    self.timer_.stamp(*context.commands, 0);
    self.pass_.record(context, self.pass_.user);
    self.timer_.stamp(*context.commands, 1);
    self.timer_.complete();
}

f64 SunShadowAtlas::device_ms() const noexcept {
    u64 stamps[2] = {};
    const bool read = timer_.read(Span<u64>(stamps)) && stamps[1] >= stamps[0];
    return read ? static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6 : 0.0;
}

rhi::Extent3D SunShadowAtlas::extent() const noexcept {
    return extent_of(grown_);
}

u64 SunShadowAtlas::bytes() const noexcept {
    if (!created()) {
        return 0;
    }
    const rhi::Extent3D extent = extent_of(grown_);
    return u64{extent.width} * extent.height * sizeof(f32);
}

}  // namespace cy::rendering::pipeline
