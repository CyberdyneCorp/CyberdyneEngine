// SPDX-License-Identifier: MIT
#include <cy/rendering/pipeline/spot_shadows.h>

#include <cy/core/math/projection.h>
#include <cy/core/math/scalar.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/lighting/lights.h>
#include <cy/rendering/pipeline/frame_recorder.h>

#include <cmath>

namespace cy::rendering::pipeline {
namespace {

/// What stands nearer a lamp than this is its own housing, and does not put it out.
constexpr f32 kNearPlane = 0.1F;
constexpr f32 kWidestCone = 2.9670597F;  // 170 degrees
/// The map is a little wider than the cone, so that a comparison at its edge has neighbours.
constexpr f32 kMargin = 1.03F;

[[nodiscard]] bool casts_spot_shadow(const render::LightDescription& light,
                                     const Frustum& view) noexcept {
    return light.kind == render::LightKind::Spot && light.casts_shadow &&
           light.mobility != render::LightMobility::Static && light.intensity > 0.0F &&
           light.range > kNearPlane &&
           view.intersects(Sphere{light.transform.translation, light.range});
}

}  // namespace

SpotShadow spot_shadow_of(const render::LightDescription& light, u32 index, Vec3 eye) noexcept {
    const Vec3 forward = normalize(light.transform.rotation * Vec3{0.0F, 0.0F, -1.0F});
    const Vec3 up = std::fabs(forward.y) > 0.95F ? Vec3{0.0F, 0.0F, 1.0F} : Vec3{0.0F, 1.0F, 0.0F};
    const f32 angle = math::min(light.outer_cone_radians * 2.0F * kMargin, kWidestCone);
    // MIRRORED, which turns every triangle's winding round. The shadow pipelines keep the faces
    // turned from the light, for the sun's map; here they keep the faces the lamp lights. A solid
    // that stands on the ground has its far face in the ground's own plane, and the bias that lifts
    // the ground clear of its own depth would lift it past that: a line of light along every foot.
    const Mat4 projection = Mat4::from_scale(Vec3{-1.0F, 1.0F, 1.0F}) *
                            perspective_reversed_z(math::max(angle, 0.01F), 1.0F, kNearPlane,
                                                   math::max(light.range, kNearPlane * 2.0F));
    const Vec3 at = light.transform.translation;
    // From the camera, not through the world: far from the origin the difference is what is exact.
    const Vec3 relative = at - eye;
    return SpotShadow{index, projection * look_at(relative, relative + forward, up),
                      projection * look_at(at, at + forward, up),
                      math::max(light.source_width, 0.0F)};
}

u32 choose_spot_shadows(Span<const render::LightDescription> lights, Vec3 eye, const Frustum& view,
                        Span<SpotShadow> out) noexcept {
    f32 importance[kMaxSpotShadows] = {};
    u32 kept[kMaxSpotShadows] = {};
    const u32 room = math::min(static_cast<u32>(out.size()), kMaxSpotShadows);
    u32 count = 0;
    // Highest first. An equal one goes after those already there, which are earlier in the list.
    for (u32 index = 0; index < lights.size(); ++index) {
        if (!casts_spot_shadow(lights[index], view)) {
            continue;
        }
        const f32 rank = light_importance(lights[index], eye, lights[index].intensity);
        u32 place = count;
        while (place > 0U && importance[place - 1U] < rank) {
            --place;
        }
        if (place >= room) {
            continue;
        }
        count = math::min(count + 1U, room);
        for (u32 at = count - 1U; at > place; --at) {
            importance[at] = importance[at - 1U];
            kept[at] = kept[at - 1U];
        }
        importance[place] = rank;
        kept[place] = index;
    }
    // Back in the order of the list, so that a tile's owner does not depend on the ranking.
    for (u32 end = 1; end < count; ++end) {
        const u32 light = kept[end];
        u32 at = end;
        for (; at > 0U && kept[at - 1U] > light; --at) {
            kept[at] = kept[at - 1U];
        }
        kept[at] = light;
    }
    for (u32 index = 0; index < count; ++index) {
        out[index] = spot_shadow_of(lights[kept[index]], kept[index], eye);
    }
    return count;
}

Status spots_without_map(Span<const render::LightDescription> lights, const Frustum& view,
                         Span<const SpotShadow> chosen, Array<u32>& out) noexcept {
    out.clear();
    usize next = 0;
    for (u32 index = 0; index < lights.size(); ++index) {
        // Both lists are in the order of the lights.
        if (next < chosen.size() && chosen[next].light == index) {
            ++next;
            continue;
        }
        if (!casts_spot_shadow(lights[index], view)) {
            continue;
        }
        if (Status added = out.push_back(index); !added) {
            return added;
        }
    }
    return ok();
}

void write_spot_shadows(rhi::BindlessIndex texture_slot, Span<const SpotShadow> chosen,
                        FrameViewData& view, rhi::BindlessIndex blocks_slot) noexcept {
    const u32 count = math::min(static_cast<u32>(chosen.size()), kMaxSpotShadows);
    view.spot_shadow_control[0] = count == 0U ? kNoMaterialTexture : texture_slot;
    view.spot_shadow_control[1] = count;
    view.spot_shadow_control[2] = blocks_slot;
    for (u32 index = 0; index < count; ++index) {
        const Mat4& to_clip = chosen[index].relative_to_clip;
        view.spot_shadow_sizes[index] =
            blocks_slot != kNoMaterialTexture ? chosen[index].size : 0.0F;
        for (u32 row = 0; row < 4; ++row) {
            for (u32 column = 0; column < 4; ++column) {
                view.spot_shadow_to_clip[index][(row * 4U) + column] = to_clip.at(row, column);
            }
        }
    }
}

ShadowCullView spot_shadow_casters(const SpotShadow& shadow) noexcept {
    ShadowCullView view;
    view.shadow_frustum = Frustum::from_view_projection(shadow.world_to_clip);
    view.tight = false;
    return view;
}

SpotShadowAtlas::~SpotShadowAtlas() {
    destroy();
}

Status SpotShadowAtlas::create(rhi::Device& device) noexcept {
    if (created()) {
        return fail(ErrorCode::InvalidArgument, "the spot shadow atlas is already created");
    }
    rhi::TextureDescription texture;
    texture.name = "spot shadow atlas";
    texture.format = rhi::Format::R32Sfloat;
    texture.extent = rhi::Extent3D{kSpotShadowAtlasWidth, kSpotShadowAtlasHeight, 1};
    texture.usage = rhi::TextureUsage::ColorAttachment | rhi::TextureUsage::Sampled |
                    rhi::TextureUsage::TransferSource;
    Expected<rhi::TextureHandle, Error> color = device.create_texture(texture);
    if (!color.has_value()) {
        return make_unexpected(color.error());
    }
    texture.name = "spot shadow atlas depth";
    texture.format = rhi::Format::D32Sfloat;
    texture.usage = rhi::TextureUsage::DepthStencilAttachment;
    Expected<rhi::TextureHandle, Error> depth = device.create_texture(texture);
    if (!depth.has_value()) {
        device.destroy_texture(*color);
        return make_unexpected(depth.error());
    }
    rhi::TextureViewDescription sampled;
    sampled.name = "spot shadow atlas sampled";
    sampled.texture = *color;
    Expected<rhi::TextureViewHandle, Error> view = device.create_texture_view(sampled);
    if (!view.has_value()) {
        device.destroy_texture(*color);
        device.destroy_texture(*depth);
        return make_unexpected(view.error());
    }
    device_ = &device;
    color_ = *color;
    depth_ = *depth;
    view_ = *view;
    timer_.create(device, "spot shadow timestamps", 2, device.frames_in_flight() - 1U);
    return ok();
}

void SpotShadowAtlas::destroy() noexcept {
    if (!created()) {
        return;
    }
    timer_.destroy();
    device_->destroy_texture_view(view_);
    device_->destroy_texture(color_);
    device_->destroy_texture(depth_);
    color_ = {};
    depth_ = {};
    view_ = {};
    device_ = nullptr;
}

ResourceId SpotShadowAtlas::declare(RenderGraph& graph, FrameRecorder& recorder, u32 count,
                                    Span<const ResourceId> vertex_reads) noexcept {
    if (!created() || count == 0U) {
        return kInvalidResource;
    }
    recorder_ = &recorder;
    count_ = math::min(count, kMaxSpotShadows);
    TextureRequest request;
    request.name = "spot shadow atlas";
    request.format = rhi::Format::R32Sfloat;
    request.width = kSpotShadowAtlasWidth;
    request.height = kSpotShadowAtlasHeight;
    request.extra_usage = rhi::TextureUsage::TransferSource;
    color_target_ = graph.import_texture(request, color_, rhi::ImageUse::Undefined);
    request.name = "spot shadow atlas depth";
    request.format = rhi::Format::D32Sfloat;
    request.extra_usage = {};
    depth_target_ = graph.import_texture(request, depth_, rhi::ImageUse::Undefined);
    PassBuilder pass = graph.add_pass("spot shadows", rhi::QueueKind::Graphics);
    for (const ResourceId vertices : vertex_reads) {
        pass.read(vertices, rhi::Access::VertexAttributeRead);
    }
    pass.write(color_target_, rhi::Access::ColorAttachmentWrite)
        .write(depth_target_, rhi::Access::DepthStencilAttachmentWrite)
        .record(&record, this);
    return color_target_;
}

void SpotShadowAtlas::record(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<SpotShadowAtlas*>(user);
    if (!self.timer_.created()) {
        self.draw(context);
        return;
    }
    self.timer_.advance();
    self.timer_.reset(*context.commands);
    self.timer_.stamp(*context.commands, 0);
    self.draw(context);
    self.timer_.stamp(*context.commands, 1);
    self.timer_.complete();
}

f64 SpotShadowAtlas::device_ms() const noexcept {
    u64 stamps[2] = {};
    const bool timed = timer_.read(Span<u64>(stamps)) && stamps[1] >= stamps[0];
    return timed ? static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6 : 0.0;
}

void SpotShadowAtlas::draw(const PassContext& context) const noexcept {
    rhi::RenderAttachment color;
    color.view = context.executor->view(color_target_);
    color.load = rhi::LoadOp::Clear;
    color.store = rhi::StoreOp::Store;
    // Reversed Z: nothing in the way is the far plane, zero.
    for (f32& channel : color.clear.color) {
        channel = 0.0F;
    }
    rhi::RenderAttachment depth;
    depth.view = context.executor->view(depth_target_);
    depth.load = rhi::LoadOp::Clear;
    depth.store = rhi::StoreOp::DontCare;
    depth.clear = rhi::reversed_z_depth_clear();
    rhi::RenderingInfo info;
    info.render_area = rhi::Rect2D{0, 0, kSpotShadowAtlasWidth, kSpotShadowAtlasHeight};
    info.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
    info.depth_attachment = depth;
    context.commands->begin_rendering(info);
    for (u32 index = 0; index < count_; ++index) {
        const rhi::Rect2D tile = spot_shadow_tile(index);
        context.commands->set_viewport(
            rhi::Viewport{static_cast<f32>(tile.x), static_cast<f32>(tile.y),
                          static_cast<f32>(tile.width), static_cast<f32>(tile.height), 0.0F, 1.0F});
        context.commands->set_scissor(tile);
        recorder_->draw_spot_shadow(context, index);
    }
    context.commands->end_rendering();
}

}  // namespace cy::rendering::pipeline
