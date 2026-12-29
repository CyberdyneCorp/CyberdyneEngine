// SPDX-License-Identifier: MIT
#include <cy/rendering/fog/fog_pass.h>

#include <cy/backends/rhi/validation.h>
#include <cy/rendering/graph/executor.h>

#include <cstring>

#include "fog_msl.h"
#include "fog_spirv.h"

namespace cy::rendering::fog {
namespace {

using rhi::Access;
using rhi::QueueKind;

constexpr u32 kGroupSize = 8;
/// fog_march.slang's set, in the `ParameterBlock`'s field order — which is also the
/// argument-buffer id Metal assigns: the shadow map and the constants, then the texture, or the
/// table and the atmosphere's table, and last the lamps' four.
constexpr u32 kTextureTargets = 3;
constexpr u32 kTableTargets = 4;
constexpr u32 kLampBindings = 4;
/// And, for the march with a history, last frame's mean and probe and this one's.
constexpr u32 kHistoryBindings = 4;
constexpr u32 kMaxBindings = kTableTargets + kLampBindings + kHistoryBindings;
/// The stand-in for a lamp buffer: a record's length, the longest element of the three.
constexpr u64 kNoLampBytes = sizeof(GpuLight);
constexpr u64 kConstantBytes = sizeof(FogConstants);
/// The block and, after it, room for the largest indirect grid.
constexpr u64 kWordsBytes = kConstantBytes + (static_cast<u64>(kFogIndirectWords) * sizeof(Vec4));

[[nodiscard]] u32 groups(u32 extent) noexcept {
    return (extent + kGroupSize - 1U) / kGroupSize;
}

[[nodiscard]] rhi::DescriptorWrite buffer_write(u32 binding, rhi::BufferHandle buffer) noexcept {
    rhi::DescriptorWrite write;
    write.binding = binding;
    write.kind = rhi::DescriptorKind::StorageBuffer;
    write.buffer = buffer;
    return write;
}

[[nodiscard]] rhi::DescriptorWrite texture_write(u32 binding, rhi::DescriptorKind kind,
                                                 rhi::TextureViewHandle view) noexcept {
    rhi::DescriptorWrite write;
    write.binding = binding;
    write.kind = kind;
    write.texture_view = view;
    write.use = kind == rhi::DescriptorKind::StorageTexture ? rhi::ImageUse::Storage
                                                            : rhi::ImageUse::SampledRead;
    return write;
}

constexpr const char* kHistoryNames[] = {"volumetric fog mean", "volumetric fog probe"};

[[nodiscard]] TextureRequest history_request(const FroxelVolume& volume, u32 image) noexcept {
    TextureRequest request;
    request.name = kHistoryNames[image];
    request.format = rhi::Format::Rgba16Sfloat;
    request.width = volume.width;
    request.height = volume.height * volume.depth;
    request.extra_usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::Storage;
    return request;
}

/// Whether two views put every froxel in the same place.
[[nodiscard]] bool same_view(const FogView& a, const FogView& b) noexcept {
    return a.eye == b.eye && a.forward == b.forward && a.right == b.right && a.up == b.up &&
           a.tan_half_fov_x == b.tan_half_fov_x && a.tan_half_fov_y == b.tan_half_fov_y &&
           a.world_offset == b.world_offset;
}

}  // namespace

FogPass::~FogPass() {
    destroy();
}

bool FogPass::supported(const rhi::Device& device) noexcept {
    const rhi::ShaderFormat format = device.capabilities().native_shader_format();
    return device.capabilities().has(rhi::Capability::ComputeShaders) &&
           (format == rhi::ShaderFormat::Spirv || format == rhi::ShaderFormat::Msl);
}

Status FogPass::create(Allocator& allocator, rhi::Device& device,
                       const FogPassDescription& desc) noexcept {
    if (device_ != nullptr) {
        return fail(ErrorCode::InvalidArgument, "the volumetric fog pass is already created");
    }
    if (!supported(device)) {
        return fail(ErrorCode::Unsupported,
                    "volumetric fog is a compute dispatch and this device has no compute stage or "
                    "no shader format this module ships (SPIR-V or MSL)");
    }
    // The same refusals the constants make, made once here so a pass that exists can be framed.
    if (Expected<FogConstants, Error> probe =
            pack_fog_constants(desc.settings, FogView{}, FogLight{}, FogShadow{}, FogMedium{});
        !probe.has_value()) {
        return make_unexpected(probe.error());
    }
    if (desc.temporal != nullptr && desc.target != FogTarget::Texture) {
        return fail(ErrorCode::InvalidArgument,
                    "volumetric fog: only the texture target builds on the frames before it");
    }
    allocator_ = &allocator;
    device_ = &device;
    desc_ = desc;
    if (Status created = create_pipeline(); !created) {
        destroy();
        return created;
    }
    if (Status created = create_resources(); !created) {
        destroy();
        return created;
    }
    if (Status created = create_history(); !created) {
        destroy();
        return created;
    }
    timer_.create(device, "volumetric fog timestamps", 2, device.frames_in_flight() - 1U);
    return ok();
}

Expected<rhi::ShaderModuleHandle, Error> FogPass::create_shader(const char* name,
                                                                Span<const u32> spirv,
                                                                Span<const char> msl) noexcept {
    rhi::ShaderModuleBundle bundle;
    bundle.spirv = {spirv.data(), spirv.size()};
    // Without the terminator.
    bundle.msl = {reinterpret_cast<const u8*>(msl.data()), msl.size() - 1U};
    bundle.msl_entry_point = "cyVolumetricFog";
    bundle.spirv_entry_point = "main";
    rhi::ValidationMessage message;
    auto module = rhi::select_shader_module(bundle, device_->capabilities().native_shader_format(),
                                            name, rhi::ShaderStage::Compute, message);
    if (!module.has_value()) {
        return make_unexpected(module.error());
    }
    return device_->create_shader_module(*module);
}

Status FogPass::create_shaders(const char* name) noexcept {
    struct Compiled {
        Span<const u32> spirv;
        Span<const char> msl;
    };
    Compiled marches[kMarches] = {{kVolumetricFogSpirv, kVolumetricFogMsl}};
    u32 count = 1;
    if (desc_.target == FogTarget::AerialTable) {
        marches[0] = {kVolumetricFogTableSpirv, kVolumetricFogTableMsl};
    } else if (desc_.temporal != nullptr) {
        marches[0] = {kVolumetricFogHistorySpirv, kVolumetricFogHistoryMsl};
        marches[kMoving] = {kVolumetricFogMovingSpirv, kVolumetricFogMovingMsl};
        count = kMarches;
    }
    for (u32 index = 0; index < count; ++index) {
        auto made = create_shader(name, marches[index].spirv, marches[index].msl);
        if (!made.has_value()) {
            return make_unexpected(made.error());
        }
        shaders_[index] = *made;
    }
    return ok();
}

Status FogPass::create_pipeline() noexcept {
    const bool table = desc_.target == FogTarget::AerialTable;
    const char* name = table ? "volumetric fog table" : "volumetric fog";
    if (Status made = create_shaders(name); !made) {
        return made;
    }

    const u32 lamps = table ? kTableTargets : kTextureTargets;
    const u32 history = lamps + kLampBindings;
    const u32 count = history + (desc_.temporal != nullptr ? kHistoryBindings : 0U);
    rhi::DescriptorBinding bindings[kMaxBindings] = {};
    for (u32 index = 0; index < count; ++index) {
        bindings[index].binding = index;
        bindings[index].kind = index == 0U || index == lamps ? rhi::DescriptorKind::SampledTexture
                                                             : rhi::DescriptorKind::StorageBuffer;
        if (!table && index == 2U) {
            bindings[index].kind = rhi::DescriptorKind::StorageTexture;
        }
        if (index >= history) {
            bindings[index].kind = index < history + kHistoryImages
                                       ? rhi::DescriptorKind::SampledTexture
                                       : rhi::DescriptorKind::StorageTexture;
        }
        bindings[index].count = 1;
        bindings[index].stages = rhi::ShaderStage::Compute;
    }
    rhi::DescriptorSetLayoutDescription set_layout;
    set_layout.name = name;
    set_layout.bindings = Span<const rhi::DescriptorBinding>(bindings, count);
    Expected<rhi::DescriptorSetLayoutHandle, Error> layout =
        device_->create_descriptor_set_layout(set_layout);
    if (!layout.has_value()) {
        return make_unexpected(layout.error());
    }
    set_layout_ = *layout;

    rhi::PipelineLayoutDescription pipeline_layout;
    pipeline_layout.name = name;
    pipeline_layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&set_layout_, 1);
    Expected<rhi::PipelineLayoutHandle, Error> made =
        device_->create_pipeline_layout(pipeline_layout);
    if (!made.has_value()) {
        return make_unexpected(made.error());
    }
    pipeline_layout_ = *made;

