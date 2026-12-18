// SPDX-License-Identifier: MIT
#include <cy/rendering/sky_gpu/cloud_density_pass.h>

#include "cloud_density_msl.h"
#include "cloud_density_spirv.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace cy::rendering::sky {
namespace {

constexpr u32 kCloudHeader = 12;
constexpr u32 kCloudLayerStart = 20;
constexpr u32 kCloudLayerWords = 12;
constexpr u32 kCloudWeatherStart =
    kCloudLayerStart + (cy::rendering::sky::kMaxCloudLayers * kCloudLayerWords);

f32 density_lattice_axis(u32 i, const CloudDensityDescription& desc) noexcept {
    const i32 half = static_cast<i32>((desc.width - 1U) / 2U);
    const i32 lattice = static_cast<i32>(i) - half;
    const u32 cells = static_cast<u32>(lattice < 0 ? -lattice : lattice);
    const f32 metres =
        cells <= desc.near_half_cells
            ? static_cast<f32>(cells) * (desc.near_radius / static_cast<f32>(desc.near_half_cells))
            : desc.near_radius +
                  (static_cast<f32>(cells - desc.near_half_cells) *
                   ((desc.far_radius - desc.near_radius) /
                    static_cast<f32>(static_cast<u32>(half) - desc.near_half_cells)));
    return lattice < 0 ? -metres : metres;
}

/// Whether an enabled layer's inputs are finite and keep every lattice and noise coordinate
/// inside the signed range the reference and the kernel share.
bool layer_in_lattice(const CloudLayer& layer, const CloudDensityFrame& frame,
                      f32 far_radius) noexcept {
    const f64 horizontal =
        static_cast<f64>(std::max(std::abs(frame.eye.x), std::abs(frame.eye.z))) +
        static_cast<f64>(far_radius) +
        (static_cast<f64>(std::max(std::abs(layer.wind.x), std::abs(layer.wind.z))) *
         std::abs(frame.time_seconds));
    const f64 altitude =
        static_cast<f64>(std::abs(layer.base_altitude)) + static_cast<f64>(layer.thickness);
    const bool finite = std::isfinite(layer.base_scale) && std::isfinite(layer.detail_scale) &&
                        std::isfinite(layer.coverage) && std::isfinite(layer.type) &&
                        std::isfinite(layer.density) && std::isfinite(layer.erosion) &&
                        std::isfinite(layer.wind.x) && std::isfinite(layer.wind.z);
    return finite && layer.thickness > 0.0F && layer.base_scale >= 1.0F &&
           layer.detail_scale >= 1.0F && layer.density >= 0.0F && horizontal < 10'000'000.0 &&
           altitude < 10'000'000.0;
}

/// One layer's words, read by buildCloudDensity: enable flag, shape, drift and noise scales.
void pack_layer(const CloudLayer& layer, f64 time_seconds, u32* out) noexcept {
    const auto put = [out](u32 i, f32 value) noexcept { out[i] = std::bit_cast<u32>(value); };
    out[0] = layer.enabled ? 1U : 0U;
    put(1, layer.base_altitude);
    put(2, layer.thickness);
    put(3, layer.coverage);
    put(4, layer.density);
    put(5, layer.type);
    put(6, static_cast<f32>(static_cast<f64>(layer.wind.x) * time_seconds));
    put(7, static_cast<f32>(static_cast<f64>(layer.wind.z) * time_seconds));
    put(8, layer.base_scale);
    put(9, layer.detail_scale);
    put(10, layer.erosion);
}

/// A frame the pass can upload: finite camera, time and planet, at most eight octaves and layers.
bool frame_is_valid(const CloudDensityFrame& frame) noexcept {
    const bool finite = std::isfinite(frame.eye.x) && std::isfinite(frame.eye.y) &&
                        std::isfinite(frame.eye.z) && std::isfinite(frame.planet_radius) &&
                        std::isfinite(frame.time_seconds);
    const bool layers = frame.field == nullptr || frame.field->layers.count <= kMaxCloudLayers;
    return finite && frame.planet_radius > 0.0F && frame.quality.octaves <= 8U && layers;
}

/// Keep authored inputs inside the finite signed lattice used by both reference and GPU noise.
/// Reject malformed settings before they can become an out-of-range shader index.
Status validate_field(const CloudField& field, const CloudDensityFrame& frame,
                      f32 far_radius) noexcept {
    if (!std::isfinite(field.coverage_bias)) {
        return fail(ErrorCode::InvalidArgument, "invalid cloud coverage bias");
    }
    for (u32 i = 0; i < field.layers.count; ++i) {
        const CloudLayer& layer = field.layers.layers[i];
        if (layer.enabled && !layer_in_lattice(layer, frame, far_radius)) {
            return fail(ErrorCode::InvalidArgument, "invalid authored cloud layer");
        }
    }
    return ok();
}

/// Everything before the weather cells. The first twelve words are also the output ABI consumed
/// by the marcher; the rest is read only by buildCloudDensity, which writes the whole volume.
void pack_header(u32* words, const CloudDensityDescription& desc, const CloudField& field,
                 const CloudDensityFrame& frame, f32 bottom, f32 top) noexcept {
    const auto put = [words](u32 i, f32 value) noexcept { words[i] = std::bit_cast<u32>(value); };
    words[0] = desc.width;
    words[1] = desc.height;
    words[2] = kCloudHeader;
    put(3, bottom);
    put(4, top);
    put(5, desc.far_radius);
    put(6, frame.eye.y);
    put(7, frame.planet_radius);
    put(8, desc.near_radius);
    words[9] = desc.near_half_cells;
    const f32 spacing = desc.near_radius / static_cast<f32>(desc.near_half_cells);
    const auto anchor = [&desc, spacing](f32 position) noexcept {
        return desc.anchor_to_world ? std::round(position / spacing) * spacing : position;
    };
    const f32 center_x = anchor(frame.eye.x);
    const f32 center_z = anchor(frame.eye.z);
    put(10, center_x - frame.eye.x);
    put(11, center_z - frame.eye.z);
    put(12, center_x);
    put(13, center_z);
    words[14] = static_cast<u32>(field.seed ^ (field.seed >> 32U));
    words[15] = frame.quality.octaves;
    words[16] = field.map->cells_per_edge();
    put(17, field.map->cell_metres());
    put(18, field.coverage_bias);
    words[19] = field.layers.count;
    for (u32 i = 0; i < field.layers.count; ++i) {
        pack_layer(field.layers.layers[i], frame.time_seconds,
                   words + kCloudLayerStart + (static_cast<usize>(i) * kCloudLayerWords));
    }
}

}  // namespace

