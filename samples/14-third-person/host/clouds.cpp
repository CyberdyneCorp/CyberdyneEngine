// SPDX-License-Identifier: MIT
// The hillside's sky and clouds. See clouds.h.

#include "clouds.h"

#include <cy/core/math/vec.h>

#include <cmath>

#include "shaders/sky_fragment_msl.h"
#include "shaders/sky_fragment_spirv.h"
#include "shaders/sky_vertex_msl.h"
#include "shaders/sky_vertex_spirv.h"

namespace sample::tps {
namespace {

using cy::f32;
using cy::Span;
using cy::Status;
using cy::u32;
using cy::u8;
using cy::Vec3;
namespace rendering = cy::rendering;
namespace rhi = cy::rhi;
namespace sky = cy::rendering::sky;
using namespace cy::sample::hillside;  // NOLINT(google-build-using-namespace) — the shaders.

/// A fair day's cumulus, blown slowly east. The seed is the sky the demo's pictures show.
constexpr cy::u64 kSeed = 14;
constexpr sky::CloudRenderTier kTier = sky::CloudRenderTier::Balanced;
/// The finest volume under the balanced march: a valley's walls leave only the low clouds in view,
/// which are ten kilometres off, and the balanced volume's cells are 340 m wide there — boxes.
[[nodiscard]] sky::CloudDensityDescription cloud_volume() noexcept {
    sky::CloudDensityDescription volume =
        sky::cloud_render_profile(sky::CloudRenderTier::Cinematic).volume;
    volume.near_radius = 13'000.0F;
    return volume;
}
/// The disc a little larger than the sun's half degree: at the frame's resolution the true one is
/// four pixels wide.
constexpr f32 kDiscRadians = 0.012F;

void put(f32 (&out)[4], Vec3 value, f32 w) noexcept {
    out[0] = value.x;
    out[1] = value.y;
    out[2] = value.z;
    out[3] = w;
}

}  // namespace

CloudSky::~CloudSky() {
    density_.destroy();
    if (device_ == nullptr) {
        return;
    }
    if (!pipeline_.is_null()) {
        device_->destroy_graphics_pipeline(pipeline_);
    }
    if (!layout_.is_null()) {
        device_->destroy_pipeline_layout(layout_);
    }
    if (!set_layout_.is_null()) {
        device_->destroy_descriptor_set_layout(set_layout_);
    }
    if (!vertex_.is_null()) {
        device_->destroy_shader_module(vertex_);
    }
    if (!fragment_.is_null()) {
        device_->destroy_shader_module(fragment_);
    }
}

Status CloudSky::create_shaders() noexcept {
    const bool metal = device_->capabilities().native_shader_format() == rhi::ShaderFormat::Msl;
    const auto make = [&](rhi::ShaderStage stage, const char* entry, Span<const u32> spirv,
                          Span<const u8> msl, rhi::ShaderModuleHandle& out) -> Status {
        rhi::ShaderModuleDescription description;
        description.name = entry;
        description.stage = stage;
        description.entry_point = metal ? entry : "main";
        if (metal) {
            description.native_format = rhi::ShaderFormat::Msl;
            description.native = msl;
        } else {
            description.spirv = spirv;
        }
        cy::Expected<rhi::ShaderModuleHandle, cy::Error> made =
            device_->create_shader_module(description);
        if (!made) {
            return cy::make_unexpected(made.error());
        }
        out = *made;
        return cy::ok();
    };
    const auto text = [](const auto& source) {
        return Span<const u8>(reinterpret_cast<const u8*>(source), sizeof(source) - 1U);
    };
    if (Status made =
            make(rhi::ShaderStage::Vertex, "hillsideSkyVertex",
                 Span<const u32>(kHillsideSkyVertexSpirv), text(kHillsideSkyVertexMsl), vertex_);
        !made) {
        return made;
    }
    return make(rhi::ShaderStage::Fragment, "hillsideSkyFragment",
                Span<const u32>(kHillsideSkyFragmentSpirv), text(kHillsideSkyFragmentMsl),
                fragment_);
}

Status CloudSky::create_layout() noexcept {
    rhi::DescriptorBinding volume;
    volume.binding = 0;
    volume.kind = rhi::DescriptorKind::StorageBuffer;
    volume.count = 1;
    volume.stages = rhi::ShaderStage::Fragment;
    rhi::DescriptorSetLayoutDescription set;
    set.name = "hillside cloud volume";
    set.bindings = Span<const rhi::DescriptorBinding>(&volume, 1);
    cy::Expected<rhi::DescriptorSetLayoutHandle, cy::Error> set_layout =
        device_->create_descriptor_set_layout(set);
    if (!set_layout) {
        return cy::make_unexpected(set_layout.error());
    }
    set_layout_ = *set_layout;
    const rhi::PushConstantRange range{rhi::ShaderStage::Fragment, 0, sizeof(Push)};
    rhi::PipelineLayoutDescription description;
    description.name = "hillside sky layout";
    description.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&set_layout_, 1);
    description.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
    cy::Expected<rhi::PipelineLayoutHandle, cy::Error> layout =
        device_->create_pipeline_layout(description);
    if (!layout) {
        return cy::make_unexpected(layout.error());
    }
    layout_ = *layout;