    rhi::ComputePipelineDescription pipeline;
    pipeline.name = name;
    pipeline.layout = pipeline_layout_;
    pipeline.workgroup_size[0] = kGroupSize;
    pipeline.workgroup_size[1] = kGroupSize;
    for (u32 index = 0; index < kMarches && !shaders_[index].is_null(); ++index) {
        pipeline.shader = shaders_[index];
        Expected<rhi::ComputePipelineHandle, Error> created =
            device_->create_compute_pipeline(pipeline);
        if (!created.has_value()) {
            return make_unexpected(created.error());
        }
        pipelines_[index] = *created;
    }
    return ok();
}

Status FogPass::create_resources() noexcept {
    if (desc_.target == FogTarget::AerialTable) {
        rhi::BufferDescription table;
        table.name = "volumetric fog table";
        table.size = fog_table_words(desc_.settings.volume) * sizeof(Vec4);
        table.usage = rhi::BufferUsage::Storage | rhi::BufferUsage::TransferSource;
        table.memory = rhi::MemoryUse::DeviceLocal;
        Expected<rhi::BufferHandle, Error> buffer = device_->create_buffer(table);
        if (!buffer.has_value()) {
            return make_unexpected(buffer.error());
        }
        table_ = *buffer;
        // The atmosphere a frame without one binds: a header with `enabled` zero, written once.
        rhi::BufferDescription no_air;
        no_air.name = "volumetric fog no atmosphere";
        no_air.size = sky::kAerialPerspectiveHeaderWords * sizeof(Vec4);
        no_air.usage = rhi::BufferUsage::Storage;
        no_air.memory = rhi::MemoryUse::Upload;
        Expected<rhi::BufferHandle, Error> header = device_->create_buffer(no_air);
        if (!header.has_value()) {
            return make_unexpected(header.error());
        }
        no_air_ = *header;
        void* mapped = device_->buffer_mapped_pointer(no_air_);
        if (mapped == nullptr) {
            return fail(ErrorCode::Internal, "volumetric fog: an upload buffer is not mapped");
        }
        std::memset(mapped, 0, static_cast<usize>(no_air.size));
    } else {
        const FogTextureExtent size = extent();
        rhi::TextureDescription target;
        target.name = "volumetric fog";
        target.format = target_format();
        target.extent = rhi::Extent3D{size.width, size.height, 1};
        target.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::Storage |
                       rhi::TextureUsage::TransferSource;
        Expected<rhi::TextureHandle, Error> texture = device_->create_texture(target);
        if (!texture.has_value()) {
            return make_unexpected(texture.error());
        }
        target_ = *texture;
        rhi::TextureViewDescription view;
        view.name = "volumetric fog";
        view.texture = target_;
        Expected<rhi::TextureViewHandle, Error> made = device_->create_texture_view(view);
        if (!made.has_value()) {
            return make_unexpected(made.error());
        }
        target_view_ = *made;
    }

    rhi::TextureDescription placeholder;
    placeholder.name = "volumetric fog no shadow";
    placeholder.format = rhi::Format::R32Sfloat;
    placeholder.extent = rhi::Extent3D{1, 1, 1};
    placeholder.usage = rhi::TextureUsage::Sampled;
    Expected<rhi::TextureHandle, Error> stand_in = device_->create_texture(placeholder);
    if (!stand_in.has_value()) {
        return make_unexpected(stand_in.error());
    }
    placeholder_ = *stand_in;
    rhi::BufferDescription no_lamps;
    no_lamps.name = "volumetric fog no lamps";
    no_lamps.size = kNoLampBytes;
    no_lamps.usage = rhi::BufferUsage::Storage;
    no_lamps.memory = rhi::MemoryUse::Upload;
    Expected<rhi::BufferHandle, Error> lampless = device_->create_buffer(no_lamps);
    if (!lampless.has_value()) {
        return make_unexpected(lampless.error());
    }
    no_lamps_ = *lampless;

    const u32 slots = device_->frames_in_flight() < rhi::kMaxFramesInFlight
                          ? device_->frames_in_flight()
                          : rhi::kMaxFramesInFlight;
    for (u32 slot = 0; slot < slots; ++slot) {
        rhi::BufferDescription words;
        words.name = "volumetric fog constants";
        words.size = kWordsBytes;
        words.usage = rhi::BufferUsage::Storage;
        words.memory = rhi::MemoryUse::Upload;
        Expected<rhi::BufferHandle, Error> buffer = device_->create_buffer(words);
        if (!buffer.has_value()) {
            return make_unexpected(buffer.error());
        }
        words_[slot] = *buffer;
    }

    if (!desc_.readback) {
        return ok();
    }
    rhi::BufferDescription host;
    host.size = static_cast<u64>(readback_count()) * sizeof(Vec4);
    host.usage = rhi::BufferUsage::TransferDestination;
    host.memory = rhi::MemoryUse::Readback;
    host.name = "volumetric fog readback";
    Expected<rhi::BufferHandle, Error> buffer = device_->create_buffer(host);
    if (!buffer.has_value()) {
        return make_unexpected(buffer.error());
    }
    readback_ = *buffer;
    return ok();
}

