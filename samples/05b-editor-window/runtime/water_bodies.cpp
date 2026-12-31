// SPDX-License-Identifier: MIT
// See water_bodies.h.

#include "water_bodies.h"

#include "ocean_preview.h"

#include "../../10-world/shaders/water_body_msl.h"
#include "../../10-world/shaders/water_body_scene_msl.h"
#include "../../10-world/shaders/water_body_scene_spirv.h"
#include "../../10-world/shaders/water_body_spirv.h"

#include <cy/backends/rhi/pipeline.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cy::sample::editor_window {
namespace {

using namespace rendering;
using world::WaterParams;
using world::WorldPush;

constexpr rhi::Format kHdr = rhi::Format::Rgba16Sfloat;
constexpr rhi::Format kMotion = rhi::Format::Rg16Sfloat;
constexpr auto kGraphics = rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment;
constexpr f32 kSceneUnits = 65536.0F;

struct Code {
    const char* name;
    rhi::ShaderStage stage;
    Span<const u8> metal;
    Span<const u32> spirv;
};

template <class Metal, usize M>
[[nodiscard]] Code code(const char* name, rhi::ShaderStage stage, const Metal& metal,
                        const u32 (&spirv)[M]) noexcept {
    return Code{name,
                stage,
                {reinterpret_cast<const u8*>(std::data(metal)), std::size(metal) - 1},
                {spirv, M}};
}

[[nodiscard]] Expected<rhi::ShaderModuleHandle, Error> module(rhi::Device& device,
                                                              const Code& code) noexcept {
    rhi::ShaderModuleDescription desc;
    desc.name = code.name;
    desc.stage = code.stage;
    if (device.capabilities().native_shader_format() == rhi::ShaderFormat::Msl) {
        desc.native_format = rhi::ShaderFormat::Msl;
        desc.native = code.metal;
        desc.entry_point = code.name;
    } else {
        desc.spirv = code.spirv;
        desc.entry_point = "main";
    }
    return device.create_shader_module(desc);
}

/// `desc` with the two shaders, which are gone again when it is made or refused.
[[nodiscard]] Status make_pipeline(rhi::Device& device, rhi::GraphicsPipelineDescription& desc,
                                   const Code& vertex, const Code& fragment,
                                   rhi::GraphicsPipelineHandle& result) noexcept {
    const auto first = module(device, vertex);
    if (!first) {
        return make_unexpected(first.error());
    }
    const auto second = module(device, fragment);
    if (!second) {
        device.destroy_shader_module(*first);
        return make_unexpected(second.error());
    }
    desc.vertex_shader = *first;
    desc.fragment_shader = *second;
    const auto made = device.create_graphics_pipeline(desc);
    device.destroy_shader_module(*second);
    device.destroy_shader_module(*first);
    if (!made) {
        return make_unexpected(made.error());
    }
    result = *made;
    return ok();
}

[[nodiscard]] Status make_layout(rhi::Device& device, const char* name,
                                 Span<const rhi::DescriptorKind> kinds,
                                 rhi::DescriptorSetLayoutHandle& result) noexcept {
    rhi::DescriptorBinding bindings[4]{};
    for (u32 index = 0; index < kinds.size(); ++index) {
        bindings[index].binding = index;
        bindings[index].kind = kinds[index];
        bindings[index].count = 1;
        bindings[index].stages = rhi::ShaderStage::Fragment;
    }
    rhi::DescriptorSetLayoutDescription desc;
    desc.name = name;
    desc.bindings = {bindings, kinds.size()};
    const auto made = device.create_descriptor_set_layout(desc);
    if (!made) {
        return make_unexpected(made.error());
    }
    result = *made;
    return ok();
}

[[nodiscard]] rhi::DescriptorWrite read_texture(u32 binding, rhi::TextureViewHandle view) noexcept {
    rhi::DescriptorWrite write;
    write.binding = binding;
    write.kind = rhi::DescriptorKind::SampledTexture;
    write.texture_view = view;
    write.use = rhi::ImageUse::SampledRead;
    return write;
}

void put(f32 (&out)[4], Vec3 value, f32 last) noexcept {
    out[0] = value.x;
    out[1] = value.y;
    out[2] = value.z;
    out[3] = last;
}

/// How far the nearest of `body` is, horizontally or not.
[[nodiscard]] f32 distance_to(const WaterBody& body, Vec3 eye) noexcept {
    const Vec3 nearest = cwise_max(body.bounds.min, cwise_min(body.bounds.max, eye));
    return length(nearest - eye);
}

}  // namespace

