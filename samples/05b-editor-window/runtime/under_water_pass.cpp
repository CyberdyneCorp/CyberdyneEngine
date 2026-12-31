// SPDX-License-Identifier: MIT
// See under_water_pass.h.

#include "under_water_pass.h"

#include "water_passes.h"

#include "../../10-world/shaders/water_body_scene_msl.h"
#include "../../10-world/shaders/water_body_scene_spirv.h"
#include "../../10-world/shaders/water_under_msl.h"
#include "../../10-world/shaders/water_under_spirv.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace cy::sample::editor_window {
namespace {

using namespace rendering;
using enum rhi::ShaderStage;
using world::WaterParams;
using world::WaterVertex;
using world::WorldPush;

constexpr rhi::Format kHdr = rhi::Format::Rgba16Sfloat;
constexpr rhi::Format kMotion = rhi::Format::Rg16Sfloat;
constexpr auto kGraphics = Vertex | Fragment;
/// How far below the line the water is dark, as a share of the picture's height.
constexpr f32 kLineWidth = 0.007F;

/// `underwater` in shaders/water_under.slang.
using EyeWords = std::array<Vec4, 3 + (3 * kMostNear)>;

[[nodiscard]] WaterCode screen_code() noexcept {
    return water_code("screenVertex", Vertex, world::kScreenVertexMsl, world::kScreenVertexSpirv);
}

/// Over what is there, as much as the shader says.
[[nodiscard]] rhi::ColorAttachmentState laid_over() noexcept {
    rhi::ColorAttachmentState colour;
    colour.format = kHdr;
    colour.blend_enable = true;
    colour.source_color = rhi::BlendFactor::SourceAlpha;
    colour.destination_color = rhi::BlendFactor::OneMinusSourceAlpha;
    colour.source_alpha = rhi::BlendFactor::Zero;
    colour.destination_alpha = rhi::BlendFactor::One;
    return colour;
}

}  // namespace

UnderWater::~UnderWater() {
    for (const auto pipeline : {medium_, underside_, copy_pipeline_, unmoved_pipeline_}) {
        if (!pipeline.is_null()) {
            device_.destroy_graphics_pipeline(pipeline);
        }
    }
    for (const auto layout : {water_layout_, screen_layout_}) {
        if (!layout.is_null()) {
            device_.destroy_pipeline_layout(layout);
        }
    }
    for (const auto layout : {atmosphere_layout_, input_layout_, picture_layout_}) {
        if (!layout.is_null()) {
            device_.destroy_descriptor_set_layout(layout);
        }
    }
    for (const auto buffer : {neutral_, parameters_, sun_, eye_, corners_, triangles_}) {
        if (!buffer.is_null()) {
            device_.destroy_buffer(buffer);
        }
    }
}

Status UnderWater::room(rhi::BufferHandle& handle, u64& held, u64 bytes,
                        rhi::BufferUsage usage) noexcept {
    if (!handle.is_null() && held >= bytes) {
        return ok();
    }
    if (!handle.is_null()) {
        device_.destroy_buffer(handle);
        handle = {};
    }
    rhi::BufferDescription desc;
    desc.name = "under water";
    desc.size = bytes;
    desc.usage = usage;
    desc.memory = rhi::MemoryUse::Upload;
    const auto made = device_.create_buffer(desc);
    if (!made) {
        return make_unexpected(made.error());
    }
    handle = *made;
    held = bytes;
    return device_.buffer_mapped_pointer(handle) != nullptr
               ? ok()
               : fail(ErrorCode::Internal, "the buffer for the view under water is not mapped");
}