Status FogPass::create_history() noexcept {
    if (desc_.temporal == nullptr) {
        return ok();
    }
    const FroxelVolume& volume = desc_.settings.volume;
    for (u32 image = 0; image < kHistoryImages; ++image) {
        const TextureRequest request = history_request(volume, image);
        HistoryDeclaration declaration;
        declaration.format = HistoryFormat::Rgba16F;
        declaration.fixed_width = request.width;
        declaration.fixed_height = request.height;
        // Of the medium and its light, whose changes `frame_history` and the march look for.
        declaration.of_the_world = true;
        Expected<HistoryId, Error> declared =
            desc_.temporal->declare_history(desc_.consumer, declaration);
        if (!declared.has_value()) {
            return make_unexpected(declared.error());
        }
        histories_[image] = *declared;
        rhi::TextureDescription description;
        description.name = request.name;
        description.format = request.format;
        description.extent = rhi::Extent3D{request.width, request.height, 1};
        description.usage = request.extra_usage;
        for (auto& frame : history_images_) {
            Expected<rhi::TextureHandle, Error> texture = device_->create_texture(description);
            if (!texture.has_value()) {
                return make_unexpected(texture.error());
            }
            frame[image] = *texture;
        }
    }
    return ok();
}

void FogPass::destroy_history() noexcept {
    for (HistoryId& history : histories_) {
        if (history.valid()) {
            desc_.temporal->release_history(history);
        }
        history = HistoryId{};
    }
    for (u32 frame = 0; frame < 2U; ++frame) {
        for (rhi::TextureHandle& image : history_images_[frame]) {
            if (!image.is_null()) {
                device_->destroy_texture(image);
            }
            image = {};
        }
        history_uses_[frame] = rhi::ImageUse::Undefined;
    }
    last_view_ = FogHistoryView{};
    lamp_memory_.forget();
    volume_memory_.forget();
    last_ = 0;
    averaged_ = 0;
    history_kept_ = false;
}