WaterBodies::~WaterBodies() {
    for (const auto pipeline : {lake_pipeline_, copy_pipeline_, unmoved_pipeline_}) {
        if (!pipeline.is_null()) {
            device_.destroy_graphics_pipeline(pipeline);
        }
    }
    for (const auto layout : {surface_pipeline_layout_, screen_pipeline_layout_}) {
        if (!layout.is_null()) {
            device_.destroy_pipeline_layout(layout);
        }
    }
    for (const auto layout : {atmosphere_layout_, surface_layout_, picture_layout_}) {
        if (!layout.is_null()) {
            device_.destroy_descriptor_set_layout(layout);
        }
    }
    for (const auto buffer : {neutral_, parameters_, corners_, triangles_}) {
        if (!buffer.is_null()) {
            device_.destroy_buffer(buffer);
        }
    }
}

void WaterBodies::read(const scene::serialization::World& world, const AuthoredWindSettings& wind,
                       f64 seconds) {
    std::vector<AuthoredLake> lakes = read_lakes(world);
    if (lakes != lakes_) {
        lakes_ = std::move(lakes);
        bodies_.clear();
        std::ranges::transform(lakes_, std::back_inserter(bodies_), lake_body);
    }
    drawn_.clear();
    if (!bodies_.empty()) {
        change_.step(inland_sea(wind, 0.0F), seconds);
    }
}

void WaterBodies::append_to(std::vector<f32>& out) const {
    for (const WaterBody& body : bodies_) {
        const water::WaterOptics& optics = body.optics;
        out.insert(out.end(), {body.ripples, body.foam, body.caustic_strength, optics.absorption.x,
                               optics.absorption.y, optics.absorption.z, optics.scattering.x,
                               optics.scattering.y, optics.scattering.z});
        for (const Vec3 corner : body.corners) {
            out.insert(out.end(), {corner.x, corner.y, corner.z});
        }
    }
}

Status WaterBodies::choose(const Frustum& frustum, Vec3 eye,
                           const assembly::AssemblyDescription& frame) noexcept {
    width_ = frame.width;
    height_ = frame.height;
    drawn_.clear();
    for (usize index = 0; index < bodies_.size(); ++index) {
        // A little up and down, for a flat box is thin enough to be missed.
        Aabb bounds = bodies_[index].bounds;
        bounds.min.y -= 0.5F;
        bounds.max.y += 0.5F;
        if (frustum.intersects(bounds)) {
            drawn_.push_back({index, 0, 0});
        }
    }
    if (drawn_.empty()) {
        return ok();
    }
    // The farthest first: a nearer one's reflections and bed may be what it drew.
    std::ranges::sort(drawn_, [this, eye](const Drawn& a, const Drawn& b) {
        const f32 first = distance_to(bodies_[a.body], eye);
        const f32 second = distance_to(bodies_[b.body], eye);
        return first != second ? first > second : a.body < b.body;
    });
    if (drawn_.size() > kMostBodies) {
        drawn_.erase(drawn_.begin(), drawn_.end() - kMostBodies);
    }
    if (Status made = make(); !made) {
        drawn_.clear();
        return made;
    }
    return put_meshes(eye);
}

Status WaterBodies::room(rhi::BufferHandle& handle, u64& held, u64 bytes,
                         rhi::BufferUsage usage) noexcept {
    if (!handle.is_null() && held >= bytes) {
        return ok();
    }
    if (!handle.is_null()) {
        device_.destroy_buffer(handle);
        handle = {};
    }
    rhi::BufferDescription desc;
    desc.name = "authored waters";
    desc.size = bytes + (bytes / 2);
    desc.usage = usage;
    desc.memory = rhi::MemoryUse::Upload;
    const auto made = device_.create_buffer(desc);
    if (!made) {
        return make_unexpected(made.error());
    }
    handle = *made;
    held = desc.size;
    return device_.buffer_mapped_pointer(handle) != nullptr
               ? ok()
               : fail(ErrorCode::Internal, "the waters' buffer is not mapped");
}