bool CloudDensityPass::supported(const rhi::Device& device) noexcept {
    const auto& caps = device.capabilities();
    const auto format = caps.native_shader_format();
    return caps.has(rhi::Capability::ComputeShaders) &&
           (caps.backend() == rhi::BackendKind::Metal ||
            caps.backend() == rhi::BackendKind::Vulkan) &&
           (format == rhi::ShaderFormat::Msl || format == rhi::ShaderFormat::Spirv);
}

Status CloudDensityPass::create(rhi::Device& device, const CloudDensityDescription& desc) noexcept {
    if (device_ != nullptr || desc.width < 5U || desc.width > 193U || desc.width % 2U == 0U ||
        desc.height < 2U || desc.height > 96U || desc.near_half_cells == 0U ||
        desc.near_half_cells >= (desc.width - 1U) / 2U || !(desc.near_radius > 0.0F) ||
        !(desc.far_radius > desc.near_radius) || !std::isfinite(desc.far_radius) ||
        desc.weather_edge_capacity == 0U || desc.weather_edge_capacity > 512U) {
        return fail(ErrorCode::InvalidArgument, "invalid cloud density description");
    }
    if (!supported(device)) {
        return fail(ErrorCode::Unsupported, "cloud density requires compute on Metal or Vulkan");
    }
    device_ = &device;
    desc_ = desc;
    if (Status status = create_resources(); !status) {
        destroy();
        return status;
    }
    return ok();
}