void FogPass::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    timer_.destroy();
    destroy_history();
    if (!target_view_.is_null()) {
        device_->destroy_texture_view(target_view_);
    }
    for (rhi::TextureHandle* texture : {&target_, &placeholder_}) {
        if (!texture->is_null()) {
            device_->destroy_texture(*texture);
        }
        *texture = {};
    }
    for (rhi::BufferHandle& buffer : words_) {
        if (!buffer.is_null()) {
            device_->destroy_buffer(buffer);
        }
        buffer = {};
    }
    for (rhi::BufferHandle* buffer : {&table_, &no_air_, &no_lamps_, &readback_}) {
        if (!buffer->is_null()) {
            device_->destroy_buffer(*buffer);
        }
        *buffer = {};
    }
    for (rhi::ComputePipelineHandle& pipeline : pipelines_) {
        if (!pipeline.is_null()) {
            device_->destroy_compute_pipeline(pipeline);
        }
        pipeline = {};
    }
    if (!pipeline_layout_.is_null()) {
        device_->destroy_pipeline_layout(pipeline_layout_);
    }
    if (!set_layout_.is_null()) {
        device_->destroy_descriptor_set_layout(set_layout_);
    }
    for (rhi::ShaderModuleHandle& shader : shaders_) {
        if (!shader.is_null()) {
            device_->destroy_shader_module(shader);
        }
        shader = {};
    }
    pipeline_layout_ = {};
    set_layout_ = {};
    target_view_ = {};
    imported_ = kInvalidResource;
    framed_ = false;
    device_ = nullptr;
    allocator_ = nullptr;
}

