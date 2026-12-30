// SPDX-License-Identifier: MIT
#include "ocean_preview.h"

#include "../../10-world/shaders/water_scene_msl.h"
#include "../../10-world/shaders/water_scene_spirv.h"

#include <cy/backends/rhi/pipeline.h>

#include <algorithm>
#include <cstring>

namespace cy::sample::editor_window {
namespace {
using namespace rendering;
using namespace world;

constexpr rhi::Format kHdr = rhi::Format::Rgba16Sfloat;
/// The depth prepass's motion vectors.
constexpr rhi::Format kMotion = rhi::Format::Rg16Sfloat;
constexpr auto kGraphics = rhi::ShaderStage::Vertex | rhi::ShaderStage::Fragment;
constexpr f32 kSceneUnits = 65536.0F;  // AuthoredFrame resolves at -16 stops.

template <usize N, usize M>
Expected<rhi::ShaderModuleHandle, Error> module(rhi::Device& device, rhi::ShaderStage stage,
                                                const char* name, const char (&metal)[N],
                                                const u32 (&spirv)[M]) noexcept {
    rhi::ShaderModuleDescription desc;
    desc.name = name;
    desc.stage = stage;
    if (device.capabilities().native_shader_format() == rhi::ShaderFormat::Msl) {
        desc.native_format = rhi::ShaderFormat::Msl;
        desc.native = {reinterpret_cast<const u8*>(metal), N - 1};
        desc.entry_point = name;
    } else {
        desc.spirv = {spirv, M};
        desc.entry_point = "main";
    }
    return device.create_shader_module(desc);
}

template <class T>
void push(rhi::CommandBuffer& cmd, rhi::PipelineLayoutHandle layout, const T& data) noexcept {
    cmd.push_constants(layout, kGraphics, 0, {reinterpret_cast<const u8*>(&data), sizeof(T)});
}

void copy_rows(const Mat4& matrix, Vec4 (&rows)[4]) noexcept {
    for (usize i = 0; i < 4; ++i) {
        rows[i] = matrix.row(i);
    }
}

Vec4 rgba(Vec3 value) noexcept {
    return {value.x, value.y, value.z, 1.0F};
}

}  // namespace

OceanPreview::OceanPreview(Allocator& allocator, rhi::Device& device) noexcept
    : device_(device), ocean_(allocator) {}

OceanPreview::~OceanPreview() {
    surface_.destroy(device_);
    for (auto pipeline : {background_, snapshot_, reflection_, motion_pipeline_}) {
        if (!pipeline.is_null()) {
            device_.destroy_graphics_pipeline(pipeline);
        }
    }
    if (!layout_.is_null()) {
        device_.destroy_pipeline_layout(layout_);
    }
    for (auto set : {atmosphere_layout_, scene_layout_}) {
        if (!set.is_null()) {
            device_.destroy_descriptor_set_layout(set);
        }
    }
    for (auto handle : {neutral_, vertices_, colours_, triangles_}) {
        if (!handle.is_null()) {
            device_.destroy_buffer(handle);
        }
    }
}

Status OceanPreview::buffer(rhi::BufferHandle& handle, u64 bytes, rhi::BufferUsage usage) noexcept {
    if (!handle.is_null()) {
        return ok();
    }
    rhi::BufferDescription desc;
    desc.name = "editor ocean";
    desc.size = bytes;
    desc.usage = usage;
    desc.memory = rhi::MemoryUse::Upload;
    auto made = device_.create_buffer(desc);
    if (!made) {
        return make_unexpected(made.error());
    }
    handle = *made;
    if (device_.buffer_mapped_pointer(handle) == nullptr) {
        return fail(ErrorCode::Internal, "editor ocean upload is not mapped");
    }
    return ok();
}

Status OceanPreview::setup_atmosphere() noexcept {
    // The editor has no world cloud-shadow field or aerial volume. Bind their disabled
    // headers explicitly. The reflection uses the editor's own sky table.
    rhi::DescriptorBinding bindings[3]{};
    for (u32 i = 0; i < 3; ++i) {
        bindings[i].binding = i;
        bindings[i].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[i].count = 1;
        bindings[i].stages = rhi::ShaderStage::Fragment;
    }
    rhi::DescriptorSetLayoutDescription desc;
    desc.name = "ocean atmosphere";
    desc.bindings = {bindings, 3};
    auto layout = device_.create_descriptor_set_layout(desc);
    if (!layout) {
        return make_unexpected(layout.error());
    }
    atmosphere_layout_ = *layout;
    auto set = device_.allocate_descriptor_set(*layout, false);
    if (!set) {
        return make_unexpected(set.error());
    }
    atmosphere_ = *set;
    constexpr usize bytes = 5 * sizeof(Vec4);
    if (auto status = buffer(neutral_, bytes, rhi::BufferUsage::Storage); !status) {
        return status;
    }
    std::memset(device_.buffer_mapped_pointer(neutral_), 0, bytes);
    rhi::DescriptorWrite writes[3]{};
    for (u32 i = 0; i < 3; ++i) {
        writes[i].binding = i;
        writes[i].kind = rhi::DescriptorKind::StorageBuffer;
        writes[i].buffer = neutral_;
    }
    return device_.update_descriptor_set(atmosphere_, {writes, 3});
}

Status OceanPreview::make_pipeline(Picture picture, rhi::GraphicsPipelineHandle& result) noexcept {
    const bool snapshot_pass = picture == Picture::Snapshot;
    const bool mirror = picture == Picture::Mirror;
    constexpr auto vs = rhi::ShaderStage::Vertex;
    constexpr auto fs = rhi::ShaderStage::Fragment;
    auto vertex =
        !mirror ? module(device_, vs, "snapshotVertex", kSnapshotVertexMsl, kSnapshotVertexSpirv)
                : module(device_, vs, "mirrorVertex", kMirrorVertexMsl, kMirrorVertexSpirv);
    if (!vertex) {
        return make_unexpected(vertex.error());
    }
    auto fragment = [&] {
        if (picture == Picture::Sky) {
            return module(device_, fs, "oceanSkyFragment", kOceanSkyFragmentMsl,
                          kOceanSkyFragmentSpirv);
        }
        if (picture == Picture::Motion) {
            return module(device_, fs, "oceanMotionFragment", kOceanMotionFragmentMsl,
                          kOceanMotionFragmentSpirv);
        }
        if (snapshot_pass) {
            return module(device_, fs, "snapshotFragment", kSnapshotFragmentMsl,
                          kSnapshotFragmentSpirv);
        }
        return module(device_, fs, "mirrorFragment", kMirrorFragmentMsl, kMirrorFragmentSpirv);
    }();
    if (!fragment) {
        device_.destroy_shader_module(*vertex);
        return make_unexpected(fragment.error());
    }
    rhi::GraphicsPipelineDescription desc;
    desc.name = "ocean scene";
    desc.layout = layout_;
    desc.vertex_shader = *vertex;
    desc.fragment_shader = *fragment;
    desc.rasterisation.cull_mode = rhi::CullMode::None;
    if (picture != Picture::Motion) {
        desc.depth_stencil.format = rhi::Format::D32Sfloat;
        desc.depth_stencil.depth_test_enable = true;
        desc.depth_stencil.depth_write_enable = picture != Picture::Sky;
    }
    if (picture == Picture::Sky) {
        desc.depth_stencil.depth_compare = rhi::CompareOp::Equal;
    }
    rhi::ColorAttachmentState colours[2]{};
    colours[0].format = colours[1].format = picture == Picture::Motion ? kMotion : kHdr;
    desc.color_attachments = {colours, snapshot_pass ? 2U : 1U};
    const rhi::VertexBinding stream{0, sizeof(Vec3), rhi::VertexInputRate::PerVertex};
    const rhi::VertexAttribute attribute{0, 0, rhi::Format::Rgb32Sfloat, 0};
    if (mirror) {
        desc.vertex_bindings = {&stream, 1};
        desc.vertex_attributes = {&attribute, 1};
    }
    auto pipeline = device_.create_graphics_pipeline(desc);
    device_.destroy_shader_module(*fragment);
    device_.destroy_shader_module(*vertex);
    if (!pipeline) {
        return make_unexpected(pipeline.error());
    }
    result = *pipeline;
    return ok();
}

Status OceanPreview::setup_pictures() noexcept {
    rhi::DescriptorBinding bindings[2]{};
    for (u32 i = 0; i < 2; ++i) {
        bindings[i].binding = i;
        bindings[i].kind = rhi::DescriptorKind::SampledTexture;
        bindings[i].count = 1;
        bindings[i].stages = rhi::ShaderStage::Fragment;
    }
    rhi::DescriptorSetLayoutDescription desc;
    desc.name = "pre-water scene";
    desc.bindings = {bindings, 2};
    auto scene = device_.create_descriptor_set_layout(desc);
    if (!scene) {
        return make_unexpected(scene.error());
    }
    scene_layout_ = *scene;
    const rhi::PushConstantRange range{kGraphics, 0, sizeof(ScenePush)};
    rhi::PipelineLayoutDescription pipeline;
    pipeline.name = "ocean scene pictures";
    pipeline.set_layouts = {&scene_layout_, 1};
    pipeline.push_constants = {&range, 1};
    auto layout = device_.create_pipeline_layout(pipeline);
    if (!layout) {
        return make_unexpected(layout.error());
    }
    layout_ = *layout;
    if (auto status = make_pipeline(Picture::Snapshot, snapshot_); !status) {
        return status;
    }
    if (auto status = make_pipeline(Picture::Mirror, reflection_); !status) {
        return status;
    }
    if (auto status = make_pipeline(Picture::Motion, motion_pipeline_); !status) {
        return status;
    }
    return make_pipeline(Picture::Sky, background_);
}

Status OceanPreview::initialize(const assembly::AssemblyDescription& desc) noexcept {
    // The scene's extent, which an upscaled frame gives apart from its own.
    width_ = desc.render_width == 0U ? desc.width : desc.render_width;
    height_ = desc.render_height == 0U ? desc.height : desc.render_height;
    if (auto status = setup_atmosphere(); !status) {
        return status;
    }
    if (auto status = setup_pictures(); !status) {
        return status;
    }
    return surface_.create(device_, atmosphere_layout_, kHdr, width_, height_);
}

Status OceanPreview::prepare_mesh(const water::DisplacementModel& model,
                                  const WaterView& view) noexcept {
    // Fixed topology, so the three mapped buffers can be reused after each viewport fence.
    water::OceanSurfaceParams patch;
    patch.rings = 7;
    patch.ring_quads = 32;
    patch.near_cell_metres = 1.5F;
    patch.stitch_ring_edges = true;
    patch.visual_cross_swell = actor.visual_ripples;
    patch.visual_cross_swell_heading_degrees = actor.params.wind_direction_degrees;
    if (auto status = ocean_.configure(patch); !status) {
        return status;
    }
    if (auto status = ocean_.build(model, view.centre, view.water_time); !status) {
        return status;
    }
    const auto count = ocean_.vertex_count();
    const auto bytes = ocean_.indices().size() * sizeof(u32);
    if (auto status = buffer(vertices_, count * sizeof(WaterVertex), rhi::BufferUsage::Vertex);
        !status) {
        return status;
    }
    if (auto status = buffer(colours_, count * sizeof(Vec3), rhi::BufferUsage::Vertex); !status) {
        return status;
    }
    if (auto status = buffer(triangles_, bytes, rhi::BufferUsage::Index); !status) {
        return status;
    }
    auto* vertices = static_cast<WaterVertex*>(device_.buffer_mapped_pointer(vertices_));
    auto* colours = static_cast<Vec3*>(device_.buffer_mapped_pointer(colours_));
    const auto origin = ocean_.origin();
    const Vec3 offset{static_cast<f32>(origin.x - view.centre.x), view.level,
                      static_cast<f32>(origin.z - view.centre.z)};
    for (usize i = 0; i < count; ++i) {
        vertices[i] = {ocean_.positions()[i] + offset, ocean_.normals()[i]};
        const f32 breaking =
            ocean_.breaking().empty() ? 0.0F : std::clamp(ocean_.breaking()[i], 0.0F, 1.0F);
        colours[i] = {0.02F + (0.83F * breaking), 0, 0};
    }
    std::memcpy(device_.buffer_mapped_pointer(triangles_), ocean_.indices().data(), bytes);
    return ok();
}

void OceanPreview::lighting(const pipeline::FrameUpload& data,
                            Span<const render::LightDescription> lights) noexcept {
    push_.ambient[3] = kSceneUnits;
    push_.sun[3] = 24.0F;
    for (usize i = 0; i < 3; ++i) {
        push_.ambient[i] = data.view.ambient_and_occlusion[i] / kSceneUnits;
        push_.sun[i] = 0.0F;
    }
    for (const auto& light : lights) {
        if (light.kind != render::LightKind::Directional) {
            continue;
        }
        const Mat4 matrix = light.transform.to_matrix();
        for (usize i = 0; i < 3; ++i) {
            push_.light[i] = -matrix.at(i, 2);
            push_.sun[i] = light.color[i] * light.intensity / kSceneUnits;
        }
        break;
    }
}

Status OceanPreview::prepare(const pipeline::FrameUpload& data, const sky::SkyViewTable& sky,
                             Span<const render::LightDescription> lights,
                             cy::world::WorldVec3d camera) noexcept {
    recorded = ok();
    auto set = device_.allocate_descriptor_set(scene_layout_, true);
    if (!set) {
        return make_unexpected(set.error());
    }
    scene_ = *set;
    auto depths = device_.allocate_descriptor_set(scene_layout_, true);
    if (!depths) {
        return make_unexpected(depths.error());
    }
    depths_ = *depths;
    WaterView view;
    view.centre = camera;
    view.level = static_cast<f32>(actor.params.sea_level - camera.y);
    view.width = width_;
    view.height = height_;
    view.seconds = data.globals.time_seconds;
    view.water_time = static_cast<f64>(view.seconds);
    // All three pictures share the exact jittered transform uploaded for the prepass.
    f32* rows[] = {push_.row0, push_.row1, push_.row2, push_.row3};
    for (usize i = 0; i < 4; ++i) {
        for (usize j = 0; j < 4; ++j) {
            rows[i][j] = view.world_to_clip.at(i, j) = data.view.relative_to_clip[(i * 4) + j];
        }
    }
    auto model = water::build_ocean_model(actor.params, 0x10'0D'5E'ED'C0DEULL);
    if (!model) {
        return make_unexpected(model.error());
    }
    if (auto status = prepare_mesh(*model, view); !status) {
        return status;
    }
    view.mesh_near_cell_metres = ocean_.params().near_cell_metres;
    view.mesh_ring_quads = ocean_.params().ring_quads;
    auto params =
        ocean_parameters(actor.material, view, &*model, actor.params, actor.visual_ripples, true);
    if (!params) {
        return make_unexpected(params.error());
    }
    // Unlike the world sample's fixed centre, the preview rebases at each eye.
    // Restore scene coordinates for the shared detailed foam field.
    params->optical_detail[1] = static_cast<f32>(camera.x);
    params->optical_detail[2] = static_cast<f32>(camera.z);
    auto inverse = cy::inverse(view.world_to_clip);
    if (!inverse) {
        return make_unexpected(inverse.error());
    }
    copy_rows(*inverse, sky_.rows);
    const auto forward = view.world_to_clip.row(3);
    const Vec3 horizon{forward.x, 0.04F, forward.z};
    sky_.horizon = rgba(sky.sample(normalize(horizon)));
    sky_.zenith = rgba(sky.sample({0, 1, 0}));
    Vec4 mirrored[4];
    mirrored_rows(view.world_to_clip, view.level, mirrored);
    for (usize i = 0; i < 4; ++i) {
        for (usize j = 0; j < 4; ++j) {
            mirrored_.at(i, j) = mirrored[i][j];
        }
    }
    lighting(data, lights);
    return surface_.upload(device_, *params);
}

void OceanPreview::attach(assembly::FrameSinks& sinks) noexcept {
    sinks.water = {&declare, this};
    // A CloudVolume or other authored sky always takes priority.
    auto& sky = sinks.passes[static_cast<usize>(FramePassKind::Sky)];
    if (sky.record == nullptr) {
        sky = FramePassCallback{&background, this};
    }
}

void OceanPreview::background(const PassContext& context, void* user) noexcept {
    const auto& self = *static_cast<OceanPreview*>(user);
    self.begin(context, self.colour_, self.depth_, false, false);
    auto& cmd = *context.commands;
    cmd.bind_graphics_pipeline(self.background_);
    push(cmd, self.layout_, self.sky_);
    cmd.draw(3, 1, 0, 0);
    cmd.end_rendering();
}

PassId OceanPreview::declare(RenderGraph& graph, const ScreenSpaceStageInputs& inputs,
                             void* user) noexcept {
    auto& self = *static_cast<OceanPreview*>(user);
    self.colour_ = inputs.target;
    self.depth_ = inputs.depth;
    self.velocity_ = inputs.velocity;
    self.targets_ = self.surface_.import(graph);
    const auto& t = self.targets_;
    using enum rhi::Access;
    constexpr auto graphics = rhi::QueueKind::Graphics;
    auto copy = graph.add_pass("ocean pre-water colour and depth", graphics);
    copy.read(inputs.target, FragmentSampledRead)
        .read(inputs.depth, FragmentSampledRead)
        .write(t.refraction, ColorAttachmentWrite)
        .write(t.refraction_depth, DepthStencilAttachmentWrite)
        .write(t.reflection, ColorAttachmentWrite)
        .record(&snapshot, user);
    graph.add_pass("ocean planar reflection", graphics)
        .use(t.reflection, ColorAttachmentReadWrite)
        .write(t.reflection_depth, DepthStencilAttachmentWrite)
        .record(&reflect, user);
    graph.add_pass("authored ocean", graphics)
        .read(t.refraction, FragmentSampledRead)
        .read(t.refraction_depth, FragmentSampledRead)
        .read(t.reflection, FragmentSampledRead)
        .use(inputs.target, ColorAttachmentReadWrite)
        .write(inputs.depth, DepthStencilAttachmentWrite)
        .record(&draw, user);
    // Waves run through each other, and no motion vector follows them: averaged over frames, foam
    // and ripples blur. The prepass left the motion of what is under the water, or none.
    if (inputs.velocity != kInvalidResource) {
        graph.add_pass("ocean motion", graphics)
            .read(t.refraction_depth, FragmentSampledRead)
            .read(inputs.depth, FragmentSampledRead)
            .use(inputs.velocity, ColorAttachmentReadWrite)
            .record(&motion, user);
    }
    return copy.id();
}

void OceanPreview::begin(const PassContext& context, ResourceId colour, ResourceId depth,
                         bool snapshot_pass, bool clear_depth) const noexcept {
    rhi::RenderAttachment attachments[2]{};
    attachments[0].view = context.executor->view(colour);
    attachments[0].load = snapshot_pass ? rhi::LoadOp::Clear : rhi::LoadOp::Load;
    attachments[0].store = rhi::StoreOp::Store;
    if (snapshot_pass) {
        attachments[1] = attachments[0];
        attachments[1].view = context.executor->view(targets_.reflection);
    }
    rhi::RenderingInfo info;
    info.render_area = {0, 0, width_, height_};
    info.color_attachments = {attachments, snapshot_pass ? 2U : 1U};
    info.depth_attachment.view = context.executor->view(depth);
    info.depth_attachment.load = clear_depth ? rhi::LoadOp::Clear : rhi::LoadOp::Load;
    info.depth_attachment.store = rhi::StoreOp::Store;
    info.depth_attachment.clear = rhi::reversed_z_depth_clear();
    context.commands->begin_rendering(info);
    context.commands->set_scissor(info.render_area);
    context.commands->set_viewport(
        {0, 0, static_cast<f32>(width_), static_cast<f32>(height_), 0, 1});
}

Status OceanPreview::bind_pictures(const PassContext& context, rhi::DescriptorSetHandle set,
                                   ResourceId first, ResourceId second) const noexcept {
    rhi::DescriptorWrite writes[2]{};
    for (u32 i = 0; i < 2; ++i) {
        writes[i].binding = i;
        writes[i].kind = rhi::DescriptorKind::SampledTexture;
        writes[i].texture_view = context.executor->view(i == 0 ? first : second);
        writes[i].use = rhi::ImageUse::SampledRead;
    }
    return device_.update_descriptor_set(set, {writes, 2});
}

void OceanPreview::snapshot(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<OceanPreview*>(user);
    self.recorded = self.bind_pictures(context, self.scene_, self.colour_, self.depth_);
    if (!self.recorded) {
        return;
    }
    self.begin(context, self.targets_.refraction, self.targets_.refraction_depth, true, true);
    auto& cmd = *context.commands;
    cmd.bind_graphics_pipeline(self.snapshot_);
    cmd.bind_descriptor_sets(self.layout_, 0, {&self.scene_, 1});
    push(cmd, self.layout_, self.sky_);
    cmd.draw(3, 1, 0, 0);
    cmd.end_rendering();
}

void OceanPreview::reflect(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<OceanPreview*>(user);
    if (!self.recorded) {
        return;
    }
    self.begin(context, self.targets_.reflection, self.targets_.reflection_depth, false, true);
    auto& cmd = *context.commands;
    cmd.bind_graphics_pipeline(self.reflection_);
    if (!self.sections.empty()) {
        const u64 offset = 0;
        cmd.bind_vertex_buffers(0, {&self.positions, 1}, {&offset, 1});
        cmd.bind_index_buffer(self.indices, 0, true);
    }
    for (const auto& section : self.sections) {
        ScenePush data{};
        copy_rows(self.mirrored_ * section.transform, data.rows);
        for (usize i = 0; i < 3; ++i) {
            data.horizon[i] = section.albedo[i] * self.push_.ambient[i] * kSceneUnits;
        }
        push(cmd, self.layout_, data);
        cmd.draw_indexed(section.count, 1, section.first, section.offset, 0);
    }
    cmd.end_rendering();
}

void OceanPreview::draw(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<OceanPreview*>(user);
    if (!self.recorded) {
        return;
    }
    self.recorded = self.surface_.bind(self.device_, *context.executor, self.targets_);
    if (!self.recorded) {
        return;
    }
    self.begin(context, self.colour_, self.depth_, false, false);
    auto& cmd = *context.commands;
    self.surface_.bind_pipeline(cmd, self.atmosphere_);
    const rhi::BufferHandle streams[] = {self.vertices_, self.colours_};
    const u64 offsets[] = {0, 0};
    cmd.bind_vertex_buffers(0, {streams, 2}, {offsets, 2});
    cmd.bind_index_buffer(self.triangles_, 0, true);
    push(cmd, self.surface_.layout(), self.push_);
    cmd.draw_indexed(static_cast<u32>(self.ocean_.indices().size()), 1, 0, 0, 0);
    cmd.end_rendering();
}

void OceanPreview::motion(const PassContext& context, void* user) noexcept {
    auto& self = *static_cast<OceanPreview*>(user);
    if (!self.recorded) {
        return;
    }
    self.recorded =
        self.bind_pictures(context, self.depths_, self.targets_.refraction_depth, self.depth_);
    if (!self.recorded) {
        return;
    }
    rhi::RenderAttachment velocity;
    velocity.view = context.executor->view(self.velocity_);
    velocity.load = rhi::LoadOp::Load;
    velocity.store = rhi::StoreOp::Store;
    rhi::RenderingInfo info;
    info.render_area = {0, 0, self.width_, self.height_};
    info.color_attachments = {&velocity, 1};
    auto& cmd = *context.commands;
    cmd.begin_rendering(info);
    cmd.set_scissor(info.render_area);
    cmd.set_viewport({0, 0, static_cast<f32>(self.width_), static_cast<f32>(self.height_), 0, 1});
    cmd.bind_graphics_pipeline(self.motion_pipeline_);
    cmd.bind_descriptor_sets(self.layout_, 0, {&self.depths_, 1});
    cmd.draw(3, 1, 0, 0);
    cmd.end_rendering();
}

}  // namespace cy::sample::editor_window
