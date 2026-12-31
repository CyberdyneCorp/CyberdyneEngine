// SPDX-License-Identifier: MIT
#include <cy/backends/rhi/mapped_memory.h>
#include <cy/rendering/gi_gpu/gpu_resolve.h>

#include <cy/backends/rhi/validation.h>
#include <cy/rendering/gi/resolve.h>
#include <cy/rendering/graph/executor.h>

#include <algorithm>
#include <cstring>

#include "gi_gpu_msl.h"
#include "gi_gpu_spirv.h"

namespace cy::rendering::gi_gpu {
namespace {

using rhi::Access;
using rhi::QueueKind;

/// The resolve's constant words, as gi_resolve_common.slang numbers them (uint4 index * 4).
constexpr u32 kWordCounts = 0 * 4;
constexpr u32 kWordCamera = 1 * 4;
constexpr u32 kWordRays = 2 * 4;
constexpr u32 kWordFar = 3 * 4;
constexpr u32 kWordReflect = 4 * 4;
constexpr u32 kWordIntensity = 5 * 4;
constexpr u32 kWordWorldToClip = 6 * 4;
constexpr u32 kWordPreviousToClip = 10 * 4;
constexpr u32 kWordUnpack = 14 * 4;
constexpr u32 kWordViewToRelative = 15 * 4;
constexpr u32 kWordFrame = 18 * 4;
constexpr u32 kWordJitter = 19 * 4;
constexpr u32 kWordSignals = 20 * 4;
constexpr u32 kWordInvalid = 26 * 4;
constexpr u32 kWordFull = 36 * 4;
constexpr u32 kWordProbeLayout = 40 * 4;
constexpr u32 kWordProbeCounts = 41 * 4;
constexpr u32 kWordProbeShape = 42 * 4;
constexpr u32 kWordProbeWeights = 43 * 4;
constexpr u32 kWordProbeSamples = 44 * 4;

/// `kSpRecordVec4s` in gi_screen_probes_common.slang: a screen probe's record.
constexpr u64 kProbeRecordVec4s = 18;
/// `kSpFilteredVec4`: where a record's filtered coefficients start.
constexpr u64 kProbeFilteredVec4 = 11;
constexpr u64 kProbeRecordBytes = kProbeRecordVec4s * 16U;
/// The probe slot table's head: two counters and two words of padding.
constexpr u64 kProbeSlotHead = 4;

constexpr u64 kVec4 = 16;
constexpr u32 kSignals = 2;
/// `[numthreads(64, 1, 1)]` on the one-dimensional entry points, 8 x 8 on the two image ones.
constexpr u32 kLinearGroup = 64;
/// One wave on the devices this targets: the probe trace's workgroup for 32 rays or fewer.
constexpr u32 kNarrowGroup = 32;
/// The rank pass's one workgroup: `kSpRankLanes` in gi_screen_probes_common.slang.
constexpr u32 kRankLanes = 64;
constexpr u32 kTileGroup = 8;

/// The descriptor bindings of each set, in its `ParameterBlock`'s order.
constexpr u32 kSurfaceBindings = 5;
constexpr u32 kResolveBindings = 5;
constexpr u32 kDenoiseBindings = 8;
constexpr u32 kPublishBindings = 7;
constexpr u32 kTemporalBindings = 8;

/// The push block of the denoiser's entry points: `GiDenoisePush`.
struct DenoisePush {
    u32 count = 0;
    u32 pass = 0;
    u32 direction = 0;
    u32 reserved = 0;
};

[[nodiscard]] u32 bits(f32 value) noexcept {
    u32 word = 0;
    std::memcpy(&word, &value, sizeof(word));
    return word;
}

void put_matrix(u32* words, u32 at, const Mat4& m) noexcept {
    for (u32 column = 0; column < 4; ++column) {
        words[at + (column * 4U) + 0] = bits(m.columns[column].x);
        words[at + (column * 4U) + 1] = bits(m.columns[column].y);
        words[at + (column * 4U) + 2] = bits(m.columns[column].z);
        words[at + (column * 4U) + 3] = bits(m.columns[column].w);
    }
}

[[nodiscard]] u32 linear_groups(u32 count) noexcept {
    const u32 needed = (count + kLinearGroup - 1U) / kLinearGroup;
    return needed == 0 ? 1 : needed;
}

[[nodiscard]] u32 tile_groups(u32 extent) noexcept {
    return (extent + kTileGroup - 1U) / kTileGroup;
}

[[nodiscard]] rhi::DescriptorWrite buffer_write(u32 binding, rhi::BufferHandle buffer) noexcept {
    rhi::DescriptorWrite write;
    write.binding = binding;
    write.kind = rhi::DescriptorKind::StorageBuffer;
    write.buffer = buffer;
    return write;
}

[[nodiscard]] rhi::DescriptorWrite sampled_write(u32 binding,
                                                 rhi::TextureViewHandle view) noexcept {
    rhi::DescriptorWrite write;
    write.binding = binding;
    write.kind = rhi::DescriptorKind::SampledTexture;
    write.texture_view = view;
    write.use = rhi::ImageUse::SampledRead;
    return write;
}

[[nodiscard]] rhi::DescriptorWrite storage_write(u32 binding,
                                                 rhi::TextureViewHandle view) noexcept {
    rhi::DescriptorWrite write;
    write.binding = binding;
    write.kind = rhi::DescriptorKind::StorageTexture;
    write.texture_view = view;
    write.use = rhi::ImageUse::Storage;
    return write;
}

[[nodiscard]] f64 stamp_ms(const u64* stamps, u32 from, u32 to) noexcept {
    return stamps[to] >= stamps[from] ? static_cast<f64>(stamps[to] - stamps[from]) / 1.0e6 : 0.0;
}

}  // namespace

u32 gi_admission(gi::GiMode mode) noexcept {
    // "Admitted" is "the mode's exclusion mask for that surface leaves the dynamic diffuse sources
    // in". The radiance cache stands for all of them: `exclusion_for` excludes the five together.
    const u32 dynamic = gi::source_bit(gi::RadianceSource::RadianceCache);
    u32 admitted = 0;
    if ((gi::exclusion_for(mode, false, false) & dynamic) == 0) {
        admitted |= kGiAdmitPlain;
    }
    if ((gi::exclusion_for(mode, true, false) & dynamic) == 0) {
        admitted |= kGiAdmitLightmapped;
    }
    if ((gi::exclusion_for(mode, false, true) & dynamic) == 0) {
        admitted |= kGiAdmitWithVolume;
    }
    return admitted;
}

void write_gi_control(u32 diffuse_slot, u32 specular_slot, gi::GiMode mode, u32 out[4]) noexcept {
    out[0] = diffuse_slot;
    out[1] = specular_slot;
    out[2] = gi_admission(mode);
    out[3] = 0;
}

GpuScreenResolve::~GpuScreenResolve() {
    destroy();
}

bool GpuScreenResolve::supported(const rhi::Device& device) noexcept {
    return GpuGiScene::supported(device);
}

// --- Creation ------------------------------------------------------------------------------------

Status GpuScreenResolve::create(Allocator& allocator, rhi::Device& device, GpuRadianceCache& cache,
                                const GpuScreenResolveDescription& desc) noexcept {
    if (device_ != nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device resolve is already created");
    }
    if (cache.device_ != &device || cache.scene_ == nullptr) {
        return fail(ErrorCode::InvalidArgument,
                    "the device resolve reads a radiance cache created on the same device; create "
                    "the cache first");
    }
    if (desc.width == 0 || desc.height == 0) {
        return fail(ErrorCode::InvalidArgument, "GpuScreenResolveDescription: a view has pixels");
    }
    allocator_ = &allocator;
    device_ = &device;
    cache_ = &cache;
    desc_ = desc;
    hardware_pipeline_ = cache.hardware_pipelines_;
    Status made = create_layouts();
    if (made) {
        made = create_pipelines();
    }
    if (made) {
        made = create_resources();
    }
    if (made) {
        timer_.create(device, "gi resolve timestamps", kStamps, cache.frames_ahead());
    }
    if (!made) {
        destroy();
        return made;
    }
    std::memset(words_, 0, sizeof(words_));
    divisor_ = 0;
    (void)set_divisor(1);
    set_settings(gi::ScreenResolveSettings{});
    set_denoiser(denoise::Denoiser{});
    return ok();
}

Status GpuScreenResolve::create_layouts() noexcept {
    struct LayoutShape {
        const char* name;
        u32 count;
        /// The bindings that are textures, as a mask, and which of those are storage images.
        u32 textures;
        u32 storage_textures;
    };
    const LayoutShape shapes[kLayoutCount] = {
        {"gi surface set", kSurfaceBindings, 0b0110U, 0U},
        {"gi resolve set", kResolveBindings, 0U, 0U},
        {"gi denoise set", kDenoiseBindings, 0U, 0U},
        {"gi publish set", kPublishBindings, 0b1100000U, 0b1100000U},
        {"gi temporal set", kTemporalBindings, 0b11000000U, 0b11000000U},
    };
    for (u32 which = 0; which < kLayoutCount; ++which) {
        const LayoutShape& shape = shapes[which];
        rhi::DescriptorBinding bindings[kDenoiseBindings] = {};
        for (u32 index = 0; index < shape.count; ++index) {
            const u32 bit = 1U << index;
            bindings[index].binding = index;
            bindings[index].kind = rhi::DescriptorKind::StorageBuffer;
            if ((shape.textures & bit) != 0U) {
                bindings[index].kind = (shape.storage_textures & bit) != 0U
                                           ? rhi::DescriptorKind::StorageTexture
                                           : rhi::DescriptorKind::SampledTexture;
            }
            bindings[index].count = 1;
            bindings[index].stages = rhi::ShaderStage::Compute;
        }
        rhi::DescriptorSetLayoutDescription description;
        description.name = shape.name;
        description.bindings = Span<const rhi::DescriptorBinding>(bindings, shape.count);
        Expected<rhi::DescriptorSetLayoutHandle, Error> layout =
            device_->create_descriptor_set_layout(description);
        if (!layout) {
            return make_unexpected(layout.error());
        }
        layouts_[which] = *layout;
    }

    const auto make = [this](const char* name, Span<const rhi::DescriptorSetLayoutHandle> sets,
                             u32 push_bytes, rhi::PipelineLayoutHandle& out) noexcept -> Status {
        const rhi::PushConstantRange range{rhi::ShaderStage::Compute, 0, push_bytes};
        rhi::PipelineLayoutDescription description;
        description.name = name;
        description.set_layouts = sets;
        if (push_bytes != 0) {
            description.push_constants = Span<const rhi::PushConstantRange>(&range, 1);
        }
        Expected<rhi::PipelineLayoutHandle, Error> layout =
            device_->create_pipeline_layout(description);
        if (!layout) {
            return make_unexpected(layout.error());
        }
        out = *layout;
        return ok();
    };
    const u32 dispatch_bytes = static_cast<u32>(sizeof(GpuGiScene::Dispatch));
    const u32 denoise_bytes = static_cast<u32>(sizeof(DenoisePush));
    if (Status made =
            make("gi surface layout", {&layouts_[kSurfaceLayout], 1}, 0, surface_pipeline_layout_);
        !made) {
        return made;
    }
    if (Status made = make("gi denoise layout", {&layouts_[kDenoiseLayout], 1}, denoise_bytes,
                           denoise_pipeline_layout_);
        !made) {
        return made;
    }
    if (Status made =
            make("gi publish layout", {&layouts_[kPublishLayout], 1}, 0, publish_pipeline_layout_);
        !made) {
        return made;
    }
    if (Status made = make("gi temporal layout", {&layouts_[kTemporalLayout], 1}, 0,
                           temporal_pipeline_layout_);
        !made) {
        return made;
    }
    const rhi::DescriptorSetLayoutHandle software[3] = {
        cache_->scene_->set_layout_, cache_->probe_layout_, layouts_[kResolveLayout]};
    if (Status made =
            make("gi resolve layout", {software, 3}, dispatch_bytes, resolve_pipeline_layout_);
        !made) {
        return made;
    }
    if (!hardware_pipeline_) {
        return ok();
    }
    const rhi::DescriptorSetLayoutHandle hardware[4] = {
        cache_->scene_->set_layout_, cache_->probe_layout_, layouts_[kResolveLayout],
        cache_->hardware_layout_};
    return make("gi resolve hardware layout", {hardware, 4}, dispatch_bytes,
                resolve_hardware_pipeline_layout_);
}

Status GpuScreenResolve::create_pipeline(u32 which) noexcept {
    if (pipelines_[which]) {
        return ok();
    }
    struct Source {
        const char* name;
        Span<const u32> spirv;
        const char* msl;
        usize msl_size;
        const char* entry;
        u32 group_x;
        u32 group_y;
    };
#define CY_GI_RESOLVE_SOURCE(label, stem, entry, x, y)                               \
    Source {                                                                         \
        label, {k##stem##Spirv, sizeof(k##stem##Spirv) / sizeof(u32)}, k##stem##Msl, \
            sizeof(k##stem##Msl) - 1, entry, x, y                                    \
    }
    const Source sources[kPipelineCount] = {
        CY_GI_RESOLVE_SOURCE("gi unpack surfaces", GiUnpackSurfaces, "cyGiUnpackSurfaces",
                             kTileGroup, kTileGroup),
        CY_GI_RESOLVE_SOURCE("gi reproject", GiReproject, "cyGiReproject", kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi denoise accumulate", GiDenoiseAccumulate, "cyGiDenoiseAccumulate",
                             kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi denoise variance", GiDenoiseVariance, "cyGiDenoiseVariance",
                             kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi denoise filter", GiDenoiseFilter, "cyGiDenoiseFilter",
                             kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi publish", GiPublish, "cyGiPublish", kTileGroup, kTileGroup),
        CY_GI_RESOLVE_SOURCE("gi resolve", GiResolve, "cyGiResolve", kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi probe place", GiProbePlace, "cyGiProbePlace", kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi probe trace", GiProbeTrace, "cyGiProbeTrace", kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi probe integrate", GiProbeIntegrate, "cyGiProbeIntegrate",
                             kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi probe filter", GiProbeFilter, "cyGiProbeFilter", kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi denoise temporal", GiDenoiseTemporal, "cyGiDenoiseTemporal",
                             kTileGroup, kTileGroup),
        CY_GI_RESOLVE_SOURCE("gi probe trace narrow", GiProbeTraceNarrow, "cyGiProbeTraceNarrow",
                             kNarrowGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi probe rank", GiProbeRank, "cyGiProbeRank", kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi probe settle", GiProbeSettle, "cyGiProbeSettle", kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi resolve hardware", GiResolveHardware, "cyGiResolveHardware",
                             kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi probe trace hardware", GiProbeTraceHardware,
                             "cyGiProbeTraceHardware", kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi probe integrate hardware", GiProbeIntegrateHardware,
                             "cyGiProbeIntegrateHardware", kLinearGroup, 1),
        CY_GI_RESOLVE_SOURCE("gi probe trace hardware narrow", GiProbeTraceHardwareNarrow,
                             "cyGiProbeTraceHardwareNarrow", kNarrowGroup, 1),
    };
#undef CY_GI_RESOLVE_SOURCE
    const rhi::PipelineLayoutHandle layouts[kPipelineCount] = {
        surface_pipeline_layout_,          denoise_pipeline_layout_,
        denoise_pipeline_layout_,          denoise_pipeline_layout_,
        denoise_pipeline_layout_,          publish_pipeline_layout_,
        resolve_pipeline_layout_,          resolve_pipeline_layout_,
        resolve_pipeline_layout_,          resolve_pipeline_layout_,
        resolve_pipeline_layout_,          temporal_pipeline_layout_,
        resolve_pipeline_layout_,          resolve_pipeline_layout_,
        resolve_pipeline_layout_,          resolve_hardware_pipeline_layout_,
        resolve_hardware_pipeline_layout_, resolve_hardware_pipeline_layout_,
        resolve_hardware_pipeline_layout_,
    };
    {
        const Source& source = sources[which];
        rhi::ShaderModuleBundle bundle;
        bundle.spirv = source.spirv;
        bundle.msl = {reinterpret_cast<const u8*>(source.msl), source.msl_size};
        bundle.spirv_entry_point = "main";
        bundle.msl_entry_point = source.entry;
        rhi::ValidationMessage message;
        auto module =
            rhi::select_shader_module(bundle, device_->capabilities().native_shader_format(),
                                      source.name, rhi::ShaderStage::Compute, message);
        if (!module.has_value()) {
            return make_unexpected(module.error());
        }
        Expected<rhi::ShaderModuleHandle, Error> shader = device_->create_shader_module(*module);
        if (!shader.has_value()) {
            return make_unexpected(shader.error());
        }
        shaders_[which] = *shader;
        rhi::ComputePipelineDescription pipeline;
        pipeline.name = source.name;
        pipeline.layout = layouts[which];
        pipeline.shader = shaders_[which];
        pipeline.workgroup_size[0] = source.group_x;
        pipeline.workgroup_size[1] = source.group_y;
        Expected<rhi::ComputePipelineHandle, Error> created =
            device_->create_compute_pipeline(pipeline);
        if (!created.has_value()) {
            return make_unexpected(created.error());
        }
        pipelines_[which] = *created;
    }
    return ok();
}

Status GpuScreenResolve::create_pipelines() noexcept {
    // The probe trace's four variants are `ensure_trace_pipelines`'s, created as the settings ask.
    const auto trace_variant = [](u32 which) noexcept {
        return which == kProbeTrace || which == kProbeTraceNarrow || which == kProbeTraceHardware ||
               which == kProbeTraceHardwareNarrow;
    };
    // The ray query pipelines exist only where the device has ray queries, as stage 3's do.
    const u32 count =
        hardware_pipeline_ ? static_cast<u32>(kPipelineCount) : static_cast<u32>(kResolveHardware);
    for (u32 which = 0; which < count; ++which) {
        if (trace_variant(which)) {
            continue;
        }
        if (Status made = create_pipeline(which); !made) {
            return made;
        }
    }
    return ensure_trace_pipelines();
}

GpuScreenResolve::Pipeline GpuScreenResolve::trace_pipeline(bool hardware) const noexcept {
    // A probe of at most 32 rays is traced by a workgroup of 32 lanes: identical per lane, and no
    // second wave waiting at the barriers for rays it does not have.
    const bool narrow = gi::screen_probe_rays(settings_) <= kNarrowGroup;
    if (hardware) {
        return narrow ? kProbeTraceHardwareNarrow : kProbeTraceHardware;
    }
    return narrow ? kProbeTraceNarrow : kProbeTrace;
}

Status GpuScreenResolve::ensure_trace_pipelines() noexcept {
    // ONLY THE VARIANT THE SETTINGS TRACE WITH IS COMPILED: a pipeline is a driver compile, and
    // compiling all four — two of them ray query pipelines — for a frame that runs one cost the
    // device suites most of a second of processor time a resolve.
    if (Status made = create_pipeline(trace_pipeline(false)); !made) {
        return made;
    }
    return hardware_pipeline_ ? create_pipeline(trace_pipeline(true)) : ok();
}

Status GpuScreenResolve::create_resources() noexcept {
    const u64 pixels = static_cast<u64>(desc_.width) * desc_.height;
    // The probe buffers hold the largest layout any divisor gives at the finest spacing allowed.
    u64 probe_records = 0;
    u64 probe_cells = 0;
    for (u32 divisor = 1; divisor <= 4; ++divisor) {
        const gi::ScreenProbeLayout layout = gi::screen_probe_layout(
            gi::screen_grid_extent(desc_.width, divisor),
            gi::screen_grid_extent(desc_.height, divisor),
            gi::screen_probe_grid_spacing(std::max(desc_.min_probe_spacing_pixels, 2U), divisor));
        probe_records = std::max<u64>(probe_records, layout.records());
        probe_cells = std::max<u64>(probe_cells, layout.cell_count());
    }
    const u64 probe_bytes = 2U * probe_records * kProbeRecordBytes;
    const u64 slot_bytes =
        (kProbeSlotHead + (2U * probe_cells) + linear_groups(static_cast<u32>(probe_cells))) * 4U;
    for (rhi::BufferHandle& ring : ring_) {
        rhi::BufferDescription description;
        description.name = "gi resolve constants";
        description.size = sizeof(words_);
        description.usage = rhi::BufferUsage::Storage;
        description.memory = rhi::MemoryUse::HostVisibleDeviceLocal;
        Expected<rhi::BufferHandle, Error> buffer = device_->create_buffer(description);
        if (!buffer) {
            return make_unexpected(buffer.error());
        }
        ring = *buffer;
    }
    struct Request {
        const char* name;
        u64 size;
        rhi::BufferUsage usage;
        rhi::MemoryUse memory;
        bool host_copy;
    };
    const auto device_only = rhi::BufferUsage::Storage | rhi::BufferUsage::TransferSource;
    const auto host = rhi::BufferUsage::TransferDestination;
    // Every buffer the passes read is the device's own: a test writes its surfaces through an
    // upload buffer and a declared copy, and reads results back through declared copies. (A
    // host-visible surface buffer was the first form: at 1080p it is 132 MB, more than a resizable
    // BAR holds beside a second, and the allocation that fell back to system memory made the
    // cascade, which reads it at every tap, forty times slower.)
    const Request requests[kBufferCount] = {
        {"gi resolve surfaces", 2U * pixels * 2U * kVec4,
         device_only | rhi::BufferUsage::TransferDestination, rhi::MemoryUse::DeviceLocal, false},
        {"gi resolve noisy", pixels * kSignals * kVec4, device_only, rhi::MemoryUse::DeviceLocal,
         false},
        {"gi resolve sources", pixels * 8U, device_only, rhi::MemoryUse::DeviceLocal, false},
        {"gi resolve history", pixels * 2U * kSignals * 2U * kVec4, device_only,
         rhi::MemoryUse::DeviceLocal, false},
        {"gi resolve variance", kSignals * pixels * 4U, device_only, rhi::MemoryUse::DeviceLocal,
         false},
        {"gi resolve filter a", kSignals * pixels * kVec4, device_only, rhi::MemoryUse::DeviceLocal,
         false},
        {"gi resolve filter b", kSignals * pixels * kVec4, device_only, rhi::MemoryUse::DeviceLocal,
         false},
        {"gi resolve noisy host", pixels * kSignals * kVec4, host, rhi::MemoryUse::Readback, true},
        {"gi resolve sources host", pixels * 8U, host, rhi::MemoryUse::Readback, true},
        {"gi resolve final host", kSignals * pixels * kVec4, host, rhi::MemoryUse::Readback, true},
        {"gi resolve surfaces host", pixels * 2U * kVec4, host, rhi::MemoryUse::Readback, true},
        {"gi resolve surfaces upload", pixels * 2U * kVec4, rhi::BufferUsage::TransferSource,
         rhi::MemoryUse::Upload, false},
        {"gi resolve guidance", pixels * kVec4, device_only | rhi::BufferUsage::TransferDestination,
         rhi::MemoryUse::DeviceLocal, false},
        {"gi resolve guidance upload", pixels * kVec4, rhi::BufferUsage::TransferSource,
         rhi::MemoryUse::Upload, false},
        // Readback-only: a frame never keeps a copy of what it sampled.
        {"gi resolve published", pixels * kSignals * kVec4, device_only,
         rhi::MemoryUse::DeviceLocal, true},
        {"gi resolve published host", pixels * kSignals * kVec4, host, rhi::MemoryUse::Readback,
         true},
        {"gi screen probes", probe_bytes, device_only, rhi::MemoryUse::DeviceLocal, false},
        {"gi screen probe slots", slot_bytes, device_only | rhi::BufferUsage::TransferDestination,
         rhi::MemoryUse::DeviceLocal, false},
        {"gi screen probe slots upload", kProbeSlotHead * 4U, rhi::BufferUsage::TransferSource,
         rhi::MemoryUse::Upload, false},
        {"gi screen probes host", probe_bytes / 2U, host, rhi::MemoryUse::Readback, true},
        {"gi screen probe slots host", slot_bytes, host, rhi::MemoryUse::Readback, true},
    };
    for (u32 index = 0; index < kBufferCount; ++index) {
        // The upload buffers wait for the first `set_surfaces`, and the readbacks for `readback`.
        if ((requests[index].host_copy && !desc_.readback) || index == kSurfacesUpload ||
            index == kGuidanceUpload) {
            sizes_[index] = requests[index].size;
            continue;
        }
        rhi::BufferDescription description;
        description.name = requests[index].name;
        description.size = requests[index].size;
        description.usage = requests[index].usage;
        description.memory = requests[index].memory;
        Expected<rhi::BufferHandle, Error> buffer = device_->create_buffer(description);
        if (!buffer) {
            return make_unexpected(buffer.error());
        }
        buffers_[index] = *buffer;
        sizes_[index] = requests[index].size;
        if (void* mapped = device_->buffer_mapped_pointer(*buffer); mapped != nullptr) {
            rhi::fill_mapped(mapped, 0, static_cast<usize>(requests[index].size));
        }
    }

    const auto make_target = [this](const char* name, rhi::TextureHandle& texture,
                                    rhi::TextureViewHandle& view) noexcept -> Status {
        rhi::TextureDescription target;
        target.name = name;
        target.format = target_format();
        target.extent = rhi::Extent3D{desc_.width, desc_.height, 1};
        target.usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::Storage |
                       rhi::TextureUsage::TransferSource;
        Expected<rhi::TextureHandle, Error> made = device_->create_texture(target);
        if (!made) {
            return make_unexpected(made.error());
        }
        texture = *made;
        rhi::TextureViewDescription description;
        description.name = name;
        description.texture = texture;
        Expected<rhi::TextureViewHandle, Error> made_view =
            device_->create_texture_view(description);
        if (!made_view) {
            return make_unexpected(made_view.error());
        }
        view = *made_view;
        return ok();
    };
    if (Status made = make_target("gi indirect diffuse", diffuse_, diffuse_view_); !made) {
        return made;
    }
    return make_target("gi indirect specular", specular_, specular_view_);
}

void GpuScreenResolve::destroy() noexcept {
    if (device_ == nullptr) {
        return;
    }
    for (rhi::BufferHandle& buffer : buffers_) {
        if (buffer) {
            device_->destroy_buffer(buffer);
        }
        buffer = {};
    }
    for (rhi::BufferHandle& buffer : ring_) {
        if (buffer) {
            device_->destroy_buffer(buffer);
        }
        buffer = {};
    }
    for (u32 which = 0; which < kPipelineCount; ++which) {
        if (pipelines_[which]) {
            device_->destroy_compute_pipeline(pipelines_[which]);
        }
        if (shaders_[which]) {
            device_->destroy_shader_module(shaders_[which]);
        }
        pipelines_[which] = {};
        shaders_[which] = {};
    }
    for (rhi::PipelineLayoutHandle* layout :
         {&surface_pipeline_layout_, &resolve_pipeline_layout_, &resolve_hardware_pipeline_layout_,
          &denoise_pipeline_layout_, &publish_pipeline_layout_, &temporal_pipeline_layout_}) {
        if (*layout) {
            device_->destroy_pipeline_layout(*layout);
        }
        *layout = {};
    }
    for (rhi::DescriptorSetLayoutHandle& layout : layouts_) {
        if (layout) {
            device_->destroy_descriptor_set_layout(layout);
        }
        layout = {};
    }
    for (rhi::TextureViewHandle* view : {&diffuse_view_, &specular_view_}) {
        if (*view) {
            device_->destroy_texture_view(*view);
        }
        *view = {};
    }
    for (rhi::TextureHandle* texture : {&diffuse_, &specular_}) {
        if (*texture) {
            device_->destroy_texture(*texture);
        }
        *texture = {};
    }
    timer_.destroy();
    hardware_pipeline_ = false;
    history_valid_ = false;
    view_valid_ = false;
    began_ = false;
    cache_ = nullptr;
    device_ = nullptr;
    allocator_ = nullptr;
}

// --- Settings ------------------------------------------------------------------------------------

void GpuScreenResolve::set_settings(const gi::ScreenResolveSettings& settings) noexcept {
    settings_ = settings;
    words_[kWordCamera + 3] = bits(settings.ray_density);
    words_[kWordRays + 0] = bits(settings.max_ray_distance_metres);
    words_[kWordRays + 1] = bits(settings.origin_lift_metres);
    words_[kWordRays + 2] = settings.sky_visibility_rays;
    words_[kWordRays + 3] = gi::exclusion_for(settings.mode, false, false);
    words_[kWordFar + 0] = bits(settings.error_targets.far_field_begins_metres);
    words_[kWordFar + 1] = bits(settings.error_targets.near_field_metres);
    words_[kWordFar + 2] = bits(settings.error_targets.far_field_metres);
    words_[kWordReflect + 0] = bits(settings.reflection_thresholds.mirror_max_roughness);
    words_[kWordReflect + 1] = bits(settings.reflection_thresholds.cache_min_roughness);
    words_[kWordReflect + 2] = settings.reflection_thresholds.max_rays;
    words_[kWordIntensity + 0] = bits(settings.diffuse_intensity);
    words_[kWordIntensity + 1] = bits(settings.specular_intensity);
    // `classify_history`'s tolerance: `ScreenHistoryInputs`' default, which the frame uses.
    words_[kWordIntensity + 2] = bits(gi::ScreenHistoryInputs{}.depth_tolerance);
    update_probe_words();
    update_filter_passes();
    if (device_ != nullptr) {
        pipeline_status_ = ensure_trace_pipelines();
    }
}

void GpuScreenResolve::update_probe_words() noexcept {
    const u32 spacing = gi::screen_probe_grid_spacing(
        std::max(settings_.probes.spacing_pixels, desc_.min_probe_spacing_pixels), divisor_);
    const gi::ScreenProbeLayout layout =
        gi::screen_probe_layout(grid_width_, grid_height_, spacing);
    if (layout.width != probe_layout_.width || layout.height != probe_layout_.height ||
        layout.spacing != probe_layout_.spacing) {
        probe_history_valid_ = false;
    }
    probe_layout_ = layout;
    words_[kWordProbeLayout + 0] = layout.width;
    words_[kWordProbeLayout + 1] = layout.height;
    words_[kWordProbeLayout + 2] = layout.spacing;
    words_[kWordProbeLayout + 3] = layout.cell;
    words_[kWordProbeCounts + 0] = layout.tiles_x;
    words_[kWordProbeCounts + 1] = layout.tiles_y;
    words_[kWordProbeCounts + 2] = layout.cells_x;
    words_[kWordProbeCounts + 3] = layout.cells_y;
    words_[kWordProbeShape + 0] = gi::screen_probe_rays(settings_);
    words_[kWordProbeShape + 1] = std::max(settings_.probes.history_frames, 1U);
    words_[kWordProbeShape + 2] = layout.capacity;
    words_[kWordProbeShape + 3] = settings_.probes.cache_blend ? 1U : 0U;
    words_[kWordProbeWeights + 0] = bits(settings_.probes.adaptive_threshold);
    words_[kWordProbeWeights + 1] = bits(settings_.probes.plane_tolerance);
    words_[kWordProbeWeights + 2] = bits(settings_.probes.importance_fraction);
    words_[kWordProbeWeights + 3] = layout.uniform_count();
    words_[kWordProbeSamples + 0] = bits(settings_.probes.pixel_samples);
    words_[kWordProbeSamples + 1] = probe_filter_tiles();
    words_[kWordProbeSamples + 2] = bits(settings_.probes.filter_reach);
}

u32 GpuScreenResolve::probe_filter_tiles() const noexcept {
    const gi::ScreenProbeSettings& probes = settings_.probes;
    return settings_.gather == gi::GiGather::ScreenProbes &&
                   probes.denoiser == gi::ScreenProbeDenoiser::ProbeSpace &&
                   probes.filter_reach > 0.0F
               ? probes.filter_tiles
               : 0U;
}

void GpuScreenResolve::set_denoiser(const denoise::Denoiser& denoiser) noexcept {
    const denoise::QualityPosition& quality = denoise::quality_ladder()[std::min(
        denoiser.quality_position(), denoise::kQualityPositionCount - 1)];
    const denoise::SignalKind kinds[kSignals] = {denoise::SignalKind::IndirectDiffuse,
                                                 denoise::SignalKind::IndirectSpecular};
    for (u32 signal = 0; signal < kSignals; ++signal) {
        const denoise::SignalConfig& config = denoiser.config(kinds[signal]);
        const u32 at = kWordSignals + (signal * 12U);
        words_[at + 0] = bits(config.sigma_depth);
        words_[at + 1] = bits(config.sigma_normal);
        words_[at + 2] = bits(config.sigma_value);
        words_[at + 3] = bits(config.sigma_roughness);
        words_[at + 4] = bits(config.roughness_widening);
        authored_passes_[signal] = std::min(config.max_passes, quality.max_passes);
        authored_history_[signal] = std::min(config.history_length, quality.history_length);
        authored_rejection_[signal] = config.history_rejection;
        words_[at + 7] = quality.kernel_extent;
        // No visibility buffer in a forward frame: identity is never available, as
        // `Denoiser::filter` decides from an empty `instance_id`.
        words_[at + 8] = 0;
        words_[at + 9] = config.domain == denoise::SignalDomain::Visibility ? 1U : 0U;
        words_[at + 11] = 0;
    }
    update_filter_passes();
}

void GpuScreenResolve::update_filter_passes() noexcept {
    // `gi::screen_signal_config`, applied to what the host denoiser configures: the cascade's cap,
    // and under the probe-space denoiser no cascade and the history rejection.
    denoise::SignalConfig capped;
    u32 passes = 0;
    for (u32 signal = 0; signal < kSignals; ++signal) {
        capped.max_passes = authored_passes_[signal];
        capped.history_length = authored_history_[signal];
        capped.history_rejection = authored_rejection_[signal];
        const denoise::SignalConfig config = gi::screen_signal_config(capped, settings_);
        const u32 at = kWordSignals + (signal * 12U);
        words_[at + 5] = bits(static_cast<f32>(config.history_length));
        words_[at + 10] = bits(config.history_rejection);
        words_[at + 6] = config.max_passes;
        passes = std::max(passes, words_[at + 6]);
    }
    // With no cascade the history is the temporal pass's own layout (gi_temporal.slang), without
    // the moments a cascade reads: a frame that moves between the two starts the history over.
    if ((passes == 0U) != (words_[kWordFrame + 1] == 0U)) {
        history_valid_ = false;
    }
    words_[kWordFrame + 1] = passes;
}

void GpuScreenResolve::set_field(const gi::DistanceField& field) noexcept {
    const gi::ClipmapSettings& settings = field.settings();
    const u32 levels = std::max(settings.levels, 1U);
    words_[kWordFar + 3] =
        bits(settings.base_extent_metres * static_cast<f32>(1U << (levels - 1U)));
}

void GpuScreenResolve::set_sky(const gi::SkyTerm& sky) noexcept {
    if (cache_ != nullptr) {
        cache_->write_sky(sky);
        cache_->write_constants();
    }
}

void GpuScreenResolve::set_cache_frame(u64 frame) noexcept {
    words_[kWordReflect + 3] = static_cast<u32>(frame & 0xFFFFFFFFULL);
    if (cache_ != nullptr) {
        // The card staleness `gpWorldRadiance` reads is the probe set's word: `GpuTierTracer`'s.
        cache_->constants_[(24 * 4) + 3] = static_cast<u32>(frame & 0xFFFFFFFFULL);
        cache_->write_constants();
    }
}

Status GpuScreenResolve::set_divisor(u32 divisor) noexcept {
    if (divisor == 0 || divisor > 4) {
        return fail(ErrorCode::InvalidArgument,
                    "GpuScreenResolve::set_divisor: one resolves every pixel, up to four every "
                    "fourth each way");
    }
    if (divisor == divisor_) {
        return ok();
    }
    // The history and the surface slots are laid out by the grid's cell count: a new grid is a
    // new history, as a resize is.
    divisor_ = divisor;
    grid_width_ = gi::screen_grid_extent(desc_.width, divisor);
    grid_height_ = gi::screen_grid_extent(desc_.height, divisor);
    words_[kWordCounts + 0] = grid_width_;
    words_[kWordCounts + 1] = grid_height_;
    words_[kWordCounts + 2] = grid_width_ * grid_height_;
    words_[kWordFull + 0] = desc_.width;
    words_[kWordFull + 1] = desc_.height;
    words_[kWordFull + 2] = divisor;
    words_[kWordFull + 3] = desc_.readback ? 1U : 0U;
    history_valid_ = false;
    view_valid_ = false;
    probe_history_valid_ = false;
    update_probe_words();
    return ok();
}

Status GpuScreenResolve::sync(const gi::RadianceCache& cache) noexcept {
    if (device_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device resolve is not created");
    }
    GpuGiScene& scene = *cache_->scene_;
    if (cache_->field_ != nullptr) {
        Expected<FieldUploadReport, Error> field = scene.upload_field(*cache_->field_);
        if (!field) {
            return make_unexpected(field.error());
        }
    }
    if (const gi::SurfaceCache* surfaces = cache_->surfaces_; surfaces != nullptr) {
        Expected<CardUploadReport, Error> cards =
            scene.upload_cards(surfaces->pages(), surfaces->lookup_radius());
        if (!cards) {
            return make_unexpected(cards.error());
        }
        if (Status radiance = scene.upload_card_radiance(surfaces->pages()); !radiance) {
            return radiance;
        }
    }
    return cache_->upload(cache);
}

// --- One frame -----------------------------------------------------------------------------------

rhi::BufferHandle GpuScreenResolve::constants() const noexcept {
    return ring_[ring_slot_];
}

void GpuScreenResolve::write_constants() noexcept {
    if (void* target = device_->buffer_mapped_pointer(constants()); target != nullptr) {
        std::memcpy(target, words_, sizeof(words_));
    }
}

Status GpuScreenResolve::begin_frame(const GpuResolveView& view, u64 frame) noexcept {
    if (device_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the device resolve is not created");
    }
    if (!pipeline_status_) {
        return pipeline_status_;
    }
    // The slots turn over: last frame's surfaces and history are the other slot now.
    if (began_) {
        slot_ = 1U - slot_;
        ring_slot_ = (ring_slot_ + 1U) % rhi::kMaxFramesInFlight;
    }
    words_[kWordCounts + 3] = slot_;
    words_[kWordCamera + 0] = bits(view.camera.x);
    words_[kWordCamera + 1] = bits(view.camera.y);
    words_[kWordCamera + 2] = bits(view.camera.z);
    put_matrix(words_, kWordWorldToClip, view.world_to_clip);
    put_matrix(words_, kWordPreviousToClip,
               view_valid_ ? previous_world_to_clip_ : view.world_to_clip);
    for (u32 index = 0; index < 4; ++index) {
        words_[kWordUnpack + index] = bits(view.projection[index]);
    }
    // The jittered image shows the unjittered point at (x - jx, y + jy): +y is up in the temporal
    // framework's convention and down in a pixel row, as GTAO's reconstruction has it.
    words_[kWordJitter + 0] = bits(-view.jitter.x);
    words_[kWordJitter + 1] = bits(view.jitter.y);
    // View to camera-relative is the rotation's transpose: row i is column i.
    for (u32 row = 0; row < 3; ++row) {
        words_[kWordViewToRelative + (row * 4U) + 0] = bits(view.relative_to_view.columns[row].x);
        words_[kWordViewToRelative + (row * 4U) + 1] = bits(view.relative_to_view.columns[row].y);
        words_[kWordViewToRelative + (row * 4U) + 2] = bits(view.relative_to_view.columns[row].z);
        words_[kWordViewToRelative + (row * 4U) + 3] = 0;
    }
    words_[kWordIntensity + 3] = history_valid_ ? 1U : 0U;
    // The probes' history is last frame's probes at this layout, and the pixels' history besides.
    words_[kWordProbeShape + 3] =
        (settings_.probes.cache_blend ? 1U : 0U) | (probe_history_valid_ ? 2U : 0U);
    words_[kWordInvalid] = 0;
    // The guidance is what the publish upsamples by, and a pixel of the full grid with no cascade
    // is its own: nothing reads it, and nothing writes it.
    const bool guided = divisor_ != 1U || filter_passes() != 0U;
    words_[kWordFull + 3] = (copying() ? 1U : 0U) | (guided ? 2U : 0U);
    words_[kWordFrame + 0] = static_cast<u32>(frame & 0xFFFFFFFFULL);
    const u32 passes = words_[kWordFrame + 1];
    final_in_b_ = (passes & 1U) == 1U;
    words_[kWordFrame + 2] = final_in_b_ ? 1U : 0U;
    previous_world_to_clip_ = view.world_to_clip;
    view_valid_ = true;
    began_ = true;
    write_constants();
    return ok();
}

void GpuScreenResolve::set_jitter(Vec2 jitter) noexcept {
    words_[kWordJitter + 0] = bits(-jitter.x);
    words_[kWordJitter + 1] = bits(jitter.y);
    if (device_ != nullptr && began_) {
        write_constants();
    }
}

void GpuScreenResolve::set_invalidated(Span<const Aabb> regions) noexcept {
    const auto count = static_cast<u32>(std::min<usize>(regions.size(), gi::kScreenHistoryRegions));
    words_[kWordInvalid] = count;
    for (u32 index = 0; index < count; ++index) {
        const u32 at = kWordInvalid + 4U + (index * 8U);
        words_[at + 0] = bits(regions[index].min.x);
        words_[at + 1] = bits(regions[index].min.y);
        words_[at + 2] = bits(regions[index].min.z);
        words_[at + 3] = 0;
        words_[at + 4] = bits(regions[index].max.x);
        words_[at + 5] = bits(regions[index].max.y);
        words_[at + 6] = bits(regions[index].max.z);
        words_[at + 7] = 0;
    }
    if (device_ != nullptr && began_) {
        write_constants();
    }
}

Status GpuScreenResolve::set_surfaces(const gi::ScreenSurfaces& surfaces) noexcept {
    if (device_ == nullptr || !began_) {
        return fail(ErrorCode::InvalidArgument, "set_surfaces needs a created resolve and a frame");
    }
    const usize pixels = static_cast<usize>(desc_.width) * desc_.height;
    if (surfaces.width != desc_.width || surfaces.height != desc_.height ||
        surfaces.depth.size() != pixels || surfaces.position.size() != pixels ||
        surfaces.normal.size() != pixels) {
        return fail(ErrorCode::InvalidArgument,
                    "the surfaces do not cover the view the resolve was created for");
    }
    if (Status built = grid_.build(surfaces, divisor_); !built) {
        return built;
    }
    for (const Buffer upload : {kSurfacesUpload, kGuidanceUpload}) {
        if (buffers_[upload]) {
            continue;
        }
        rhi::BufferDescription description;
        description.name =
            upload == kSurfacesUpload ? "gi resolve surfaces upload" : "gi resolve guidance upload";
        description.size = sizes_[upload];
        description.usage = rhi::BufferUsage::TransferSource;
        description.memory = rhi::MemoryUse::Upload;
        Expected<rhi::BufferHandle, Error> buffer = device_->create_buffer(description);
        if (!buffer) {
            return make_unexpected(buffer.error());
        }
        buffers_[upload] = *buffer;
    }
    auto* cells = static_cast<f32*>(device_->buffer_mapped_pointer(buffers_[kSurfacesUpload]));
    auto* guidance = static_cast<f32*>(device_->buffer_mapped_pointer(buffers_[kGuidanceUpload]));
    if (cells == nullptr || guidance == nullptr) {
        return fail(ErrorCode::Internal, "the resolve's upload buffers are not mapped");
    }
    const gi::ScreenSurfaces grid = grid_.surfaces();
    const usize count = static_cast<usize>(grid.width) * grid.height;
    for (usize index = 0; index < count; ++index) {
        f32* record = cells + (index * 8U);
        record[0] = grid.position[index].x;
        record[1] = grid.position[index].y;
        record[2] = grid.position[index].z;
        record[3] = grid.depth[index];
        record[4] = grid.normal[index].x;
        record[5] = grid.normal[index].y;
        record[6] = grid.normal[index].z;
        record[7] = grid.roughness[index];
    }
    for (usize index = 0; index < pixels; ++index) {
        f32* entry = guidance + (index * 4U);
        const bool surface = surfaces.depth[index] > 0.0F;
        entry[0] = surface ? surfaces.normal[index].x : 0.0F;
        entry[1] = surface ? surfaces.normal[index].y : 1.0F;
        entry[2] = surface ? surfaces.normal[index].z : 0.0F;
        entry[3] = surface ? surfaces.depth[index] : 0.0F;
    }
    surfaces_uploaded_ = true;
    return ok();
}

Status GpuScreenResolve::keep_surfaces() noexcept {
    if (device_ == nullptr || !began_ || !buffers_[kSurfacesUpload]) {
        return fail(ErrorCode::InvalidArgument,
                    "keep_surfaces needs a frame and surfaces an earlier set_surfaces wrote");
    }
    surfaces_uploaded_ = true;
    return ok();
}

ResourceId GpuScreenResolve::import_diffuse(RenderGraph& graph) noexcept {
    TextureRequest request;
    request.name = "gi indirect diffuse";
    request.format = target_format();
    request.width = desc_.width;
    request.height = desc_.height;
    request.extra_usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::TransferSource;
    // UNDEFINED EVERY FRAME, as GTAO's target is: the publish rewrites every texel.
    imported_diffuse_ = graph.import_texture(request, diffuse_, rhi::ImageUse::Undefined);
    return imported_diffuse_;
}

ResourceId GpuScreenResolve::import_specular(RenderGraph& graph) noexcept {
    TextureRequest request;
    request.name = "gi indirect specular";
    request.format = target_format();
    request.width = desc_.width;
    request.height = desc_.height;
    request.extra_usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::TransferSource;
    imported_specular_ = graph.import_texture(request, specular_, rhi::ImageUse::Undefined);
    return imported_specular_;
}

ResourceId GpuScreenResolve::import(RenderGraph& graph, Buffer buffer) noexcept {
    static constexpr const char* kNames[kBufferCount] = {
        "gi resolve surfaces",          "gi resolve noisy",           "gi resolve sources",
        "gi resolve history",           "gi resolve variance",        "gi resolve filter a",
        "gi resolve filter b",          "gi resolve noisy host",      "gi resolve sources host",
        "gi resolve final host",        "gi resolve surfaces host",   "gi resolve surfaces upload",
        "gi resolve guidance",          "gi resolve guidance upload", "gi resolve published",
        "gi resolve published host",    "gi screen probes",           "gi screen probe slots",
        "gi screen probe slots upload", "gi screen probes host",      "gi screen probe slots host",
    };
    BufferRequest request;
    request.name = kNames[buffer];
    request.size = sizes_[buffer];
    return graph.import_buffer_once(request, buffers_[buffer]);
}

ResourceId GpuScreenResolve::import_constants(RenderGraph& graph) noexcept {
    BufferRequest request;
    request.name = "gi resolve constants";
    request.size = sizeof(words_);
    return graph.import_buffer_once(request, constants());
}

u32 GpuScreenResolve::filter_passes() const noexcept {
    return words_[kWordFrame + 1];
}

FrameStageDeclaration GpuScreenResolve::stage() noexcept {
    return FrameStageDeclaration{&declare_stage, this};
}

PassId GpuScreenResolve::declare_stage(RenderGraph& graph, const ScreenSpaceStageInputs& inputs,
                                       void* user) noexcept {
    return static_cast<GpuScreenResolve*>(user)->declare(graph, inputs);
}

GpuScreenResolve::Step& GpuScreenResolve::add_step(Pipeline pipeline, u32 stamp,
                                                   u32 count) noexcept {
    Step& step = steps_[step_count_++];
    step = Step{this, pipeline, stamp, false, count};
    // A stage this frame does not run is an empty interval: its stamps are written back to back
    // before the next stage's dispatch.
    if (stamp < kStamps) {
        step.empty_before = stamp > next_stamp_ ? stamp - next_stamp_ : 0U;
        next_stamp_ = stamp + 1U;
    }
    return step;
}

PassId GpuScreenResolve::declare_resolve(RenderGraph& graph, bool first) noexcept {
    const bool hardware =
        hardware_pipeline_ && cache_->world_tier() == gi::RadianceSource::HardwareTrace;
    last_tier_ = hardware ? gi::RadianceSource::HardwareTrace : gi::RadianceSource::SoftwareTrace;
    const u32 pixels = grid_width_ * grid_height_;

    next_stamp_ = 2;
    Step& reproject = add_step(kReproject, 2, pixels);
    reproject.first = first;
    PassBuilder pass = graph.add_pass("gi reproject", QueueKind::Graphics);
    const PassId id = pass.read(import_constants(graph), Access::ComputeStorageRead)
                          .read(import(graph, kSurfaces), Access::ComputeStorageRead)
                          .write(import(graph, kSources), Access::ComputeStorageWrite)
                          .record(&record_step, &reproject)
                          .id();

    if (settings_.gather == gi::GiGather::ScreenProbes) {
        declare_probes(graph, hardware);
        return id;
    }
    // The probe stages' stamps are written before the dispatch: the per-pixel gather has none.
    Step& resolve = add_step(hardware ? kResolveHardware : kResolve, 6, pixels);
    PassBuilder trace = graph.add_pass("gi resolve", QueueKind::Graphics);
    cache_->read_scene(graph, trace, hardware);
    using C = GpuRadianceCache;
    for (const C::Binding binding : {C::kProbes, C::kPayloads, C::kLayout}) {
        trace.read(cache_->import(graph, binding), Access::ComputeStorageRead);
    }
    trace.read(import_constants(graph), Access::ComputeStorageRead)
        .read(import(graph, kSurfaces), Access::ComputeStorageRead)
        .write(import(graph, kNoisy), Access::ComputeStorageWrite)
        .record(&record_step, &resolve);
    return id;
}

void GpuScreenResolve::declare_probes(RenderGraph& graph, bool hardware) noexcept {
    const ResourceId constants = import_constants(graph);
    const ResourceId surfaces = import(graph, kSurfaces);
    const ResourceId probes = import(graph, kProbes);
    const ResourceId slots = import(graph, kProbeSlots);
    if (!counters_cleared_) {
        // The counters start at zero once; after that each frame's trace clears the next one's.
        counters_upload_ = Copy{this, kProbeSlotsUpload, kProbeSlots, 0, kProbeSlotHead * 4U};
        graph.add_pass("gi screen probe counters", QueueKind::Graphics)
            .read(import(graph, kProbeSlotsUpload), Access::TransferRead)
            .write(slots, Access::TransferWrite)
            .record(&record_copy, &counters_upload_);
        counters_cleared_ = true;
    }
    const gi::ScreenProbeLayout& layout = probe_layout_;

    Step& place =
        add_step(kProbePlace, kStamps, std::max(layout.uniform_count(), layout.cell_count()));
    graph.add_pass("gi probe place", QueueKind::Graphics)
        .read(constants, Access::ComputeStorageRead)
        .read(surfaces, Access::ComputeStorageRead)
        .write(probes, Access::ComputeStorageReadWrite)
        .write(slots, Access::ComputeStorageReadWrite)
        .record(&record_step, &place);
    // THE CANDIDATES' SLOTS IN CELL ORDER, in two passes: where each group of cells begins, and
    // then each cell's. The placement's time is the three's. Taken with an atomic in the placement,
    // which candidates a spent capacity refuses would be the order the device reached them in, and
    // the frame would differ from run to run.
    Step& rank = add_step(kProbeRank, kStamps, kRankLanes);
    graph.add_pass("gi probe rank", QueueKind::Graphics)
        .read(constants, Access::ComputeStorageRead)
        .read(surfaces, Access::ComputeStorageRead)
        .write(probes, Access::ComputeStorageReadWrite)
        .write(slots, Access::ComputeStorageReadWrite)
        .record(&record_step, &rank);
    Step& settle = add_step(kProbeSettle, 3, layout.cell_count());
    graph.add_pass("gi probe settle", QueueKind::Graphics)
        .read(constants, Access::ComputeStorageRead)
        .read(surfaces, Access::ComputeStorageRead)
        .write(probes, Access::ComputeStorageReadWrite)
        .write(slots, Access::ComputeStorageReadWrite)
        .record(&record_step, &settle);

    using C = GpuRadianceCache;
    Step& trace = add_step(trace_pipeline(hardware), 4, layout.records());
    PassBuilder traced = graph.add_pass("gi probe trace", QueueKind::Graphics);
    cache_->read_scene(graph, traced, hardware);
    for (const C::Binding binding : {C::kProbes, C::kPayloads, C::kLayout}) {
        traced.read(cache_->import(graph, binding), Access::ComputeStorageRead);
    }
    traced.read(constants, Access::ComputeStorageRead)
        .write(probes, Access::ComputeStorageReadWrite)
        .write(slots, Access::ComputeStorageReadWrite)
        .record(&record_step, &trace);

    if (probe_filter_tiles() != 0U) {
        Step& filter = add_step(kProbeFilter, 5, layout.records());
        graph.add_pass("gi probe filter", QueueKind::Graphics)
            .read(constants, Access::ComputeStorageRead)
            .read(slots, Access::ComputeStorageRead)
            .write(probes, Access::ComputeStorageReadWrite)
            .record(&record_step, &filter);
    }

    Step& integrate = add_step(hardware ? kProbeIntegrateHardware : kProbeIntegrate, 6,
                               grid_width_ * grid_height_);
    PassBuilder integrated = graph.add_pass("gi probe integrate", QueueKind::Graphics);
    cache_->read_scene(graph, integrated, hardware);
    for (const C::Binding binding : {C::kProbes, C::kPayloads, C::kLayout}) {
        integrated.read(cache_->import(graph, binding), Access::ComputeStorageRead);
    }
    integrated.read(constants, Access::ComputeStorageRead)
        .read(surfaces, Access::ComputeStorageRead)
        .read(probes, Access::ComputeStorageRead)
        .read(slots, Access::ComputeStorageRead)
        .write(import(graph, kNoisy), Access::ComputeStorageWrite)
        .record(&record_step, &integrate);
}

void GpuScreenResolve::declare_denoiser(RenderGraph& graph, ResourceId diffuse,
                                        ResourceId specular) noexcept {
    const u32 items = grid_width_ * grid_height_ * kSignals;
    const ResourceId constants = import_constants(graph);
    const ResourceId surfaces = import(graph, kSurfaces);
    const ResourceId history = import(graph, kHistory);
    const ResourceId filter_a = import(graph, kFilterA);
    const ResourceId filter_b = import(graph, kFilterB);

    const u32 passes = filter_passes();
    if (passes == 0U) {
        // NO CASCADE: the accumulation is the denoised signal and nothing reads a variance, so one
        // pass accumulates both signals and, on the full grid, publishes them (gi_temporal.slang).
        Step& temporal = add_step(kTemporal, 7, grid_width_ * grid_height_);
        temporal.diffuse = diffuse;
        temporal.specular = specular;
        // The targets are bound whatever the grid, so they are declared whatever the grid: a
        // descriptor names an image in the layout its pass declared, and on a coarser grid the
        // publish that follows writes them again, ordered after this pass by the graph.
        PassBuilder pass = graph.add_pass("gi denoise temporal", QueueKind::Graphics);
        pass.read(constants, Access::ComputeStorageRead)
            .read(import(graph, kNoisy), Access::ComputeStorageRead)
            .read(import(graph, kSources), Access::ComputeStorageRead)
            .write(history, Access::ComputeStorageReadWrite)
            .write(filter_a, Access::ComputeStorageWrite)
            .write(diffuse, Access::ComputeStorageWrite)
            .write(specular, Access::ComputeStorageWrite);
        if (copying()) {
            pass.write(import(graph, kPublished), Access::ComputeStorageWrite);
        }
        if (divisor_ != 1U) {
            pass.record(&record_step, &temporal);
            declare_publish(graph, diffuse, specular);
            return;
        }
        temporal.empty_after = kStamps - 1U - temporal.stamp;
        pass.record(&record_step, &temporal);
        return;
    }

    Step& accumulate = add_step(kAccumulate, 7, items);
    graph.add_pass("gi denoise accumulate", QueueKind::Graphics)
        .read(constants, Access::ComputeStorageRead)
        .read(import(graph, kNoisy), Access::ComputeStorageRead)
        .read(import(graph, kSources), Access::ComputeStorageRead)
        .write(history, Access::ComputeStorageReadWrite)
        .record(&record_step, &accumulate);

    Step& variance = add_step(kVariance, 8, items);
    graph.add_pass("gi denoise variance", QueueKind::Graphics)
        .read(constants, Access::ComputeStorageRead)
        .read(history, Access::ComputeStorageRead)
        .write(import(graph, kVariances), Access::ComputeStorageWrite)
        .write(filter_a, Access::ComputeStorageWrite)
        .record(&record_step, &variance);

    for (u32 index = 0; index < passes; ++index) {
        const bool a_to_b = (index & 1U) == 0U;
        Step& filter = add_step(kFilter, index + 1U == passes ? 9U : ~0U, items);
        filter.pass = index;
        filter.direction = a_to_b ? 0U : 1U;
        graph.add_pass("gi denoise filter", QueueKind::Graphics)
            .read(constants, Access::ComputeStorageRead)
            .read(surfaces, Access::ComputeStorageRead)
            .read(history, Access::ComputeStorageRead)
            .read(import(graph, kVariances), Access::ComputeStorageRead)
            .read(a_to_b ? filter_a : filter_b, Access::ComputeStorageRead)
            .write(a_to_b ? filter_b : filter_a, Access::ComputeStorageWrite)
            .record(&record_step, &filter);
    }

    declare_publish(graph, diffuse, specular);
}

void GpuScreenResolve::declare_publish(RenderGraph& graph, ResourceId diffuse,
                                       ResourceId specular) noexcept {
    const ResourceId constants = import_constants(graph);
    const ResourceId surfaces = import(graph, kSurfaces);
    const ResourceId filter_a = import(graph, kFilterA);
    const ResourceId filter_b = import(graph, kFilterB);
    Step& publish = add_step(kPublish, 10, desc_.width * desc_.height);
    publish.diffuse = diffuse;
    publish.specular = specular;
    PassBuilder pass = graph.add_pass("gi publish", QueueKind::Graphics);
    pass.read(constants, Access::ComputeStorageRead)
        .read(final_in_b_ ? filter_b : filter_a, Access::ComputeStorageRead)
        .read(surfaces, Access::ComputeStorageRead)
        .read(import(graph, kGuidance), Access::ComputeStorageRead)
        .write(diffuse, Access::ComputeStorageWrite)
        .write(specular, Access::ComputeStorageWrite);
    if (copying()) {
        pass.write(import(graph, kPublished), Access::ComputeStorageWrite);
    }
    pass.record(&record_step, &publish);
}

void GpuScreenResolve::declare_copy(RenderGraph& graph, Copy& copy, const char* name) noexcept {
    const ResourceId source = import(graph, copy.source);
    const ResourceId destination = import(graph, copy.destination);
    graph.add_pass(name, QueueKind::Graphics)
        .read(source, Access::TransferRead)
        .write(destination, Access::TransferWrite)
        .record(&record_copy, &copy);
    graph.add_pass(name, QueueKind::Graphics).read(destination, Access::HostRead).side_effect();
}

void GpuScreenResolve::declare_readbacks(RenderGraph& graph) noexcept {
    if (!copying()) {
        return;
    }
    const u64 pixels = static_cast<u64>(grid_width_) * grid_height_;
    const u64 frame_pixels = static_cast<u64>(desc_.width) * desc_.height;
    copies_[0] = Copy{this, kNoisy, kNoisyHost, 0, pixels * kSignals * kVec4};
    copies_[1] = Copy{this, kSources, kSourcesHost, 0, pixels * 8U};
    copies_[2] =
        Copy{this, final_in_b_ ? kFilterB : kFilterA, kFinalHost, 0, pixels * kSignals * kVec4};
    copies_[3] = Copy{this, kSurfaces, kSurfacesHost, static_cast<u64>(slot_) * pixels * 2U * kVec4,
                      pixels * 2U * kVec4};
    copies_[4] = Copy{this, kPublished, kPublishedHost, 0, frame_pixels * kSignals * kVec4};
    const u64 records = probe_layout_.records();
    copies_[5] =
        Copy{this, kProbes, kProbesHost, static_cast<u64>(slot_) * records * kProbeRecordBytes,
             records * kProbeRecordBytes};
    copies_[6] = Copy{this, kProbeSlots, kProbeSlotsHost, 0,
                      (kProbeSlotHead + (2U * static_cast<u64>(probe_layout_.cell_count()))) * 4U};
    if (settings_.gather == gi::GiGather::ScreenProbes) {
        declare_copy(graph, copies_[5], "gi screen probes readback");
        declare_copy(graph, copies_[6], "gi screen probe slots readback");
    }
    declare_copy(graph, copies_[0], "gi resolve noisy readback");
    declare_copy(graph, copies_[1], "gi resolve sources readback");
    declare_copy(graph, copies_[2], "gi resolve final readback");
    declare_copy(graph, copies_[3], "gi resolve surfaces readback");
    declare_copy(graph, copies_[4], "gi resolve published readback");
}

PassId GpuScreenResolve::declare(RenderGraph& graph,
                                 const ScreenSpaceStageInputs& inputs) noexcept {
    // Each refusal is a frame that would sample a term nothing wrote.
    if (device_ == nullptr || !began_ || inputs.target == kInvalidResource ||
        inputs.target != imported_diffuse_ || imported_specular_ == kInvalidResource ||
        inputs.depth == kInvalidResource || inputs.normal_roughness == kInvalidResource ||
        inputs.width != desc_.width || inputs.height != desc_.height) {
        return kInvalidPass;
    }
    // What the host wrote into the caches this frame, before anything here reads them.
    if (Status written = cache_->declare_writes(graph); !written) {
        return kInvalidPass;
    }
    step_count_ = 0;
    timer_.advance();
    Step& unpack = steps_[step_count_++];
    unpack = Step{this, kUnpack, 1, true, desc_.width * desc_.height};
    unpack.depth = inputs.depth;
    unpack.normals = inputs.normal_roughness;
    const PassId first = graph.add_pass("gi unpack surfaces", QueueKind::Graphics)
                             .read(import_constants(graph), Access::ComputeStorageRead)
                             .read(inputs.depth, Access::ComputeSampledRead)
                             .read(inputs.normal_roughness, Access::ComputeSampledRead)
                             .write(import(graph, kSurfaces), Access::ComputeStorageReadWrite)
                             .write(import(graph, kGuidance), Access::ComputeStorageWrite)
                             .record(&record_step, &unpack)
                             .id();
    (void)declare_resolve(graph, false);
    declare_denoiser(graph, imported_diffuse_, imported_specular_);
    declare_readbacks(graph);
    history_valid_ = true;
    probe_history_valid_ = settings_.gather == gi::GiGather::ScreenProbes;
    return graph.status() ? first : kInvalidPass;
}

Status GpuScreenResolve::declare_from_surfaces(RenderGraph& graph) noexcept {
    if (device_ == nullptr || !began_) {
        return fail(ErrorCode::InvalidArgument, "declare needs a created resolve and a frame");
    }
    if (!surfaces_uploaded_) {
        return fail(ErrorCode::InvalidArgument,
                    "declare_from_surfaces needs this frame's surfaces from set_surfaces");
    }
    if (Status written = cache_->declare_writes(graph); !written) {
        return written;
    }
    step_count_ = 0;
    timer_.advance();
    const ResourceId diffuse = import_diffuse(graph);
    const ResourceId specular = import_specular(graph);
    const u64 bytes = static_cast<u64>(grid_width_) * grid_height_ * 2U * kVec4;
    upload_ = Copy{this, kSurfacesUpload, kSurfaces, 0, bytes};
    upload_.target_offset = static_cast<u64>(slot_) * bytes;
    graph.add_pass("gi resolve surfaces upload", QueueKind::Graphics)
        .read(import(graph, kSurfacesUpload), Access::TransferRead)
        .write(import(graph, kSurfaces), Access::TransferWrite)
        .record(&record_copy, &upload_);
    guidance_upload_ = Copy{this, kGuidanceUpload, kGuidance, 0,
                            static_cast<u64>(desc_.width) * desc_.height * kVec4};
    graph.add_pass("gi resolve guidance upload", QueueKind::Graphics)
        .read(import(graph, kGuidanceUpload), Access::TransferRead)
        .write(import(graph, kGuidance), Access::TransferWrite)
        .record(&record_copy, &guidance_upload_);
    surfaces_uploaded_ = false;
    (void)declare_resolve(graph, true);
    declare_denoiser(graph, diffuse, specular);
    declare_readbacks(graph);
    history_valid_ = true;
    probe_history_valid_ = settings_.gather == gi::GiGather::ScreenProbes;
    return graph.status();
}

// --- Recording -----------------------------------------------------------------------------------

Expected<rhi::DescriptorSetHandle, Error> GpuScreenResolve::transient_set(
    const PassContext& context, const Step& step) noexcept {
    rhi::DescriptorWrite writes[kDenoiseBindings] = {};
    u32 count = 0;
    Layout layout = kDenoiseLayout;
    switch (step.pipeline) {
        case kUnpack:
            layout = kSurfaceLayout;
            writes[0] = buffer_write(0, constants());
            writes[1] = sampled_write(1, context.executor->view(step.depth));
            writes[2] = sampled_write(2, context.executor->view(step.normals));
            writes[3] = buffer_write(3, buffers_[kSurfaces]);
            writes[4] = buffer_write(4, buffers_[kGuidance]);
            count = kSurfaceBindings;
            break;
        case kResolve:
        case kResolveHardware:
        case kProbePlace:
        case kProbeRank:
        case kProbeSettle:
        case kProbeFilter:
        case kProbeTrace:
        case kProbeTraceNarrow:
        case kProbeTraceHardware:
        case kProbeTraceHardwareNarrow:
        case kProbeIntegrate:
        case kProbeIntegrateHardware:
            layout = kResolveLayout;
            writes[0] = buffer_write(0, constants());
            writes[1] = buffer_write(1, buffers_[kSurfaces]);
            writes[2] = buffer_write(2, buffers_[kNoisy]);
            writes[3] = buffer_write(3, buffers_[kProbes]);
            writes[4] = buffer_write(4, buffers_[kProbeSlots]);
            count = kResolveBindings;
            break;
        case kPublish:
            layout = kPublishLayout;
            writes[0] = buffer_write(0, constants());
            writes[1] = buffer_write(1, buffers_[final_in_b_ ? kFilterB : kFilterA]);
            writes[2] = buffer_write(2, buffers_[kSurfaces]);
            writes[3] = buffer_write(3, buffers_[kGuidance]);
            // Bound whether or not the flag asks for a copy — a set's every binding is written —
            // and with no copy kept, to a buffer the shader then never writes.
            writes[4] =
                buffer_write(4, buffers_[kPublished] ? buffers_[kPublished] : buffers_[kGuidance]);
            writes[5] = storage_write(5, context.executor->view(step.diffuse));
            writes[6] = storage_write(6, context.executor->view(step.specular));
            count = kPublishBindings;
            break;
        case kTemporal:
            layout = kTemporalLayout;
            writes[0] = buffer_write(0, constants());
            writes[1] = buffer_write(1, buffers_[kNoisy]);
            writes[2] = buffer_write(2, buffers_[kSources]);
            writes[3] = buffer_write(3, buffers_[kHistory]);
            writes[4] = buffer_write(4, buffers_[kFilterA]);
            // As the publish binds it: a buffer the shader never writes when no copy is kept.
            writes[5] =
                buffer_write(5, buffers_[kPublished] ? buffers_[kPublished] : buffers_[kGuidance]);
            writes[6] = storage_write(6, context.executor->view(step.diffuse));
            writes[7] = storage_write(7, context.executor->view(step.specular));
            count = kTemporalBindings;
            break;
        case kReproject:
        case kAccumulate:
        case kVariance:
        case kFilter:
        case kPipelineCount: {
            const Buffer order[kDenoiseBindings - 1] = {kSurfaces,  kNoisy,   kSources, kHistory,
                                                        kVariances, kFilterA, kFilterB};
            writes[0] = buffer_write(0, constants());
            for (u32 index = 0; index < kDenoiseBindings - 1; ++index) {
                writes[index + 1] = buffer_write(index + 1, buffers_[order[index]]);
            }
            count = kDenoiseBindings;
            break;
        }
    }
    Expected<rhi::DescriptorSetHandle, Error> set =
        device_->allocate_descriptor_set(layouts_[layout], true);
    if (!set) {
        return set;
    }
    if (Status written =
            device_->update_descriptor_set(*set, Span<const rhi::DescriptorWrite>(writes, count));
        !written) {
        return make_unexpected(written.error());
    }
    return set;
}

void GpuScreenResolve::record_step(const PassContext& context, void* user) noexcept {
    const auto* step = static_cast<const Step*>(user);
    GpuScreenResolve& self = *step->self;
    rhi::CommandBuffer& commands = *context.commands;
    const bool timed = self.timing_ && self.timer_.created();
    if (timed && step->first) {
        self.timer_.reset(commands);
        self.timer_.stamp(commands, 0);
        if (step->pipeline != kUnpack) {
            // No unpack this frame: its interval is empty.
            self.timer_.stamp(commands, 1);
        }
    }
    for (u32 empty = 0; timed && empty < step->empty_before; ++empty) {
        self.timer_.stamp(commands, step->stamp - step->empty_before + empty);
    }
    Expected<rhi::DescriptorSetHandle, Error> set = self.transient_set(context, *step);
    if (!set) {
        return;
    }
    commands.bind_compute_pipeline(self.pipelines_[step->pipeline]);
    switch (step->pipeline) {
        case kUnpack:
            commands.bind_descriptor_sets(self.surface_pipeline_layout_, 0,
                                          Span<const rhi::DescriptorSetHandle>(&*set, 1));
            commands.dispatch(tile_groups(self.desc_.width), tile_groups(self.desc_.height), 1);
            break;
        case kPublish:
            commands.bind_descriptor_sets(self.publish_pipeline_layout_, 0,
                                          Span<const rhi::DescriptorSetHandle>(&*set, 1));
            commands.dispatch(tile_groups(self.desc_.width), tile_groups(self.desc_.height), 1);
            break;
        case kTemporal:
            commands.bind_descriptor_sets(self.temporal_pipeline_layout_, 0,
                                          Span<const rhi::DescriptorSetHandle>(&*set, 1));
            commands.dispatch(tile_groups(self.grid_width_), tile_groups(self.grid_height_), 1);
            break;
        case kResolve:
        case kResolveHardware:
        case kProbePlace:
        case kProbeRank:
        case kProbeSettle:
        case kProbeFilter:
        case kProbeTrace:
        case kProbeTraceNarrow:
        case kProbeTraceHardware:
        case kProbeTraceHardwareNarrow:
        case kProbeIntegrate:
        case kProbeIntegrateHardware: {
            const bool hardware = step->pipeline == kResolveHardware ||
                                  step->pipeline == kProbeTraceHardware ||
                                  step->pipeline == kProbeTraceHardwareNarrow ||
                                  step->pipeline == kProbeIntegrateHardware;
            const rhi::PipelineLayoutHandle layout =
                hardware ? self.resolve_hardware_pipeline_layout_ : self.resolve_pipeline_layout_;
            const rhi::DescriptorSetHandle sets[4] = {self.cache_->scene_->set_,
                                                      self.cache_->probe_set_, *set,
                                                      self.cache_->hardware_set_};
            commands.bind_descriptor_sets(
                layout, 0, Span<const rhi::DescriptorSetHandle>(sets, hardware ? 4U : 3U));
            const GpuGiScene::Dispatch dispatch{step->count, self.words_[kWordFrame], {0, 0}};
            commands.push_constants(
                layout, rhi::ShaderStage::Compute, 0,
                Span<const u8>(reinterpret_cast<const u8*>(&dispatch), sizeof(dispatch)));
            // A probe's trace is one workgroup, a lane a ray; everything else a thread an item.
            const bool per_group = step->pipeline == kProbeTrace ||
                                   step->pipeline == kProbeTraceNarrow ||
                                   step->pipeline == kProbeTraceHardware ||
                                   step->pipeline == kProbeTraceHardwareNarrow;
            commands.dispatch(per_group ? std::max(step->count, 1U) : linear_groups(step->count), 1,
                              1);
            break;
        }
        case kReproject:
        case kAccumulate:
        case kVariance:
        case kFilter:
        case kPipelineCount: {
            commands.bind_descriptor_sets(self.denoise_pipeline_layout_, 0,
                                          Span<const rhi::DescriptorSetHandle>(&*set, 1));
            const DenoisePush push{step->count, step->pass, step->direction, 0};
            commands.push_constants(
                self.denoise_pipeline_layout_, rhi::ShaderStage::Compute, 0,
                Span<const u8>(reinterpret_cast<const u8*>(&push), sizeof(push)));
            commands.dispatch(linear_groups(step->count), 1, 1);
            break;
        }
    }
    if (timed && step->stamp < kStamps) {
        self.timer_.stamp(commands, step->stamp);
        for (u32 empty = 1; empty <= step->empty_after; ++empty) {
            self.timer_.stamp(commands, step->stamp + empty);
        }
        if (step->stamp + step->empty_after + 1U == kStamps) {
            self.timer_.complete();
        }
    }
}

void GpuScreenResolve::record_copy(const PassContext& context, void* user) noexcept {
    const auto* copy = static_cast<const Copy*>(user);
    const rhi::BufferCopy region{copy->offset, copy->target_offset, copy->bytes};
    context.commands->copy_buffer(copy->self->buffers_[copy->source],
                                  copy->self->buffers_[copy->destination],
                                  Span<const rhi::BufferCopy>(&region, 1));
}

GpuResolveTimes GpuScreenResolve::last_times() const noexcept {
    GpuResolveTimes times;
    u64 stamps[kStamps] = {};
    if (!timer_.read(Span<u64>(stamps, kStamps))) {
        return times;
    }
    times.unpack_ms = stamp_ms(stamps, 0, 1);
    times.reproject_ms = stamp_ms(stamps, 1, 2);
    times.probe_place_ms = stamp_ms(stamps, 2, 3);
    times.probe_trace_ms = stamp_ms(stamps, 3, 4);
    times.probe_filter_ms = stamp_ms(stamps, 4, 5);
    times.integrate_ms = stamp_ms(stamps, 5, 6);
    times.resolve_ms = stamp_ms(stamps, 2, 6);
    times.accumulate_ms = stamp_ms(stamps, 6, 7);
    times.variance_ms = stamp_ms(stamps, 7, 8);
    times.filter_ms = stamp_ms(stamps, 8, 9);
    times.publish_ms = stamp_ms(stamps, 9, 10);
    times.total_ms = stamp_ms(stamps, 0, 10);
    times.valid = true;
    return times;
}

// --- Readback ------------------------------------------------------------------------------------

Status GpuScreenResolve::read_back_noisy(Span<Vec3> diffuse, Span<Vec3> specular) const noexcept {
    const usize pixels = static_cast<usize>(grid_width_) * grid_height_;
    const auto* data =
        desc_.readback
            ? static_cast<const f32*>(device_->buffer_mapped_pointer(buffers_[kNoisyHost]))
            : nullptr;
    if (data == nullptr || diffuse.size() != pixels || specular.size() != pixels) {
        return fail(ErrorCode::InvalidArgument,
                    "read_back_noisy needs `readback` and one entry a pixel for each signal");
    }
    for (usize index = 0; index < pixels; ++index) {
        const f32* d = data + (index * 8U);
        diffuse[index] = Vec3{d[0], d[1], d[2]};
        specular[index] = Vec3{d[4], d[5], d[6]};
    }
    return ok();
}

Status GpuScreenResolve::read_back_denoised(Span<Vec3> diffuse,
                                            Span<Vec3> specular) const noexcept {
    const usize pixels = static_cast<usize>(grid_width_) * grid_height_;
    const auto* data =
        desc_.readback
            ? static_cast<const f32*>(device_->buffer_mapped_pointer(buffers_[kFinalHost]))
            : nullptr;
    if (data == nullptr || diffuse.size() != pixels || specular.size() != pixels) {
        return fail(ErrorCode::InvalidArgument,
                    "read_back_denoised needs `readback` and one entry a pixel for each signal");
    }
    for (usize index = 0; index < pixels; ++index) {
        const f32* d = data + (index * 4U);
        const f32* s = data + ((pixels + index) * 4U);
        diffuse[index] = Vec3{d[0], d[1], d[2]};
        specular[index] = Vec3{s[0], s[1], s[2]};
    }
    return ok();
}

Status GpuScreenResolve::read_back_history(Span<i32> source, Span<f32> confidence) const noexcept {
    const usize pixels = static_cast<usize>(grid_width_) * grid_height_;
    const auto* data =
        desc_.readback
            ? static_cast<const u32*>(device_->buffer_mapped_pointer(buffers_[kSourcesHost]))
            : nullptr;
    if (data == nullptr || source.size() != pixels || confidence.size() != pixels) {
        return fail(ErrorCode::InvalidArgument,
                    "read_back_history needs `readback` and one entry a pixel");
    }
    for (usize index = 0; index < pixels; ++index) {
        i32 landing = 0;
        f32 trust = 0.0F;
        std::memcpy(&landing, &data[index * 2U], sizeof(landing));
        std::memcpy(&trust, &data[(index * 2U) + 1U], sizeof(trust));
        source[index] = landing;
        confidence[index] = trust;
    }
    return ok();
}

Status GpuScreenResolve::read_back_surfaces(Span<Vec3> position, Span<f32> depth, Span<Vec3> normal,
                                            Span<f32> roughness) const noexcept {
    const usize pixels = static_cast<usize>(grid_width_) * grid_height_;
    const auto* data =
        desc_.readback
            ? static_cast<const f32*>(device_->buffer_mapped_pointer(buffers_[kSurfacesHost]))
            : nullptr;
    if (data == nullptr || position.size() != pixels || depth.size() != pixels ||
        normal.size() != pixels || roughness.size() != pixels) {
        return fail(ErrorCode::InvalidArgument,
                    "read_back_surfaces needs `readback` and one entry a pixel");
    }
    for (usize index = 0; index < pixels; ++index) {
        const f32* record = data + (index * 8U);
        position[index] = Vec3{record[0], record[1], record[2]};
        depth[index] = record[3];
        normal[index] = Vec3{record[4], record[5], record[6]};
        roughness[index] = record[7];
    }
    return ok();
}

Status GpuScreenResolve::read_back_published(Span<Vec3> diffuse,
                                             Span<Vec3> specular) const noexcept {
    const usize pixels = static_cast<usize>(desc_.width) * desc_.height;
    const auto* data =
        desc_.readback
            ? static_cast<const f32*>(device_->buffer_mapped_pointer(buffers_[kPublishedHost]))
            : nullptr;
    if (data == nullptr || diffuse.size() != pixels || specular.size() != pixels) {
        return fail(ErrorCode::InvalidArgument,
                    "read_back_published needs `readback` and one entry a frame pixel");
    }
    for (usize index = 0; index < pixels; ++index) {
        const f32* d = data + (index * 4U);
        const f32* s = data + ((pixels + index) * 4U);
        diffuse[index] = Vec3{d[0], d[1], d[2]};
        specular[index] = Vec3{s[0], s[1], s[2]};
    }
    return ok();
}

Expected<u32, Error> GpuScreenResolve::read_back_probes(Span<gi::ScreenProbe> records,
                                                        Span<u32> slots) const noexcept {
    const u32 count = probe_layout_.records();
    const u32 cells = probe_layout_.cell_count();
    const auto* data =
        desc_.readback
            ? static_cast<const f32*>(device_->buffer_mapped_pointer(buffers_[kProbesHost]))
            : nullptr;
    const auto* table =
        desc_.readback
            ? static_cast<const u32*>(device_->buffer_mapped_pointer(buffers_[kProbeSlotsHost]))
            : nullptr;
    if (data == nullptr || table == nullptr || records.size() != count || slots.size() != cells) {
        return fail(ErrorCode::InvalidArgument,
                    "read_back_probes needs `readback`, a record a probe slot and an entry a "
                    "half-tile cell");
    }
    for (u32 index = 0; index < count; ++index) {
        const f32* record = data + (static_cast<usize>(index) * kProbeRecordVec4s * 4U);
        gi::ScreenProbe& probe = records[index];
        probe.position = Vec3{record[0], record[1], record[2]};
        probe.depth = record[3];
        probe.normal = Vec3{record[4], record[5], record[6]};
        std::memcpy(&probe.id, &record[7], sizeof(probe.id));
        const f32* values = record + 8;
        for (usize k = 0; k < gi::kScreenProbeCoefficients; ++k) {
            probe.coefficients[k] =
                Vec3{values[k * 3U], values[(k * 3U) + 1U], values[(k * 3U) + 2U]};
        }
        probe.history = values[27];
        probe.cache = Vec3{record[36], record[37], record[38]};
        probe.cache_confidence = record[39];
        probe.openness = record[40];
        const f32* filtered = record + (kProbeFilteredVec4 * 4U);
        for (usize k = 0; k < gi::kScreenProbeCoefficients; ++k) {
            probe.filtered[k] =
                Vec3{filtered[k * 3U], filtered[(k * 3U) + 1U], filtered[(k * 3U) + 2U]};
        }
    }
    const usize first = kProbeSlotHead + (static_cast<usize>(slot_) * cells);
    for (u32 cell = 0; cell < cells; ++cell) {
        slots[cell] = table[first + cell];
    }
    return std::min(table[slot_], probe_layout_.capacity);
}

}  // namespace cy::rendering::gi_gpu