Status FogPass::set_frame(const FogFrame& frame) noexcept {
    if (frame.shadow.enabled && frame.shadow_resource == kInvalidResource) {
        return fail(ErrorCode::InvalidArgument,
                    "volumetric fog: the frame asks for shadowed light and names no shadow map");
    }
    if (frame.air != kInvalidResource && desc_.target != FogTarget::AerialTable) {
        return fail(ErrorCode::InvalidArgument,
                    "volumetric fog: only the atmosphere-table target composites the atmosphere");
    }
    const FogLampBuffers& lists = frame.lamp_buffers;
    if (frame.light.lamps != nullptr &&
        (lists.lights.is_null() || lists.cluster_headers.is_null() ||
         lists.cluster_indices.is_null())) {
        return fail(ErrorCode::InvalidArgument,
                    "volumetric fog: the frame has lamps and does not name their buffers");
    }
    if (frame.light.lamps != nullptr && frame.light.lamps->shadow_count != 0U &&
        frame.lamp_shadows == kInvalidResource) {
        return fail(ErrorCode::InvalidArgument,
                    "volumetric fog: the frame's lamps have shadows and it names no atlas");
    }
    Expected<FogConstants, Error> constants =
        pack_fog_constants(desc_.settings, frame.view, frame.light, frame.shadow, medium_);
    if (!constants.has_value()) {
        return make_unexpected(constants.error());
    }
    indirect_words_.clear();
    if (frame.light.indirect != nullptr) {
        const FogIndirect& grid = *frame.light.indirect;
        const usize points =
            static_cast<usize>(grid.dimensions[0]) * grid.dimensions[1] * grid.dimensions[2];
        if (Status sized = indirect_words_.resize(kFogIndirectHeaderWords + points); !sized) {
            return sized;
        }
        if (Status packed = pack_fog_indirect(grid, indirect_words_.span()); !packed) {
            indirect_words_.clear();
            return packed;
        }
    }
    frame_lamps_.clear();
    if (desc_.temporal != nullptr && frame.light.lamps != nullptr) {
        if (Status kept = frame_lamps_.append(frame.light.lamps->lights); !kept) {
            return kept;
        }
    }
    frame_ = frame;
    frame_.light.indirect = nullptr;
    frame_.light.lamps = nullptr;
    constants_ = *constants;
    // `words[4].w`: whether the table variant reads the atmosphere's table.
    constants_.words[4].w = frame.air != kInvalidResource ? 1.0F : 0.0F;
    framed_ = true;
    return ok();
}

ResourceId FogPass::import_target(RenderGraph& graph) noexcept {
    if (desc_.target == FogTarget::AerialTable) {
        BufferRequest request;
        request.name = "volumetric fog table";
        request.size = fog_table_words(desc_.settings.volume) * sizeof(Vec4);
        request.extra_usage = rhi::BufferUsage::TransferSource;
        imported_ = graph.import_buffer(request, table_);
        return imported_;
    }
    const FogTextureExtent size = extent();
    TextureRequest request;
    request.name = "volumetric fog";
    request.format = target_format();
    request.width = size.width;
    request.height = size.height;
    request.extra_usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::TransferSource;
    // UNDEFINED EVERY FRAME, and it is the truth: the march writes every texel a consumer reads.
    imported_ = graph.import_texture(request, target_, rhi::ImageUse::Undefined);
    return imported_;
}

FrameStageDeclaration FogPass::stage() noexcept {
    return FrameStageDeclaration{&declare_stage, this};
}