Status UnderWater::make_layouts() noexcept {
    using enum rhi::DescriptorKind;
    const rhi::DescriptorKind air[] = {StorageBuffer, StorageBuffer, StorageBuffer};
    const rhi::DescriptorKind water[] = {SampledTexture, SampledTexture, SampledTexture,
                                         StorageBuffer,  SampledTexture, StorageBuffer,
                                         StorageBuffer};
    const rhi::DescriptorKind picture[] = {SampledTexture, SampledTexture};
    if (Status made = make_water_layout(device_, "under water: air",
                                        Span<const rhi::DescriptorKind>(air), atmosphere_layout_);
        !made) {
        return made;
    }
    if (Status made = make_water_layout(device_, "under water",
                                        Span<const rhi::DescriptorKind>(water), input_layout_);
        !made) {
        return made;
    }
    if (Status made = make_water_layout(device_, "under water: pictures",
                                        Span<const rhi::DescriptorKind>(picture), picture_layout_);
        !made) {
        return made;
    }
    const rhi::DescriptorSetLayoutHandle sets[] = {atmosphere_layout_, input_layout_};
    const rhi::PushConstantRange range{kGraphics, 0, sizeof(WorldPush)};
    rhi::PipelineLayoutDescription desc;
    desc.name = "under water";
    desc.set_layouts = {sets, 2};
    desc.push_constants = {&range, 1};
    const auto seen = device_.create_pipeline_layout(desc);
    if (!seen) {
        return make_unexpected(seen.error());
    }
    water_layout_ = *seen;
    desc.name = "under water: screen";
    desc.set_layouts = {&picture_layout_, 1};
    desc.push_constants = {};
    const auto screen = device_.create_pipeline_layout(desc);
    if (!screen) {
        return make_unexpected(screen.error());
    }
    screen_layout_ = *screen;
    return ok();
}

Status UnderWater::make_buffers() noexcept {
    // An authored world has no cloud shadows and its air is its fog: all off.
    constexpr u64 kAir = 5 * sizeof(Vec4);
    struct Wanted {
        rhi::BufferHandle& handle;
        u64 bytes;
    };
    for (const Wanted& wanted : {Wanted{neutral_, kAir}, Wanted{parameters_, sizeof(WaterParams)},
                                 Wanted{sun_, sizeof(SunWords)}, Wanted{eye_, sizeof(EyeWords)}}) {
        u64 held = 0;
        if (Status made = room(wanted.handle, held, wanted.bytes, rhi::BufferUsage::Storage);
            !made) {
            return made;
        }
    }
    std::memset(device_.buffer_mapped_pointer(neutral_), 0, kAir);
    const auto set = device_.allocate_descriptor_set(atmosphere_layout_, false);
    if (!set) {
        return make_unexpected(set.error());
    }
    atmosphere_ = *set;
    const rhi::DescriptorWrite writes[] = {read_buffer(0, neutral_), read_buffer(1, neutral_),
                                           read_buffer(2, neutral_)};
    return device_.update_descriptor_set(atmosphere_, {writes, 3});
}

Status UnderWater::make_medium() noexcept {
    const rhi::ColorAttachmentState colour = laid_over();
    rhi::GraphicsPipelineDescription desc;
    desc.name = "under water";
    desc.layout = water_layout_;
    desc.color_attachments = {&colour, 1};
    desc.rasterisation.cull_mode = rhi::CullMode::None;
    // It puts back the depth from before the waters.
    desc.depth_stencil.format = rhi::Format::D32Sfloat;
    desc.depth_stencil.depth_test_enable = true;
    desc.depth_stencil.depth_write_enable = true;
    desc.depth_stencil.depth_compare = rhi::CompareOp::Always;
    return make_water_pipeline(device_, desc, screen_code(),
                               water_code("mediumFragment", Fragment, world::kMediumFragmentMsl,
                                          world::kMediumFragmentSpirv),
                               medium_);
}

Status UnderWater::make_underside() noexcept {
    const rhi::VertexBinding stream{0, sizeof(WaterVertex), rhi::VertexInputRate::PerVertex};
    const rhi::VertexAttribute corner[] = {
        {0, 0, rhi::Format::Rgb32Sfloat, offsetof(WaterVertex, position)},
        {1, 0, rhi::Format::Rgb32Sfloat, offsetof(WaterVertex, normal)},
    };
    const rhi::ColorAttachmentState colour = laid_over();
    rhi::GraphicsPipelineDescription desc;
    desc.name = "water from below";
    desc.layout = water_layout_;
    desc.vertex_bindings = {&stream, 1};
    desc.vertex_attributes = {corner, 2};
    desc.color_attachments = {&colour, 1};
    desc.rasterisation.cull_mode = rhi::CullMode::None;
    desc.depth_stencil.format = rhi::Format::D32Sfloat;
    desc.depth_stencil.depth_test_enable = true;
    desc.depth_stencil.depth_write_enable = true;
    return make_water_pipeline(
        device_, desc,
        water_code("undersideVertex", Vertex, world::kUndersideVertexMsl,
                   world::kUndersideVertexSpirv),
        water_code("undersideFragment", Fragment, world::kUndersideFragmentMsl,
                   world::kUndersideFragmentSpirv),
        underside_);
}