Status WaterBodies::put_meshes(Vec3 eye) noexcept {
    usize corners = 0;
    usize triangles = 0;
    for (const Drawn& drawn : drawn_) {
        corners += bodies_[drawn.body].corners.size();
        triangles += bodies_[drawn.body].triangles.size();
    }
    if (Status made =
            room(corners_, corner_bytes_, corners * sizeof(Vec3), rhi::BufferUsage::Vertex);
        !made) {
        return made;
    }
    if (Status made =
            room(triangles_, triangle_bytes_, triangles * sizeof(u32), rhi::BufferUsage::Index);
        !made) {
        return made;
    }
    auto* corner = static_cast<Vec3*>(device_.buffer_mapped_pointer(corners_));
    auto* index = static_cast<u32*>(device_.buffer_mapped_pointer(triangles_));
    u32 base = 0;
    u32 first = 0;
    for (Drawn& drawn : drawn_) {
        const WaterBody& body = bodies_[drawn.body];
        for (const Vec3 at : body.corners) {
            *corner++ = at - eye;
        }
        for (const u32 of : body.triangles) {
            *index++ = base + of;
        }
        drawn.first = first;
        drawn.count = static_cast<u32>(body.triangles.size());
        base += static_cast<u32>(body.corners.size());
        first += drawn.count;
    }
    return ok();
}

Status WaterBodies::make_layouts() noexcept {
    using enum rhi::DescriptorKind;
    const rhi::DescriptorKind air[] = {StorageBuffer, StorageBuffer, StorageBuffer};
    const rhi::DescriptorKind surface[] = {SampledTexture, SampledTexture, SampledTexture,
                                           StorageBuffer};
    const rhi::DescriptorKind picture[] = {SampledTexture, SampledTexture};
    if (Status made = make_layout(device_, "waters' air", Span(air), atmosphere_layout_); !made) {
        return made;
    }
    if (Status made = make_layout(device_, "waters' surface", Span(surface), surface_layout_);
        !made) {
        return made;
    }
    if (Status made = make_layout(device_, "waters' pictures", Span(picture), picture_layout_);
        !made) {
        return made;
    }
    const rhi::DescriptorSetLayoutHandle sets[] = {atmosphere_layout_, surface_layout_};
    const rhi::PushConstantRange range{kGraphics, 0, sizeof(WorldPush)};
    rhi::PipelineLayoutDescription desc;
    desc.name = "authored waters";
    desc.set_layouts = {sets, 2};
    desc.push_constants = {&range, 1};
    const auto waters = device_.create_pipeline_layout(desc);
    if (!waters) {
        return make_unexpected(waters.error());
    }
    surface_pipeline_layout_ = *waters;
    desc.name = "authored waters' screen";
    desc.set_layouts = {&picture_layout_, 1};
    desc.push_constants = {};
    const auto screen = device_.create_pipeline_layout(desc);
    if (!screen) {
        return make_unexpected(screen.error());
    }
    screen_pipeline_layout_ = *screen;
    return ok();
}

Status WaterBodies::make_atmosphere() noexcept {
    // An authored world has no cloud shadows and its air is its fog: all off.
    constexpr usize bytes = 5 * sizeof(Vec4);
    u64 held = 0;
    if (Status made = room(neutral_, held, bytes, rhi::BufferUsage::Storage); !made) {
        return made;
    }
    std::memset(device_.buffer_mapped_pointer(neutral_), 0, bytes);
    const auto set = device_.allocate_descriptor_set(atmosphere_layout_, false);
    if (!set) {
        return make_unexpected(set.error());
    }
    atmosphere_ = *set;
    rhi::DescriptorWrite writes[3]{};
    for (u32 index = 0; index < 3; ++index) {
        writes[index].binding = index;
        writes[index].kind = rhi::DescriptorKind::StorageBuffer;
        writes[index].buffer = neutral_;
    }
    return device_.update_descriptor_set(atmosphere_, {writes, 3});
}