PassId FogPass::declare_stage(RenderGraph& graph, const ScreenSpaceStageInputs& inputs,
                              void* user) noexcept {
    return static_cast<FogPass*>(user)->declare(graph, inputs);
}

PassId FogPass::declare(RenderGraph& graph, const ScreenSpaceStageInputs& inputs) noexcept {
    // Each refusal is a frame that would otherwise sample a volume nothing wrote, or march with the
    // constants of a frame that is not this one.
    if (device_ == nullptr || !framed_ || inputs.target == kInvalidResource ||
        inputs.target != imported_) {
        return kInvalidPass;
    }
    ResourceId shadow = frame_.shadow_resource;
    ResourceId lamp_shadows = frame_.lamp_shadows;
    if (!frame_.shadow.enabled || lamp_shadows == kInvalidResource) {
        TextureRequest request;
        request.name = "volumetric fog no shadow";
        request.format = rhi::Format::R32Sfloat;
        request.width = 1;
        request.height = 1;
        const ResourceId none =
            graph.import_texture(request, placeholder_, rhi::ImageUse::Undefined);
        shadow = frame_.shadow.enabled ? shadow : none;
        lamp_shadows = lamp_shadows == kInvalidResource ? none : lamp_shadows;
    }
    const bool table = desc_.target == FogTarget::AerialTable;
    march_ =
        March{this, shadow, inputs.target, table ? frame_.air : kInvalidResource, lamp_shadows};
    PassBuilder builder =
        graph.add_pass(table ? "volumetric fog table" : "volumetric fog", QueueKind::Graphics);
    builder.read(shadow, Access::ComputeSampledRead);
    if (lamp_shadows != shadow) {
        builder.read(lamp_shadows, Access::ComputeSampledRead);
    }
    if (march_.air != kInvalidResource) {
        builder.read(march_.air, Access::ComputeStorageRead);
    }
    if (desc_.temporal != nullptr) {
        declare_history(graph, builder);
    }
    builder.write(inputs.target, Access::ComputeStorageWrite).record(&record_march, &march_);
    const PassId first = builder.id();
    if (desc_.readback) {
        copy_ = Readback{this, inputs.target};
        BufferRequest request;
        request.name = "volumetric fog readback";
        request.size = static_cast<u64>(readback_count()) * sizeof(Vec4);
        request.extra_usage = rhi::BufferUsage::TransferDestination;
        const ResourceId destination = graph.import_buffer(request, readback_);
        graph.add_pass("volumetric fog readback", QueueKind::Graphics)
            .read(inputs.target, Access::TransferRead)
            .write(destination, Access::TransferWrite)
            .record(&record_readback, &copy_);
        // The host boundary as a declared read, so the graph derives the transfer-to-host barrier.
        graph.add_pass("volumetric fog host", QueueKind::Graphics)
            .read(destination, Access::HostRead)
            .side_effect();
    }
    return first;
}

void FogPass::declare_history(RenderGraph& graph, PassBuilder& builder) noexcept {
    const u32 next = last_ ^ 1U;
    for (u32 image = 0; image < kHistoryImages; ++image) {
        const TextureRequest request = history_request(desc_.settings.volume, image);
        march_.last[image] =
            graph.import_texture(request, history_images_[last_][image], history_uses_[last_]);
        // Undefined, and it is the truth: the march writes every froxel of it.
        march_.next[image] =
            graph.import_texture(request, history_images_[next][image], rhi::ImageUse::Undefined);
        builder.read(march_.last[image], Access::ComputeSampledRead);
        builder.write(march_.next[image], Access::ComputeStorageWrite);
    }
}