Status UnderWater::make_screen(bool copies, rhi::GraphicsPipelineHandle& result) noexcept {
    rhi::ColorAttachmentState colour;
    colour.format = copies ? kHdr : kMotion;
    rhi::GraphicsPipelineDescription desc;
    desc.name = copies ? "before what is under water" : "under water without a history";
    desc.layout = screen_layout_;
    desc.color_attachments = {&colour, 1};
    desc.rasterisation.cull_mode = rhi::CullMode::None;
    if (copies) {
        desc.depth_stencil.format = rhi::Format::D32Sfloat;
        desc.depth_stencil.depth_test_enable = true;
        desc.depth_stencil.depth_write_enable = true;
        desc.depth_stencil.depth_compare = rhi::CompareOp::Always;
    }
    return make_water_pipeline(
        device_, desc, screen_code(),
        copies ? water_code("copyFragment", Fragment, world::kCopyFragmentMsl,
                            world::kCopyFragmentSpirv)
               : water_code("unmovedFragment", Fragment, world::kUnmovedFragmentMsl,
                            world::kUnmovedFragmentSpirv),
        result);
}

Status UnderWater::make() noexcept {
    if (made_) {
        return ok();
    }
    if (Status made = make_layouts(); !made) {
        return made;
    }
    if (Status made = make_buffers(); !made) {
        return made;
    }
    if (Status made = make_medium(); !made) {
        return made;
    }
    if (Status made = make_underside(); !made) {
        return made;
    }
    if (Status made = make_screen(true, copy_pipeline_); !made) {
        return made;
    }
    if (Status made = make_screen(false, unmoved_pipeline_); !made) {
        return made;
    }
    made_ = true;
    return ok();
}

Status UnderWater::attach(assembly::FrameSinks& sinks, bool wholly, OceanPreview* ocean,
                          const assembly::AssemblyDescription& frame) noexcept {
    if (Status made = make(); !made) {
        return made;
    }
    // The scene's extent, which an upscaled frame gives apart from its own.
    width_ = frame.render_width == 0U ? frame.width : frame.render_width;
    height_ = frame.render_height == 0U ? frame.height : frame.render_height;
    wholly_ = wholly;
    dry_ = false;
    ocean_ = ocean;
    waters_ = sinks.water;
    fog_ = kInvalidResource;
    shade_by({}, kInvalidResource);
    sinks.water = {&declare, this};
    return ok();
}

Expected<SurfaceMesh, Error> UnderWater::put_mesh(const WaterBody& body, Vec3 eye) noexcept {
    const u64 corners = body.corners.size() * sizeof(WaterVertex);
    const u64 triangles = body.triangles.size() * sizeof(u32);
    if (Status made = room(corners_, corner_bytes_, corners, rhi::BufferUsage::Vertex); !made) {
        return make_unexpected(made.error());
    }
    if (Status made = room(triangles_, triangle_bytes_, triangles, rhi::BufferUsage::Index);
        !made) {
        return make_unexpected(made.error());
    }
    auto* out = static_cast<WaterVertex*>(device_.buffer_mapped_pointer(corners_));
    for (const WaterCorner& corner : body.corners) {
        // A river's falls along it.
        const f32 fall = corner.shape[2];
        *out++ = {corner.at - eye,
                  normalize(Vec3{corner.shape[0] * fall, 1.0F, corner.shape[1] * fall})};
    }
    std::memcpy(device_.buffer_mapped_pointer(triangles_), body.triangles.data(), triangles);
    return SurfaceMesh{corners_, triangles_, static_cast<u32>(body.triangles.size())};
}