void CloudDensityPass::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    if (!pipeline_.is_null()) {
        device_->destroy_compute_pipeline(pipeline_);
    }
    if (!layout_.is_null()) {
        device_->destroy_pipeline_layout(layout_);
    }
    if (!shader_.is_null()) {
        device_->destroy_shader_module(shader_);
    }
    if (!set_layout_.is_null()) {
        device_->destroy_descriptor_set_layout(set_layout_);
    }
    if (!parameters_.is_null()) {
        device_->destroy_buffer(parameters_);
    }
    if (!readback_.is_null()) {
        device_->destroy_buffer(readback_);
    }
    if (!volume_.is_null()) {
        device_->destroy_buffer(volume_);
    }
    pipeline_ = {};
    layout_ = {};
    shader_ = {};
    set_layout_ = {};
    parameters_ = {};
    volume_ = {};
    readback_ = {};
    set_ = {};
    device_ = nullptr;
    prepared_ = false;
    capturing_ = false;
    active_voxels_ = 0;
}

Status CloudDensityPass::create_resources() noexcept {
    rhi::Device& device = *device_;
    rhi::DescriptorBinding bindings[2] = {};
    for (u32 i = 0; i < 2; ++i) {
        bindings[i].binding = i;
        bindings[i].kind = rhi::DescriptorKind::StorageBuffer;
        bindings[i].count = 1;
        bindings[i].stages = rhi::ShaderStage::Compute;
    }
    rhi::DescriptorSetLayoutDescription descriptor_layout;
    descriptor_layout.name = "cloud density descriptors";
    descriptor_layout.bindings = Span<const rhi::DescriptorBinding>(bindings);
    auto desc_layout = device.create_descriptor_set_layout(descriptor_layout);
    if (!desc_layout) {
        return make_unexpected(desc_layout.error());
    }
    set_layout_ = *desc_layout;
    rhi::PipelineLayoutDescription layout;
    layout.name = "cloud density layout";
    layout.set_layouts = Span<const rhi::DescriptorSetLayoutHandle>(&set_layout_, 1);
    auto made_layout = device.create_pipeline_layout(layout);
    if (!made_layout) {
        return make_unexpected(made_layout.error());
    }
    layout_ = *made_layout;

    rhi::ShaderModuleDescription shader;
    shader.name = "cloud density";
    shader.stage = rhi::ShaderStage::Compute;
    if (device.capabilities().native_shader_format() == rhi::ShaderFormat::Msl) {
        shader.entry_point = "buildCloudDensity";
        shader.native = Span<const u8>(reinterpret_cast<const u8*>(kCloudDensityMsl),
                                       sizeof(kCloudDensityMsl) - 1);
        shader.native_format = rhi::ShaderFormat::Msl;
    } else {
        shader.entry_point = "main";
        shader.spirv = Span<const u32>(kCloudDensitySpirv);
    }
    auto module = device.create_shader_module(shader);
    if (!module) {
        return make_unexpected(module.error());
    }
    shader_ = *module;

    rhi::ComputePipelineDescription pipeline;
    pipeline.name = shader.name;
    pipeline.layout = *made_layout;
    pipeline.shader = *module;
    pipeline.workgroup_size[0] = 64;
    auto made_pipeline = device.create_compute_pipeline(pipeline);
    if (!made_pipeline) {
        return make_unexpected(made_pipeline.error());
    }
    pipeline_ = *made_pipeline;

    rhi::BufferDescription buffer;
    buffer.name = "cloud density brick";
    buffer.size = (kCloudHeader + (desc_.width * desc_.height * desc_.width)) * sizeof(u32);
    buffer.usage = rhi::BufferUsage::Storage;
    if (desc_.readback) {
        buffer.usage = buffer.usage | rhi::BufferUsage::TransferSource;
    }
    buffer.memory = rhi::MemoryUse::DeviceLocal;
    auto volume = device.create_buffer(buffer);
    if (!volume) {
        return make_unexpected(volume.error());
    }
    volume_ = *volume;
    if (desc_.readback) {
        rhi::BufferDescription staging;
        staging.name = "cloud density readback";
        staging.size = buffer.size;
        staging.usage = rhi::BufferUsage::TransferDestination;
        staging.memory = rhi::MemoryUse::Readback;
        auto readback = device.create_buffer(staging);
        if (!readback) {
            return make_unexpected(readback.error());
        }
        readback_ = *readback;
    }
    buffer.name = "cloud density parameters";
    buffer.memory = rhi::MemoryUse::Upload;
    buffer.usage = rhi::BufferUsage::Storage;
    buffer.size =
        (kCloudWeatherStart + (desc_.weather_edge_capacity * desc_.weather_edge_capacity)) *
        sizeof(u32);
    auto parameters = device.create_buffer(buffer);
    if (!parameters) {
        return make_unexpected(parameters.error());
    }
    parameters_ = *parameters;

    auto compute_set = device.allocate_descriptor_set(*desc_layout, false);
    if (!compute_set) {
        return make_unexpected(compute_set.error());
    }
    set_ = *compute_set;
    rhi::DescriptorWrite compute_writes[2] = {};
    for (u32 i = 0; i < 2; ++i) {
        compute_writes[i].binding = i;
        compute_writes[i].kind = rhi::DescriptorKind::StorageBuffer;
    }
    compute_writes[0].buffer = *parameters;
    compute_writes[1].buffer = *volume;
    return device.update_descriptor_set(*compute_set,
                                        Span<const rhi::DescriptorWrite>(compute_writes));
}

