// The limit checks, one per creation call. Task 2.1.1.

#include <cy/backends/rhi/validation.h>

#include <cstdarg>
#include <cstdio>

namespace cy::rhi {

// NOLINTNEXTLINE(cert-dcl50-cpp)
const char* ValidationMessage::format(const char* pattern, ...) noexcept {
    va_list arguments;
    va_start(arguments, pattern);
    const int written = std::vsnprintf(text, sizeof(text), pattern, arguments);
    va_end(arguments);
    if (written < 0) {
        text[0] = '\0';
    }
    return text;
}

Status validate_buffer(const BufferDescription& desc, ValidationMessage& message) noexcept {
    if (desc.size == 0) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("buffer '%s': a size of zero has no address a caller may read",
                                   desc.name));
    }
    if (desc.usage == BufferUsage::None) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("buffer '%s': no usage declared. A backend bakes usage into the "
                                   "allocation, so it cannot be inferred later",
                                   desc.name));
    }
    if (desc.memory == MemoryUse::Readback &&
        !has_usage(desc.usage, BufferUsage::TransferDestination)) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("buffer '%s': a readback buffer must declare "
                                   "BufferUsage::TransferDestination — nothing else can fill it",
                                   desc.name));
    }
    return ok();
}

Status validate_texture(const TextureDescription& desc, const DeviceCapabilities& caps,
                        ValidationMessage& message) noexcept {
    const DeviceLimits& limits = caps.limits();
    if (desc.format == Format::Undefined) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("texture '%s': Format::Undefined", desc.name));
    }
    if (desc.extent.width == 0 || desc.extent.height == 0 || desc.extent.depth == 0) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("texture '%s': extent %ux%ux%u has a zero dimension", desc.name,
                                   desc.extent.width, desc.extent.height, desc.extent.depth));
    }
    if (desc.mip_levels == 0 || desc.array_layers == 0) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("texture '%s': %u mips and %u layers; both are at least 1",
                                   desc.name, desc.mip_levels, desc.array_layers));
    }
    if (desc.usage == TextureUsage::None) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("texture '%s': no usage declared", desc.name));
    }
    if (limits.max_texture_dimension_2d != 0 &&
        (desc.extent.width > limits.max_texture_dimension_2d ||
         desc.extent.height > limits.max_texture_dimension_2d)) {
        return fail(ErrorCode::OutOfRange,
                    message.format("texture '%s': %ux%u exceeds the device's maximum 2D dimension "
                                   "of %u",
                                   desc.name, desc.extent.width, desc.extent.height,
                                   limits.max_texture_dimension_2d));
    }
    if (limits.max_texture_array_layers != 0 &&
        desc.array_layers > limits.max_texture_array_layers) {
        return fail(ErrorCode::OutOfRange,
                    message.format("texture '%s': %u array layers exceeds the device's maximum of "
                                   "%u",
                                   desc.name, desc.array_layers, limits.max_texture_array_layers));
    }
    if (format_is_depth_stencil(desc.format) &&
        has_usage(desc.usage, TextureUsage::ColorAttachment)) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("texture '%s': %s is a depth format and cannot be a colour "
                                   "attachment",
                                   desc.name, format_name(desc.format)));
    }
    // METAL GAP 7, AS A REFUSAL RATHER THAN A SUBSTITUTION. A depth-stencil target whose format
    // this device does not report support for is refused NAMING the format and the call that picks
    // a substitute, because the alternative — a backend quietly swapping in something of a
    // different precision and a different footprint — is a decision the engine never sees.
    // `MTLPixelFormatDepth24Unorm_Stencil8` is the case this exists for: it is in Metal's
    // enumeration and unsupported on every Apple GPU.
    if (has_usage(desc.usage, TextureUsage::DepthStencilAttachment) &&
        !has_feature(caps.format_features(desc.format), FormatFeature::DepthStencilAttachment)) {
        return fail(ErrorCode::Unsupported,
                    message.format("texture '%s': this device does not support %s as a "
                                   "depth-stencil attachment. Ask "
                                   "rhi::select_depth_stencil_format() what it does support — the "
                                   "engine picks the substitute, not the backend",
                                   desc.name, format_name(desc.format)));
    }
    return ok();
}