void FogPass::frame_history() noexcept {
    if (desc_.temporal == nullptr) {
        return;
    }
    // Asked when the frame records, which is after the framework has seen this frame's view. A
    // history the last frame did not write is of another moment, and is no history.
    const TemporalFramework& temporal = *desc_.temporal;
    const HistoryResource* history = temporal.history(histories_[0]);
    history_kept_ = history != nullptr && history->valid &&
                    history->produced_with.frame + 1U == temporal.frame();
    const FroxelVolume& volume = desc_.settings.volume;
    FogLampChange changes[kMaxFogLampChanges];
    const Expected<u32, Error> changed = lamp_memory_.take(
        frame_lamps_.span(), frame_.view.world_offset, Span<FogLampChange>(changes));
    // More of them than the block names, or no room to remember them in, is all of the volume.
    u32 count = changed.has_value() ? *changed : kMaxFogLampChanges + 1U;
    const u32 named = math::min(count, kMaxFogLampChanges);
    count += volume_memory_.take(
        medium_, frame_.view.world_offset,
        Span<FogLampChange>(changes + named, static_cast<usize>(kMaxFogLampChanges - named)));
    const FogSurroundings now{frame_.light.to_sun,           frame_.light.sun_illuminance,
                              frame_.light.ambient_radiance, frame_.shadow.enabled,
                              !indirect_words_.empty(),      medium_.height};
    last_view_.frames = fog_surroundings_frames(fog_surroundings_change(surroundings_, now));
    surroundings_ = now;
    history_kept_ = history_kept_ && count <= kMaxFogLampChanges && last_view_.frames > 0.0F;
    last_view_.kept = history_kept_;
    last_view_.still = history_kept_ && same_view(last_view_.view, frame_.view) &&
                       last_view_.near_plane == volume.near_plane &&
                       last_view_.far_plane == volume.far_plane;
    averaged_ = history_kept_ ? averaged_ + 1U : 0U;
    pack_fog_history(last_view_, frame_.view, volume_jitter(averaged_),
                     Span<const FogLampChange>(changes, history_kept_ ? count : 0U), constants_);
}

void FogPass::history_written() noexcept {
    if (desc_.temporal == nullptr) {
        return;
    }
    for (const HistoryId history : histories_) {
        desc_.temporal->mark_history_written(history);
    }
    const FroxelVolume& volume = desc_.settings.volume;
    last_view_.view = frame_.view;
    last_view_.near_plane = volume.near_plane;
    last_view_.far_plane = volume.far_plane;
    last_ ^= 1U;
    history_uses_[last_] = rhi::ImageUse::Storage;
}

void FogPass::record_march(const PassContext& context, void* user) noexcept {
    const auto* march = static_cast<const March*>(user);
    FogPass& self = *march->self;
    // The graph has made last frame's images readable, whether or not the march gets to read them.
    self.history_uses_[self.last_] = rhi::ImageUse::SampledRead;
    // THE CONSTANTS ARE WRITTEN WHEN THE FRAME RECORDS, into the block of the frame slot being
    // recorded: `begin_frame` has already waited for the frame that last used it.
    const u32 slot = self.device_->frame_slot() % rhi::kMaxFramesInFlight;
    const rhi::BufferHandle words = self.words_[slot];
    void* mapped = words.is_null() ? nullptr : self.device_->buffer_mapped_pointer(words);
    if (mapped == nullptr) {
        return;
    }
    self.frame_history();
    std::memcpy(mapped, self.constants_.words, kConstantBytes);
    if (!self.indirect_words_.empty()) {
        std::memcpy(static_cast<u8*>(mapped) + kConstantBytes, self.indirect_words_.data(),
                    self.indirect_words_.size() * sizeof(Vec4));
    }

    Expected<rhi::DescriptorSetHandle, Error> set =
        self.device_->allocate_descriptor_set(self.set_layout_, true);
    if (!set.has_value()) {
        return;
    }
    const bool table = self.desc_.target == FogTarget::AerialTable;
    rhi::DescriptorWrite writes[kMaxBindings] = {};
    writes[0] = texture_write(0, rhi::DescriptorKind::SampledTexture,
                              context.executor->view(march->shadow));
    writes[1] = buffer_write(1, words);
    writes[1].buffer_range = kWordsBytes;
    if (table) {
        writes[2] = buffer_write(2, context.executor->buffer(march->output));
        writes[3] =
            buffer_write(3, march->air != kInvalidResource ? context.executor->buffer(march->air)
                                                           : self.no_air_);
    } else {
        writes[2] = texture_write(2, rhi::DescriptorKind::StorageTexture,
                                  context.executor->view(march->output));
    }
    const u32 lamps = table ? kTableTargets : kTextureTargets;
    u32 count = lamps + kLampBindings;
    writes[lamps] = texture_write(lamps, rhi::DescriptorKind::SampledTexture,
                                  context.executor->view(march->lamp_shadows));
    const rhi::BufferHandle lamp_buffers[] = {self.frame_.lamp_buffers.lights,
                                              self.frame_.lamp_buffers.cluster_headers,
                                              self.frame_.lamp_buffers.cluster_indices};
    for (u32 index = 0; index < 3U; ++index) {
        const rhi::BufferHandle buffer = lamp_buffers[index];
        writes[lamps + 1U + index] =
            buffer_write(lamps + 1U + index, buffer.is_null() ? self.no_lamps_ : buffer);
    }
    if (self.desc_.temporal != nullptr) {
        for (const ResourceId last : march->last) {
            writes[count] = texture_write(count, rhi::DescriptorKind::SampledTexture,
                                          context.executor->view(last));
            ++count;
        }
        for (const ResourceId next : march->next) {
            writes[count] = texture_write(count, rhi::DescriptorKind::StorageTexture,
                                          context.executor->view(next));
            ++count;
        }
    }
    if (Status written = self.device_->update_descriptor_set(
            *set, Span<const rhi::DescriptorWrite>(writes, count));
        !written) {
        return;
    }
    const FroxelVolume& volume = self.desc_.settings.volume;
    const bool timed = self.timer_.created();
    if (timed) {
        self.timer_.advance();
        self.timer_.reset(*context.commands);
        self.timer_.stamp(*context.commands, 0);
    }
    context.commands->bind_compute_pipeline(
        self.pipelines_[self.desc_.temporal != nullptr && !self.last_view_.still ? kMoving : 0U]);
    context.commands->bind_descriptor_sets(self.pipeline_layout_, 0,
                                           Span<const rhi::DescriptorSetHandle>(&*set, 1));
    context.commands->dispatch(groups(volume.width), groups(volume.height), 1);
    self.history_written();
    if (timed) {
        self.timer_.stamp(*context.commands, 1);
        self.timer_.complete();
    }
}