Status CloudDensityPass::prepare(const CloudDensityFrame& frame) noexcept {
    prepared_ = false;
    capturing_ = false;
    active_voxels_ = 0;
    if (device_ == nullptr || !frame_is_valid(frame)) {
        return fail(ErrorCode::InvalidArgument, "invalid cloud density frame");
    }
    auto* words = static_cast<u32*>(device_->buffer_mapped_pointer(parameters_));
    if (words == nullptr) {
        return fail(ErrorCode::Internal, "cloud density parameters are not mapped");
    }
    std::fill_n(words, kCloudHeader, 0U);
    if (frame.field == nullptr || frame.field->map == nullptr || !frame.field->map->configured()) {
        prepared_ = true;
        return ok();
    }
    CloudField field = *frame.field;
    for (u32 i = frame.quality.max_layers; i < field.layers.count; ++i) {
        field.layers.layers[i].enabled = false;
    }
    if (Status valid = validate_field(field, frame, desc_.far_radius); !valid) {
        return valid;
    }
    const f32 bottom = field.layers.lowest_base();
    const f32 top = field.layers.highest_top();
    if (!(top > bottom)) {
        prepared_ = true;
        return ok();
    }
    const u32 map_edge = field.map->cells_per_edge();
    if (map_edge > desc_.weather_edge_capacity) {
        return fail(ErrorCode::InvalidArgument,
                    "cloud weather map exceeds the pass's upload capacity");
    }
    pack_header(words, desc_, field, frame, bottom, top);
    if (Status packed = field.map->pack_cells(
            Span<u32>(words + kCloudWeatherStart, static_cast<usize>(map_edge) * map_edge));
        !packed) {
        return packed;
    }
    active_voxels_ = desc_.width * desc_.height * desc_.width;
    prepared_ = true;
    return ok();
}

void CloudDensityPass::record(const PassContext& context, void* user) noexcept {
    const auto& self = *static_cast<const CloudDensityPass*>(user);
    if (!self.timing_.pool.is_null()) {
        if (self.timing_.reset_count != 0U) {
            context.commands->reset_queries(self.timing_.pool, 0, self.timing_.reset_count);
            context.commands->write_timestamp(self.timing_.pool, self.timing_.frame_begin);
        }
        context.commands->write_timestamp(self.timing_.pool, self.timing_.first);
    }
    context.commands->bind_compute_pipeline(self.pipeline_);
    context.commands->bind_descriptor_sets(self.layout_, 0,
                                           Span<const rhi::DescriptorSetHandle>(&self.set_, 1));
    context.commands->dispatch(self.prepared_workgroups(), 1, 1);
    if (!self.timing_.pool.is_null()) {
        context.commands->write_timestamp(self.timing_.pool, self.timing_.last);
    }
}

void CloudDensityPass::copy_to_host(const PassContext& context, void* user) noexcept {
    const auto& self = *static_cast<const CloudDensityPass*>(user);
    rhi::BufferCopy region;
    region.size = self.device_->buffer_description(self.readback_)->size;
    context.commands->copy_buffer(self.volume_, self.readback_,
                                  Span<const rhi::BufferCopy>(&region, 1));
}