Status validate_texture_view(const TextureViewDescription& desc, const TextureDescription& texture,
                             ValidationMessage& message) noexcept {
    const SubresourceRange range =
        resolve_range(desc.range, texture.mip_levels, texture.array_layers);
    if (range.mip_count == 0 || range.layer_count == 0) {
        return fail(
            ErrorCode::InvalidArgument,
            message.format("view '%s': selects no subresources of '%s'", desc.name, texture.name));
    }
    if (static_cast<u32>(range.base_mip) + range.mip_count > texture.mip_levels) {
        return fail(ErrorCode::OutOfRange,
                    message.format("view '%s': mips [%u, %u) of '%s', which has %u", desc.name,
                                   range.base_mip, range.base_mip + range.mip_count, texture.name,
                                   texture.mip_levels));
    }
    if (static_cast<u32>(range.base_layer) + range.layer_count > texture.array_layers) {
        return fail(ErrorCode::OutOfRange,
                    message.format("view '%s': layers [%u, %u) of '%s', which has %u", desc.name,
                                   range.base_layer, range.base_layer + range.layer_count,
                                   texture.name, texture.array_layers));
    }
    return ok();
}

Status validate_sampler(const SamplerDescription& desc, const DeviceLimits& limits,
                        ValidationMessage& message) noexcept {
    if (desc.max_anisotropy > limits.max_sampler_anisotropy) {
        return fail(ErrorCode::OutOfRange,
                    message.format("sampler '%s': %.1f anisotropy exceeds the device's maximum of "
                                   "%.1f",
                                   desc.name, static_cast<double>(desc.max_anisotropy),
                                   static_cast<double>(limits.max_sampler_anisotropy)));
    }
    if (desc.min_lod > desc.max_lod) {
        return fail(
            ErrorCode::InvalidArgument,
            message.format("sampler '%s': min_lod %.1f is above max_lod %.1f", desc.name,
                           static_cast<double>(desc.min_lod), static_cast<double>(desc.max_lod)));
    }
    return ok();
}

Status validate_shader_module(const ShaderModuleDescription& desc, const DeviceCapabilities& caps,
                              ValidationMessage& message) noexcept {
    const bool has_spirv = !desc.spirv.empty();
    const bool has_native = !desc.native.empty();
    if (!has_spirv && !has_native) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("shader module '%s': no code. Supply SPIR-V through `spirv`, or "
                                   "this device's own form (%s) through `native`",
                                   desc.name, shader_format_name(caps.native_shader_format())));
    }
    if (has_spirv && has_native) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("shader module '%s': both `spirv` and `native` are set, and a "
                                   "module is one program. Supply exactly one",
                                   desc.name));
    }
    if (has_spirv) {
        // 0x07230203 is SPIR-V's magic number. Checked here rather than in a backend so that a
        // Slang output which never made it through the back end is rejected in continuous
        // integration, on the null backend, rather than on the one machine with a GPU.
        if (desc.spirv[0] != 0x07230203U) {
            return fail(ErrorCode::InvalidArgument,
                        message.format("shader module '%s': the first word is 0x%08x, not SPIR-V's "
                                       "magic number 0x07230203",
                                       desc.name, desc.spirv[0]));
        }
        // A device whose native form is NOT SPIR-V is still handed SPIR-V here, and that is not an
        // error: SPIR-V is the engine's interchange form and such a device translates it. What the
        // interface owes that device is somewhere to be given the translated result, which is what
        // `native` is, and NOT a refusal of the form every cook already produces.
        return ok();
    }
    if (desc.native_format == ShaderFormat::Spirv) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("shader module '%s': SPIR-V travels in `spirv`, as words. "
                                   "`native` is for the form SPIR-V is NOT",
                                   desc.name));
    }
    if (desc.native_format != caps.native_shader_format()) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("shader module '%s': `native` holds %s and this device consumes "
                                   "%s. A cook that produced the wrong form is a configuration "
                                   "error, not a driver one",
                                   desc.name, shader_format_name(desc.native_format),
                                   shader_format_name(caps.native_shader_format())));
    }
    return ok();
}