Status WaterBodies::make_surface(rhi::GraphicsPipelineHandle& result) noexcept {
    const rhi::VertexBinding stream{0, sizeof(Vec3), rhi::VertexInputRate::PerVertex};
    const rhi::VertexAttribute position{0, 0, rhi::Format::Rgb32Sfloat, 0};
    rhi::ColorAttachmentState colour;
    colour.format = kHdr;
    // Its film thins to nothing at the waterline.
    colour.blend_enable = true;
    colour.source_color = rhi::BlendFactor::SourceAlpha;
    colour.destination_color = rhi::BlendFactor::OneMinusSourceAlpha;
    colour.source_alpha = rhi::BlendFactor::Zero;
    colour.destination_alpha = rhi::BlendFactor::One;
    rhi::GraphicsPipelineDescription desc;
    desc.name = "authored lake";
    desc.layout = surface_pipeline_layout_;
    desc.vertex_bindings = {&stream, 1};
    desc.vertex_attributes = {&position, 1};
    desc.color_attachments = {&colour, 1};
    desc.rasterisation.cull_mode = rhi::CullMode::None;
    desc.depth_stencil.format = rhi::Format::D32Sfloat;
    desc.depth_stencil.depth_test_enable = true;
    desc.depth_stencil.depth_write_enable = true;
    using enum rhi::ShaderStage;
    return make_pipeline(
        device_, desc, code("bodyVertex", Vertex, world::kBodyVertexMsl, world::kBodyVertexSpirv),
        code("lakeFragment", Fragment, world::kLakeFragmentMsl, world::kLakeFragmentSpirv), result);
}

Status WaterBodies::make_screen(Screen pass, rhi::GraphicsPipelineHandle& result) noexcept {
    using enum rhi::ShaderStage;
    const bool copies = pass == Screen::Copy;
    rhi::ColorAttachmentState colour;
    colour.format = copies ? kHdr : kMotion;
    rhi::GraphicsPipelineDescription desc;
    desc.name = copies ? "before the waters" : "waters without a history";
    desc.layout = screen_pipeline_layout_;
    desc.color_attachments = {&colour, 1};
    desc.rasterisation.cull_mode = rhi::CullMode::None;
    if (copies) {
        desc.depth_stencil.format = rhi::Format::D32Sfloat;
        desc.depth_stencil.depth_test_enable = true;
        desc.depth_stencil.depth_write_enable = true;
        desc.depth_stencil.depth_compare = rhi::CompareOp::Always;
    }
    return make_pipeline(
        device_, desc,
        code("screenVertex", Vertex, world::kScreenVertexMsl, world::kScreenVertexSpirv),
        copies ? code("copyFragment", Fragment, world::kCopyFragmentMsl, world::kCopyFragmentSpirv)
               : code("unmovedFragment", Fragment, world::kUnmovedFragmentMsl,
                      world::kUnmovedFragmentSpirv),
        result);
}

Status WaterBodies::make() noexcept {
    if (made_) {
        return ok();
    }
    if (Status made = make_layouts(); !made) {
        return made;
    }
    if (Status made = make_atmosphere(); !made) {
        return made;
    }
    if (Status made = make_surface(lake_pipeline_); !made) {
        return made;
    }
    if (Status made = make_screen(Screen::Copy, copy_pipeline_); !made) {
        return made;
    }
    if (Status made = make_screen(Screen::Unmoved, unmoved_pipeline_); !made) {
        return made;
    }
    u64 held = 0;
    if (Status made =
            room(parameters_, held, kMostBodies * sizeof(WaterParams), rhi::BufferUsage::Storage);
        !made) {
        return made;
    }
    made_ = true;
    return ok();
}

void WaterBodies::attach(assembly::FrameSinks& sinks) noexcept {
    ocean_ = sinks.water;
    fog_ = kInvalidResource;
    sinks.water = {&declare, this};
}

