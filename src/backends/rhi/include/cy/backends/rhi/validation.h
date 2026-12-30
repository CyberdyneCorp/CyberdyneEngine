#pragma once
// Creation-time validation of the RHI's hard limits. Task 2.1.1.
//
// `rhi-and-render-graph`, "Descriptor exceeds a limit": creation SHALL fail "with a diagnostic
// naming the limit, at creation time rather than at draw time". The rule is the same for every
// limit and every backend, so the checks live here and each backend calls them before it touches
// its own API. A backend that wrote its own copy would eventually have a different opinion about
// what kMaxPushConstantBytes means, and the difference would show up as a pipeline that works on
// one platform.
//
// Every function returns a cy::Status whose message names the limit, the requested value and the
// ceiling — because "too many descriptor sets" is a diagnostic the reader has to go and measure,
// and "9 descriptor sets; the engine's limit is 8" is one they can act on.
//
// The messages are built into a caller-supplied buffer rather than allocated: cy::Error carries a
// `const char*` that it does not own, and an engine with -fno-exceptions and no allocator on the
// failure path has nowhere else to put the text.

#include <cy/backends/rhi/access.h>
#include <cy/backends/rhi/pipeline.h>
#include <cy/backends/rhi/resources.h>
#include <cy/backends/rhi/types.h>
#include <cy/core/base/diagnostic_sink.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>

namespace cy::rhi {

/// Storage for one diagnostic. Lives on the caller's stack for the duration of the create call,
/// which is exactly as long as the Error it fills is looked at.
struct ValidationMessage {
    char text[256] = {};

    /// `printf`-shaped. Returns `text`, so a caller writes
    /// `return fail(ErrorCode::InvalidArgument, message.format("..."));`
    // NOLINTNEXTLINE(cert-dcl50-cpp) — a diagnostic sink is variadic by nature; see .clang-tidy.
    const char* format(const char* pattern, ...) noexcept CY_PRINTF_FORMAT(2, 3);
};

/// Every limit check a backend must make before creating the thing. Each is independent so that a
/// backend can report the first failure rather than a list, which is what a caller can act on.
[[nodiscard]] Status validate_buffer(const BufferDescription& desc,
                                     ValidationMessage& message) noexcept;
/// Takes the whole DeviceCapabilities rather than just its limits, because a texture is checked
/// against WHAT THE DEVICE SUPPORTS FOR ITS FORMAT as well as against how big it may be — Metal
/// gap 7. A depth-stencil target in a format the device does not report support for is refused
/// here, naming `select_depth_stencil_format`, rather than substituted quietly by a backend.
[[nodiscard]] Status validate_texture(const TextureDescription& desc,
                                      const DeviceCapabilities& caps,
                                      ValidationMessage& message) noexcept;
[[nodiscard]] Status validate_texture_view(const TextureViewDescription& desc,
                                           const TextureDescription& texture,
                                           ValidationMessage& message) noexcept;
[[nodiscard]] Status validate_sampler(const SamplerDescription& desc, const DeviceLimits& limits,
                                      ValidationMessage& message) noexcept;
/// THE ONE PLACE A SHADER MODULE'S FORM IS CHECKED — Metal gap 1.
///
/// Written once and called by every backend rather than once per backend, because the rule is
/// about the INTERFACE and not about any device: exactly one of `spirv` and `native` is supplied,
/// and a `native` blob must be in the form the device said it consumes. Two backends checking this
/// separately is two chances to disagree, and the third and fourth backends would each add one.
///
/// `caps` is the device's own capabilities, so this takes no device and a test can put any
/// hypothetical device — a Metal one wanting MSL, a D3D12 one wanting DXIL — in front of it on a
/// machine that can create neither.
[[nodiscard]] Status validate_shader_module(const ShaderModuleDescription& desc,
                                            const DeviceCapabilities& caps,
                                            ValidationMessage& message) noexcept;
/// Select exactly one payload from a checked-in multi-target bundle. Missing target data is an
/// engine packaging error and is reported before a backend or driver sees the module.
[[nodiscard]] Expected<ShaderModuleDescription, Error> select_shader_module(
    const ShaderModuleBundle& bundle, ShaderFormat format, const char* name, ShaderStage stage,
    ValidationMessage& message) noexcept;
[[nodiscard]] Status validate_pipeline_layout(const PipelineLayoutDescription& desc,
                                              ValidationMessage& message) noexcept;

/// The texture dimensions a descriptor set layout declares, as a backend keeps them to check the
/// writes to its sets. Only what is not 2D is stored.
class DescriptorDimensions {
public:
    static constexpr u32 kCapacity = 8;

    [[nodiscard]] Status declare(const DescriptorSetLayoutDescription& desc,
                                 ValidationMessage& message) noexcept;
    /// Whether a view of `view` dimension may be written to `binding`.
    [[nodiscard]] Status check(u32 binding, TextureDimension view,
                               ValidationMessage& message) const noexcept;

private:
    struct Entry {
        u32 binding = 0;
        TextureDimension dimension = TextureDimension::Texture2D;
    };
    Entry entries_[kCapacity] = {};
    u32 count_ = 0;
};

[[nodiscard]] Status validate_graphics_pipeline(const GraphicsPipelineDescription& desc,
                                                ValidationMessage& message) noexcept;
[[nodiscard]] Status validate_device_limits(const DeviceLimits& limits,
                                            ValidationMessage& message) noexcept;

/// Resolve a "count of 0 means all remaining" range against an image. Every caller that tracks or
/// records a subresource range goes through this, so the sentinel exists in exactly one place.
[[nodiscard]] SubresourceRange resolve_range(const SubresourceRange& range, u16 mip_levels,
                                             u16 array_layers) noexcept;

/// Whether an intent is legal against a resource of this kind. Checked when a pass declares a use,
/// so that "you cannot sample a buffer" names the pass rather than surfacing as a barrier with an
/// undefined layout.
[[nodiscard]] bool access_valid_for(Access access, bool is_image) noexcept;

}  // namespace cy::rhi