    cy::Expected<rhi::DescriptorSetHandle, cy::Error> bound =
        device_->allocate_descriptor_set(set_layout_, false);
    if (!bound) {
        return cy::make_unexpected(bound.error());
    }
    set_ = *bound;
    rhi::DescriptorWrite write;
    write.binding = 0;
    write.kind = rhi::DescriptorKind::StorageBuffer;
    write.buffer = density_.volume();
    return device_->update_descriptor_set(set_, Span<const rhi::DescriptorWrite>(&write, 1));
}

Status CloudSky::create_pipeline(rhi::Format color) noexcept {
    rhi::ColorAttachmentState attachment;
    attachment.format = color;
    rhi::GraphicsPipelineDescription draw;
    draw.name = "hillside sky";
    draw.layout = layout_;
    draw.vertex_shader = vertex_;
    draw.fragment_shader = fragment_;
    draw.color_attachments = Span<const rhi::ColorAttachmentState>(&attachment, 1);
    draw.rasterisation.cull_mode = rhi::CullMode::None;
    draw.depth_stencil.format = rhi::Format::D32Sfloat;
    draw.depth_stencil.depth_test_enable = true;
    draw.depth_stencil.depth_write_enable = false;
    draw.depth_stencil.depth_compare = rhi::CompareOp::Equal;
    cy::Expected<rhi::GraphicsPipelineHandle, cy::Error> made =
        device_->create_graphics_pipeline(draw);
    if (!made) {
        return cy::make_unexpected(made.error());
    }
    pipeline_ = *made;
    return cy::ok();
}

Status CloudSky::create(rhi::Device& device, rhi::Format color) noexcept {
    device_ = &device;
    const sky::CloudCoverRecipe recipe = sky::cloud_cover_recipe(sky::CloudCoverPreset::Few);
    if (Status configured = map_.configure(40, 1000.0F); !configured) {
        return configured;
    }
    if (Status generated = map_.generate(kSeed, recipe.map_coverage, recipe.storminess);
        !generated) {
        return generated;
    }
    field_.map = &map_;
    field_.layers = recipe.layers;
    field_.seed = kSeed;
    if (Status made = density_.create(device, cloud_volume()); !made) {
        return made;
    }
    if (Status made = create_shaders(); !made) {
        return made;
    }
    if (Status made = create_layout(); !made) {
        return made;
    }
    return create_pipeline(color);
}

Status CloudSky::declare(rendering::RenderGraph& graph,
                         const rendering::assembly::FrameAssembly& frame, const SkyView& view,
                         rendering::assembly::FrameSinks& sinks) noexcept {
    sky::CloudDensityFrame density;
    density.field = &field_;
    density.eye = view.eye;
    density.time_seconds = view.seconds;
    density.quality.octaves = 3;
    if (Status prepared = density_.prepare(density); !prepared) {
        return prepared;
    }
    const rendering::ResourceId volume = density_.declare(graph);
    if (volume == rendering::kInvalidResource) {
        return cy::fail(cy::ErrorCode::InvalidArgument, "the graph refused the cloud volume");
    }
    const Vec3 right = cy::normalize(cy::cross(view.forward, Vec3{0.0F, 1.0F, 0.0F}));
    const Vec3 up = cy::cross(right, view.forward);
    const f32 half_height = std::tan(view.fov_y * 0.5F);
    put(push_.forward, view.forward,
        static_cast<f32>(sky::cloud_render_profile(kTier).max_view_steps));
    put(push_.right, right * (half_height * view.aspect), 0.0F);
    put(push_.up, up * half_height, 0.0F);
    put(push_.to_sun, view.to_sun, std::cos(kDiscRadians));
    put(push_.eye, view.eye, 0.0F);
    frame_ = &frame;
    read_ = rendering::FrameResourceRead{volume, rhi::Access::FragmentStorageRead};
    auto& pass = sinks.passes[static_cast<cy::usize>(rendering::FramePassKind::Sky)];
    pass = rendering::FramePassCallback{&CloudSky::record, this, {}};
    pass.reads = Span<const rendering::FrameResourceRead>(&read_, 1);
    return cy::ok();
}

void CloudSky::record(const rendering::PassContext& context, void* user) noexcept {
    const auto& self = *static_cast<const CloudSky*>(user);
    const auto& resources = self.frame_->resources();
    const u32 width = self.frame_->render_width();
    const u32 height = self.frame_->render_height();
    rhi::RenderAttachment color;
    color.view = context.executor->view(resources.color);
    color.load = rhi::LoadOp::Load;
    color.store = rhi::StoreOp::Store;
    rhi::RenderingInfo target;
    target.render_area = {0, 0, width, height};
    target.color_attachments = Span<const rhi::RenderAttachment>(&color, 1);
    target.depth_attachment.view = context.executor->view(resources.depth);
    target.depth_attachment.load = rhi::LoadOp::Load;
    target.depth_attachment.store = rhi::StoreOp::Store;
    rhi::CommandBuffer& commands = *context.commands;
    commands.begin_rendering(target);
    commands.set_viewport(
        {0.0F, 0.0F, static_cast<f32>(width), static_cast<f32>(height), 0.0F, 1.0F});
    commands.set_scissor(target.render_area);
    commands.bind_graphics_pipeline(self.pipeline_);
    commands.bind_descriptor_sets(self.layout_, 0,
                                  Span<const rhi::DescriptorSetHandle>(&self.set_, 1));
    commands.push_constants(self.layout_, rhi::ShaderStage::Fragment, 0,
                            Span<const u8>(reinterpret_cast<const u8*>(&self.push_), sizeof(Push)));
    commands.draw(3, 1, 0, 0);
    commands.end_rendering();
}

}  // namespace sample::tps