Status WaterBodies::prepare(const pipeline::FrameUpload& data, const ReflectedSky& sky,
                            Span<const render::LightDescription> lights,
                            cy::world::WorldVec3d camera) noexcept {
    recorded = ok();
    world::WaterView view;
    view.centre = camera;
    view.width = width_;
    view.height = height_;
    view.seconds = data.globals.time_seconds;
    view.water_time = static_cast<f64>(view.seconds);
    f32* rows[] = {push_.row0, push_.row1, push_.row2, push_.row3};
    for (usize i = 0; i < 4; ++i) {
        for (usize j = 0; j < 4; ++j) {
            rows[i][j] = view.world_to_clip.at(i, j) = data.view.relative_to_clip[(i * 4) + j];
        }
    }
    light_water(push_, data, lights);
    auto* mapped = static_cast<u8*>(device_.buffer_mapped_pointer(parameters_));
    for (usize index = 0; index < drawn_.size(); ++index) {
        const WaterBody& body = bodies_[drawn_[index].body];
        auto params = body_parameters(body, change_.to(), view);
        if (!params) {
            return make_unexpected(params.error());
        }
        if (change_.changing()) {
            const auto leaving = body_parameters(body, change_.from(), view);
            if (!leaving) {
                return make_unexpected(leaving.error());
            }
            *params = mix_seas(*leaving, *params, change_.share());
        }
        put(params->sky_horizon, sky.horizon * (1.0F / kSceneUnits), 1.0F);
        put(params->sky_zenith, sky.zenith * (1.0F / kSceneUnits), 0.0F);
        put(params->sky_ground, sky.ground * (1.0F / kSceneUnits), 0.0F);
        params->optical_detail[3] = fog_ != kInvalidResource ? 1.0F : 0.0F;
        std::memcpy(mapped + (index * sizeof(WaterParams)), &*params, sizeof(WaterParams));
    }
    return ok();
}

PassId WaterBodies::declare(RenderGraph& graph, const ScreenSpaceStageInputs& inputs,
                            void* user) noexcept {
    auto& self = *static_cast<WaterBodies*>(user);
    PassId first = kInvalidPass;
    if (self.ocean_.declare != nullptr) {
        first = self.ocean_.declare(graph, inputs, self.ocean_.user);
        if (first == kInvalidPass) {
            return first;
        }
    }
    self.colour_ = inputs.target;
    self.depth_ = inputs.depth;
    self.velocity_ = inputs.velocity;
    TextureRequest request;
    request.name = "the frame before its waters";
    request.format = kHdr;
    request.width = self.width_;
    request.height = self.height_;
    self.behind_ = graph.create_texture(request);
    request.name = "the depth before its waters";
    request.format = rhi::Format::D32Sfloat;
    self.behind_depth_ = graph.create_texture(request);

    using enum rhi::Access;
    constexpr auto graphics = rhi::QueueKind::Graphics;
    auto copied = graph.add_pass("before the waters", graphics);
    copied.read(inputs.target, FragmentSampledRead)
        .read(inputs.depth, FragmentSampledRead)
        .write(self.behind_, ColorAttachmentWrite)
        .write(self.behind_depth_, DepthStencilAttachmentWrite)
        .record(&copy, user);
    auto waters = graph.add_pass("authored waters", graphics);
    waters.read(self.behind_, FragmentSampledRead)
        .read(self.behind_depth_, FragmentSampledRead)
        .use(inputs.target, ColorAttachmentReadWrite)
        .write(inputs.depth, DepthStencilAttachmentWrite)
        .record(&draw, user);
    if (self.fog_ != kInvalidResource) {
        waters.read(self.fog_, FragmentSampledRead);
    }
    // Nothing follows a ripple: averaged over frames it would blur, as the ocean's would.
    if (inputs.velocity != kInvalidResource) {
        graph.add_pass("waters without a history", graphics)
            .read(self.behind_depth_, FragmentSampledRead)
            .read(inputs.depth, FragmentSampledRead)
            .use(inputs.velocity, ColorAttachmentReadWrite)
            .record(&unmoved, user);
    }
    return first != kInvalidPass ? first : copied.id();
}