void FogPass::record_readback(const PassContext& context, void* user) noexcept {
    const auto* copy = static_cast<const Readback*>(user);
    const FogPass& self = *copy->self;
    if (self.desc_.target == FogTarget::AerialTable) {
        rhi::BufferCopy region;
        region.size = static_cast<u64>(self.readback_count()) * sizeof(Vec4);
        context.commands->copy_buffer(context.executor->buffer(copy->source), self.readback_,
                                      Span<const rhi::BufferCopy>(&region, 1));
        return;
    }
    const FogTextureExtent size = self.extent();
    rhi::BufferTextureCopy region;
    region.texture_extent = rhi::Extent3D{size.width, size.height, 1};
    context.commands->copy_texture_to_buffer(context.executor->texture(copy->source),
                                             self.readback_,
                                             Span<const rhi::BufferTextureCopy>(&region, 1));
}

f64 FogPass::device_ms() const noexcept {
    u64 stamps[2] = {};
    const bool timed = timer_.read(Span<u64>(stamps)) && stamps[1] >= stamps[0];
    return timed ? static_cast<f64>(stamps[1] - stamps[0]) / 1.0e6 : 0.0;
}

usize FogPass::readback_count() const noexcept {
    if (desc_.target == FogTarget::AerialTable) {
        return static_cast<usize>(fog_table_words(desc_.settings.volume));
    }
    const FogTextureExtent size = extent();
    return static_cast<usize>(size.width) * size.height;
}

Status FogPass::read_back(Span<Vec4> out) const noexcept {
    if (device_ == nullptr || readback_.is_null()) {
        return fail(ErrorCode::Unavailable,
                    "volumetric fog: created without `readback`, so there is nothing to read");
    }
    if (out.size() != readback_count()) {
        return fail(ErrorCode::InvalidArgument,
                    "volumetric fog: the readback span is not the volume's size");
    }
    const void* texels = device_->buffer_mapped_pointer(readback_);
    if (texels == nullptr) {
        return fail(ErrorCode::Internal, "volumetric fog: the readback buffer is not mapped");
    }
    std::memcpy(out.data(), texels, out.size() * sizeof(Vec4));
    return ok();
}

}  // namespace cy::rendering::fog