Status UnderWater::prepare(const Water& water, const std::vector<Vec3>& about) noexcept {
    recorded = ok();
    push_ = water.push;
    push_.eye[3] = 0.0F;
    mesh_ = water.mesh;
    WaterParams params = water.params;
    params.optical_detail[3] = fog_ != kInvalidResource ? 1.0F : 0.0F;
    std::memcpy(device_.buffer_mapped_pointer(parameters_), &params, sizeof(params));
    const SunWords sun = sun_words(shadow_);
    std::memcpy(device_.buffer_mapped_pointer(sun_), sun.data(), sizeof(sun));
    const Vec3 lost = loss_with_depth(water.optics);
    EyeWords eye{};
    eye[0] = {water.surface.along_x, water.surface.along_z, water.surface.height, 0.0F};
    eye[1] = {lost.x, lost.y, lost.z, water.inland ? 1.0F : 0.0F};
    const usize triangles = std::min(about.size() / 3, kMostNear);
    const usize corners = 3 * triangles;
    eye[2] = {kLineWidth * static_cast<f32>(height_), static_cast<f32>(triangles),
              water.wholly ? 1.0F : 0.0F, 0.0F};
    for (usize corner = 0; corner < corners; ++corner) {
        eye[3 + corner] = {about[corner].x, about[corner].y, about[corner].z, 0.0F};
    }
    std::memcpy(device_.buffer_mapped_pointer(eye_), eye.data(), sizeof(eye));
    return ok();
}

PassId UnderWater::declare(RenderGraph& graph, const ScreenSpaceStageInputs& inputs,
                           void* user) noexcept {
    auto& self = *static_cast<UnderWater*>(user);
    self.colour_ = inputs.target;
    self.depth_ = inputs.depth;
    self.velocity_ = inputs.velocity;
    TextureRequest request;
    request.name = "the frame before what is under water";
    request.format = kHdr;
    request.width = self.width_;
    request.height = self.height_;
    self.before_ = graph.create_texture(request);
    request.name = "the depth before what is under water";
    request.format = rhi::Format::D32Sfloat;
    self.before_depth_ = graph.create_texture(request);

    using enum rhi::Access;
    constexpr auto graphics = rhi::QueueKind::Graphics;
    auto copied = graph.add_pass("before what is under water", graphics);
    copied.read(inputs.target, FragmentSampledRead)
        .read(inputs.depth, FragmentSampledRead)
        .write(self.before_, ColorAttachmentWrite)
        .write(self.before_depth_, DepthStencilAttachmentWrite)
        .record(&copy, user);
    const PassId first = copied.id();
    if (self.wholly_) {
        if (self.ocean_ != nullptr) {
            self.ocean_->draw_sky_on(inputs);
        }
    } else if (self.waters_.declare != nullptr) {
        const PassId waters = self.waters_.declare(graph, inputs, self.waters_.user);
        if (waters == kInvalidPass) {
            return waters;
        }
    }
    auto seen = graph.add_pass("under water", graphics);
    seen.read(self.before_, FragmentSampledRead)
        .read(self.before_depth_, FragmentSampledRead)
        .use(inputs.target, ColorAttachmentReadWrite)
        .write(inputs.depth, DepthStencilAttachmentWrite)
        .record(&draw, user);
    if (self.fog_ != kInvalidResource) {
        seen.read(self.fog_, FragmentSampledRead);
    }
    if (self.shadow_.enabled) {
        seen.read(self.shadow_map_, FragmentSampledRead);
    }
    // Nothing follows what the waves show through them.
    if (inputs.velocity != kInvalidResource) {
        graph.add_pass("under water without a history", graphics)
            .read(self.before_depth_, FragmentSampledRead)
            .read(inputs.depth, FragmentSampledRead)
            .use(inputs.velocity, ColorAttachmentReadWrite)
            .record(&unmoved, user);
    }
    return first;
}

void UnderWater::begin(const PassContext& context, ResourceId colour, ResourceId depth,
                       rhi::LoadOp load) const noexcept {
    rhi::RenderAttachment attachment;
    attachment.view = context.executor->view(colour);
    attachment.load = load;
    attachment.store = rhi::StoreOp::Store;
    rhi::RenderingInfo info;
    info.render_area = {0, 0, width_, height_};
    info.color_attachments = {&attachment, 1};
    if (depth != kInvalidResource) {
        info.depth_attachment.view = context.executor->view(depth);
        info.depth_attachment.load = load;
        info.depth_attachment.store = rhi::StoreOp::Store;
        info.depth_attachment.clear = rhi::reversed_z_depth_clear();
    }
    context.commands->begin_rendering(info);
    context.commands->set_scissor(info.render_area);
    context.commands->set_viewport(
        {0, 0, static_cast<f32>(width_), static_cast<f32>(height_), 0, 1});
}