void WaterBodies::begin(const PassContext& context, ResourceId colour, ResourceId depth,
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

Expected<rhi::DescriptorSetHandle, Error> WaterBodies::pictures(const PassContext& context,
                                                                ResourceId first,
                                                                ResourceId second) const noexcept {
    auto set = device_.allocate_descriptor_set(picture_layout_, true);
    if (!set) {
        return set;
    }
    const rhi::DescriptorWrite writes[] = {read_texture(0, context.executor->view(first)),
                                           read_texture(1, context.executor->view(second))};
    if (Status written = device_.update_descriptor_set(*set, {writes, 2}); !written) {
        return make_unexpected(written.error());
    }
    return set;
}

Expected<rhi::DescriptorSetHandle, Error> WaterBodies::surface_set(
    const PassContext& context) const noexcept {
    auto set = device_.allocate_descriptor_set(surface_layout_, true);
    if (!set) {
        return set;
    }
    rhi::DescriptorWrite writes[4] = {
        read_texture(0, context.executor->view(behind_)),
        read_texture(1, context.executor->view(behind_depth_)),
        // Something has to be bound, and is not read, where there is no fog.
        read_texture(2, context.executor->view(fog_ != kInvalidResource ? fog_ : behind_)),
        {},
    };
    writes[3].binding = 3;
    writes[3].kind = rhi::DescriptorKind::StorageBuffer;
    writes[3].buffer = parameters_;
    if (Status written = device_.update_descriptor_set(*set, {writes, 4}); !written) {
        return make_unexpected(written.error());
    }
    return set;
}

void WaterBodies::copy(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<WaterBodies*>(user);
    const auto set = self.pictures(context, self.colour_, self.depth_);
    if (!set) {
        self.recorded = make_unexpected(set.error());
        return;
    }
    self.begin(context, self.behind_, self.behind_depth_, rhi::LoadOp::Clear);
    auto& cmd = *context.commands;
    cmd.bind_graphics_pipeline(self.copy_pipeline_);
    cmd.bind_descriptor_sets(self.screen_pipeline_layout_, 0, {&*set, 1});
    cmd.draw(3, 1, 0, 0);
    cmd.end_rendering();
}

void WaterBodies::draw(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<WaterBodies*>(user);
    if (!self.recorded) {
        return;
    }
    const auto set = self.surface_set(context);
    if (!set) {
        self.recorded = make_unexpected(set.error());
        return;
    }
    self.begin(context, self.colour_, self.depth_, rhi::LoadOp::Load);
    auto& cmd = *context.commands;
    const rhi::DescriptorSetHandle sets[] = {self.atmosphere_, *set};
    const u64 offset = 0;
    cmd.bind_graphics_pipeline(self.lake_pipeline_);
    cmd.bind_descriptor_sets(self.surface_pipeline_layout_, 0, {sets, 2});
    cmd.bind_vertex_buffers(0, {&self.corners_, 1}, {&offset, 1});
    cmd.bind_index_buffer(self.triangles_, 0, true);
    WorldPush push = self.push_;
    for (usize index = 0; index < self.drawn_.size(); ++index) {
        push.eye[3] = static_cast<f32>(index);
        cmd.push_constants(self.surface_pipeline_layout_, kGraphics, 0,
                           {reinterpret_cast<const u8*>(&push), sizeof(push)});
        cmd.draw_indexed(self.drawn_[index].count, 1, self.drawn_[index].first, 0, 0);
    }
    cmd.end_rendering();
}

void WaterBodies::unmoved(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<WaterBodies*>(user);
    if (!self.recorded) {
        return;
    }
    const auto set = self.pictures(context, self.behind_depth_, self.depth_);
    if (!set) {
        self.recorded = make_unexpected(set.error());
        return;
    }
    self.begin(context, self.velocity_, kInvalidResource, rhi::LoadOp::Load);
    auto& cmd = *context.commands;
    cmd.bind_graphics_pipeline(self.unmoved_pipeline_);
    cmd.bind_descriptor_sets(self.screen_pipeline_layout_, 0, {&*set, 1});
    cmd.draw(3, 1, 0, 0);
    cmd.end_rendering();
}

}  // namespace cy::sample::editor_window