Expected<ShaderModuleDescription, Error> select_shader_module(const ShaderModuleBundle& bundle,
                                                              ShaderFormat format, const char* name,
                                                              ShaderStage stage,
                                                              ValidationMessage& message) noexcept {
    ShaderModuleDescription selected;
    selected.name = name;
    selected.stage = stage;
    switch (format) {
        case ShaderFormat::Spirv:
            selected.spirv = bundle.spirv;
            selected.entry_point = bundle.spirv_entry_point;
            break;
        case ShaderFormat::Msl:
            selected.native = bundle.msl;
            selected.native_format = ShaderFormat::Msl;
            selected.entry_point = bundle.msl_entry_point;
            break;
        case ShaderFormat::MetalLibrary:
            selected.native = bundle.metal_library;
            selected.native_format = ShaderFormat::MetalLibrary;
            selected.entry_point = bundle.metal_library_entry_point;
            break;
        case ShaderFormat::Dxil:
            selected.native = bundle.dxil;
            selected.native_format = ShaderFormat::Dxil;
            selected.entry_point = bundle.dxil_entry_point;
            break;
        case ShaderFormat::Count:
            return fail(ErrorCode::InvalidArgument,
                        message.format("shader module '%s': invalid native shader format", name));
    }
    if (selected.spirv.empty() && selected.native.empty()) {
        return fail(ErrorCode::Unsupported,
                    message.format("shader module '%s': package has no %s artefact", name,
                                   shader_format_name(format)));
    }
    return selected;
}

Status validate_pipeline_layout(const PipelineLayoutDescription& desc,
                                ValidationMessage& message) noexcept {
    if (desc.set_layouts.size() > kMaxDescriptorSets) {
        return fail(ErrorCode::OutOfRange,
                    message.format("pipeline layout '%s': %zu descriptor sets; the engine's limit "
                                   "is %u simultaneously bound sets",
                                   desc.name, desc.set_layouts.size(), kMaxDescriptorSets));
    }
    u32 push_constant_end = 0;
    for (const PushConstantRange& range : desc.push_constants) {
        push_constant_end = push_constant_end > range.offset + range.size
                                ? push_constant_end
                                : range.offset + range.size;
    }
    if (push_constant_end > kMaxPushConstantBytes) {
        return fail(ErrorCode::OutOfRange,
                    message.format("pipeline layout '%s': push constants reach %u bytes; the "
                                   "engine's limit is %u",
                                   desc.name, push_constant_end, kMaxPushConstantBytes));
    }
    return ok();
}

namespace {

[[nodiscard]] const char* dimension_name(TextureDimension dimension) noexcept {
    switch (dimension) {
        case TextureDimension::Texture1D:
            return "1D";
        case TextureDimension::Texture2D:
            return "2D";
        case TextureDimension::Texture3D:
            return "3D";
        case TextureDimension::Cube:
            return "cube";
    }
    return "unknown";
}

}  // namespace

Status DescriptorDimensions::declare(const DescriptorSetLayoutDescription& desc,
                                     ValidationMessage& message) noexcept {
    count_ = 0;
    for (const DescriptorBinding& binding : desc.bindings) {
        if (binding.dimension == TextureDimension::Texture2D) {
            continue;
        }
        if (count_ == kCapacity) {
            return fail(ErrorCode::OutOfRange,
                        message.format("descriptor set layout '%s': more than %u bindings are of "
                                       "textures that are not 2D",
                                       desc.name, kCapacity));
        }
        entries_[count_++] = Entry{binding.binding, binding.dimension};
    }
    return ok();
}