void UnderWater::cover(const PassContext& context, rhi::GraphicsPipelineHandle pipeline,
                       ResourceId first, ResourceId second) noexcept {
    const auto set = device_.allocate_descriptor_set(picture_layout_, true);
    if (!set) {
        recorded = make_unexpected(set.error());
        return;
    }
    const rhi::DescriptorWrite writes[] = {read_texture(0, context.executor->view(first)),
                                           read_texture(1, context.executor->view(second))};
    recorded = device_.update_descriptor_set(*set, {writes, 2});
    if (!recorded) {
        return;
    }
    context.commands->bind_graphics_pipeline(pipeline);
    context.commands->bind_descriptor_sets(screen_layout_, 0, {&*set, 1});
    context.commands->draw(3, 1, 0, 0);
}

void UnderWater::copy(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<UnderWater*>(user);
    if (self.dry_) {
        return;
    }
    self.begin(context, self.before_, self.before_depth_, rhi::LoadOp::Clear);
    self.cover(context, self.copy_pipeline_, self.colour_, self.depth_);
    context.commands->end_rendering();
}

Expected<rhi::DescriptorSetHandle, Error> UnderWater::inputs(
    const PassContext& context) const noexcept {
    auto set = device_.allocate_descriptor_set(input_layout_, true);
    if (!set) {
        return set;
    }
    const rhi::DescriptorWrite writes[] = {
        read_texture(0, context.executor->view(before_)),
        read_texture(1, context.executor->view(before_depth_)),
        // Something has to be bound, and is not read, where there is no fog or no shadow.
        read_texture(2, context.executor->view(fog_ != kInvalidResource ? fog_ : before_)),
        read_buffer(3, parameters_),
        read_texture(4, context.executor->view(shadow_.enabled ? shadow_map_ : before_depth_)),
        read_buffer(5, sun_),
        read_buffer(6, eye_),
    };
    if (Status written =
            device_.update_descriptor_set(*set, Span<const rhi::DescriptorWrite>(writes));
        !written) {
        return make_unexpected(written.error());
    }
    return set;
}

void UnderWater::draw(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<UnderWater*>(user);
    if (self.dry_ || !self.recorded) {
        return;
    }
    const auto set = self.inputs(context);
    if (!set) {
        self.recorded = make_unexpected(set.error());
        return;
    }
    self.begin(context, self.colour_, self.depth_, rhi::LoadOp::Load);
    auto& cmd = *context.commands;
    const rhi::DescriptorSetHandle sets[] = {self.atmosphere_, *set};
    const Span<const u8> push{reinterpret_cast<const u8*>(&self.push_), sizeof(self.push_)};
    for (const auto pipeline : {self.medium_, self.underside_}) {
        cmd.bind_graphics_pipeline(pipeline);
        cmd.bind_descriptor_sets(self.water_layout_, 0, {sets, 2});
        cmd.push_constants(self.water_layout_, kGraphics, 0, push);
        if (pipeline == self.medium_) {
            cmd.draw(3, 1, 0, 0);
            continue;
        }
        const u64 offset = 0;
        cmd.bind_vertex_buffers(0, {&self.mesh_.corners, 1}, {&offset, 1});
        cmd.bind_index_buffer(self.mesh_.triangles, 0, true);
        cmd.draw_indexed(self.mesh_.count, 1, 0, 0, 0);
    }
    cmd.end_rendering();
}

void UnderWater::unmoved(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<UnderWater*>(user);
    if (self.dry_ || !self.recorded) {
        return;
    }
    self.begin(context, self.velocity_, kInvalidResource, rhi::LoadOp::Load);
    self.cover(context, self.unmoved_pipeline_, self.before_depth_, self.depth_);
    context.commands->end_rendering();
}

}  // namespace cy::sample::editor_window