ResourceId CloudDensityPass::declare(RenderGraph& graph, bool capture_readback,
                                     CloudDensityTiming timing) noexcept {
    if (!prepared_ || (capture_readback && readback_.is_null())) {
        return kInvalidResource;
    }
    timing_ = timing;
    BufferRequest buffer;
    buffer.name = "cloud density parameters";
    buffer.size = device_->buffer_description(parameters_)->size;
    buffer.extra_usage = rhi::BufferUsage::Storage;
    const ResourceId parameters = graph.import_buffer_once(buffer, parameters_);
    buffer.name = "cloud density volume";
    buffer.size = device_->buffer_description(volume_)->size;
    buffer.extra_usage = device_->buffer_description(volume_)->usage;
    const ResourceId volume = graph.import_buffer_once(buffer, volume_);
    graph.add_pass("build cloud density", rhi::QueueKind::Graphics)
        .read(parameters, rhi::Access::ComputeStorageRead)
        .write(volume, rhi::Access::ComputeStorageWrite)
        .record(&CloudDensityPass::record, this);
    if (capture_readback) {
        buffer.name = "cloud density readback";
        buffer.extra_usage = rhi::BufferUsage::TransferDestination;
        const ResourceId staging = graph.import_buffer_once(buffer, readback_);
        graph.add_pass("copy cloud density diagnostic", rhi::QueueKind::Graphics)
            .read(volume, rhi::Access::TransferRead)
            .write(staging, rhi::Access::TransferWrite)
            .record(&CloudDensityPass::copy_to_host, this);
        graph.add_pass("read cloud density diagnostic", rhi::QueueKind::Graphics)
            .read(staging, rhi::Access::HostRead)
            .side_effect();
    }
    capturing_ = capture_readback && graph.status().has_value();
    return graph.status() ? volume : kInvalidResource;
}

Expected<CloudDensityAgreement, Error> CloudDensityPass::compare(
    const CloudDensityFrame& frame) const noexcept {
    if (device_ == nullptr || !prepared_ || !capturing_) {
        return fail(ErrorCode::Unavailable, "cloud density readback was not enabled");
    }
    const auto* words = static_cast<const u32*>(device_->buffer_mapped_pointer(readback_));
    if (words == nullptr) {
        return fail(ErrorCode::Unavailable, "cloud density readback is not mapped");
    }
    const auto* parameters = static_cast<const u32*>(device_->buffer_mapped_pointer(parameters_));
    if (parameters != nullptr && parameters[0] == 0U && words[0] == 0U) {
        return CloudDensityAgreement{};
    }
    if (words[0] != desc_.width || words[1] != desc_.height || words[2] != kCloudHeader ||
        frame.field == nullptr) {
        return fail(ErrorCode::Internal, "GPU cloud density did not publish its volume header");
    }
    const u32 voxels = desc_.width * desc_.height * desc_.width;
    f32 worst = 0.0F;
    u32 nonzero = 0;
    CloudField field = *frame.field;
    for (u32 i = frame.quality.max_layers; i < field.layers.count; ++i) {
        field.layers.layers[i].enabled = false;
    }
    const f32 bottom = field.layers.lowest_base();
    const f32 dy = (field.layers.highest_top() - bottom) / static_cast<f32>(desc_.height - 1);
    // A fixed stride samples across the whole lattice, including both sides of the fine transition.
    // Checking nonzero probes keeps a no-op kernel from looking like good numerical agreement.
    for (u32 i = 0; i < std::min(voxels, 8192U); ++i) {
        const u32 slot = (i * 7919U) % voxels;
        const u32 x = slot % desc_.width;
        const u32 y = (slot / desc_.width) % desc_.height;
        const u32 z = slot / (desc_.width * desc_.height);
        const Vec3 p{std::bit_cast<f32>(parameters[12]) + density_lattice_axis(x, desc_),
                     bottom + (static_cast<f32>(y) * dy),
                     std::bit_cast<f32>(parameters[13]) + density_lattice_axis(z, desc_)};
        const f32 expected =
            cloud_density(field, p, frame.time_seconds, frame.quality.octaves).density;
        const f32 actual = std::bit_cast<f32>(words[kCloudHeader + slot]);
        if (!std::isfinite(actual) || actual < 0.0F) {
            return fail(ErrorCode::InvalidArgument, "GPU cloud density is non-finite or negative");
        }
        worst = std::max(worst, std::abs(actual - expected));
        nonzero += expected > 1e-6F ? 1U : 0U;
    }
    return CloudDensityAgreement{worst, nonzero};
}

}  // namespace cy::rendering::sky