Status DescriptorDimensions::check(u32 binding, TextureDimension view,
                                   ValidationMessage& message) const noexcept {
    TextureDimension declared = TextureDimension::Texture2D;
    for (u32 index = 0; index < count_; ++index) {
        if (entries_[index].binding == binding) {
            declared = entries_[index].dimension;
        }
    }
    if (declared == view) {
        return ok();
    }
    return fail(ErrorCode::InvalidArgument,
                message.format("descriptor write: binding %u is declared %s and the view is %s; "
                               "say so in DescriptorBinding::dimension",
                               binding, dimension_name(declared), dimension_name(view)));
}

Status validate_graphics_pipeline(const GraphicsPipelineDescription& desc,
                                  ValidationMessage& message) noexcept {
    if (desc.vertex_attributes.size() > kMaxVertexAttributes) {
        return fail(ErrorCode::OutOfRange,
                    message.format("pipeline '%s': %zu vertex attributes; the engine's limit is %u",
                                   desc.name, desc.vertex_attributes.size(), kMaxVertexAttributes));
    }
    if (desc.color_attachments.size() > kMaxColorAttachments) {
        return fail(ErrorCode::OutOfRange,
                    message.format("pipeline '%s': %zu colour attachments; the engine's limit is "
                                   "%u",
                                   desc.name, desc.color_attachments.size(), kMaxColorAttachments));
    }
    if (desc.layout.is_null()) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("pipeline '%s': no pipeline layout", desc.name));
    }
    if (desc.vertex_shader.is_null()) {
        return fail(ErrorCode::InvalidArgument,
                    message.format("pipeline '%s': no vertex shader", desc.name));
    }
    return ok();
}

Status validate_device_limits(const DeviceLimits& limits, ValidationMessage& message) noexcept {
    // The engine's hard limits are a portability contract. A device that cannot meet them is
    // refused here, once, rather than discovered a pipeline at a time six months later.
    if (limits.max_bound_descriptor_sets < kMaxDescriptorSets) {
        return fail(ErrorCode::Unsupported,
                    message.format("the device binds at most %u descriptor sets; the engine "
                                   "requires %u",
                                   limits.max_bound_descriptor_sets, kMaxDescriptorSets));
    }
    if (limits.max_push_constant_bytes < kMaxPushConstantBytes) {
        return fail(ErrorCode::Unsupported,
                    message.format("the device offers %u push-constant bytes; the engine requires "
                                   "%u",
                                   limits.max_push_constant_bytes, kMaxPushConstantBytes));
    }
    if (limits.max_vertex_attributes < kMaxVertexAttributes) {
        return fail(ErrorCode::Unsupported,
                    message.format("the device offers %u vertex attributes; the engine requires %u",
                                   limits.max_vertex_attributes, kMaxVertexAttributes));
    }
    if (limits.max_color_attachments < kMaxColorAttachments) {
        return fail(ErrorCode::Unsupported,
                    message.format("the device offers %u colour attachments; the engine requires "
                                   "%u",
                                   limits.max_color_attachments, kMaxColorAttachments));
    }
    return ok();
}

SubresourceRange resolve_range(const SubresourceRange& range, u16 mip_levels,
                               u16 array_layers) noexcept {
    SubresourceRange out = range;
    if (out.mip_count == 0) {
        out.mip_count = out.base_mip < mip_levels ? static_cast<u16>(mip_levels - out.base_mip)
                                                  : static_cast<u16>(0);
    }
    if (out.layer_count == 0) {
        out.layer_count = out.base_layer < array_layers
                              ? static_cast<u16>(array_layers - out.base_layer)
                              : static_cast<u16>(0);
    }
    return out;
}

bool access_valid_for(Access access, bool is_image) noexcept {
    const AccessInfo& info = access_info(access);
    return is_image ? info.valid_for_image : info.valid_for_buffer;
}

}  // namespace cy::rhi
