// SPDX-License-Identifier: MIT
// Native Metal compiler evidence belongs to the integration tier: even a tiny MSL module invokes
// Apple's driver compiler and deliberately exceeds the one-millisecond unit-case budget.

#include <cy/test/test.h>

#include <cy/backends/rhi-metal/backend.h>
#include <cy/backends/rhi/backend.h>
#include <cy/core/memory/domain.h>
#include <cy/core/memory/system_allocator.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

namespace {

class Fixture {
public:
    Fixture() noexcept : allocator_(cy::system_allocator(cy::MemoryDomain::Gpu)) {
        (void)cy::rhi::metal::register_metal_backend();
        cy::rhi::DeviceDescription description;
        description.application_name = "integration.rhi_metal_shader";
        description.enable_validation = true;
        device_ = cy::rhi::create_device(allocator_, cy::rhi::metal::kMetalBackendName, description,
                                         selection_);
        if (device_) {
            // What Metal said of a shader or a pipeline that it refused.
            (*device_)->set_validation_callback(
                [](cy::rhi::ValidationSeverity, const char* message, void*) {
                    std::fprintf(stderr, "metal: %s\n", message != nullptr ? message : "");
                },
                nullptr);
        }
    }

    ~Fixture() {
        if (device_) {
            (void)(*device_)->wait_idle();
            cy::rhi::destroy_device(allocator_, *device_);
        }
    }

    [[nodiscard]] bool ok() const noexcept { return device_.has_value(); }
    [[nodiscard]] cy::rhi::Device& device() const noexcept { return **device_; }
    /// A device with no global texture table — argument buffers below tier 2, which is what the
    /// hosted macOS runner's "Apple Paravirtual device" has. It cannot make the argument encoders
    /// descriptor sets are built from, so the cases that need one skip on it and say so.
    [[nodiscard]] bool compatibility_path() const noexcept {
        return ok() && device().global_texture_table().is_null();
    }
    void report_skip(const char* what) const noexcept {
        std::fprintf(stderr,
                     "SKIPPED %s: '%s' is on the compatibility path, with no global texture "
                     "table\n",
                     what, device().capabilities().device_name());
    }

private:
    cy::Allocator& allocator_;
    cy::rhi::BackendSelection selection_{};
    cy::Expected<cy::rhi::Device*, cy::Error> device_ =
        cy::fail(cy::ErrorCode::Unavailable, "not created");
};

}  // namespace

CY_TEST_CASE("Metal compiles MSL and rejects a shader that the driver cannot compile") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    cy::rhi::Device& device = fixture.device();

    constexpr char source[] = R"msl(
#include <metal_stdlib>
using namespace metal;
vertex float4 metal_test_vertex(uint vertex_id [[vertex_id]]) {
    const float2 positions[3] = {float2(-1.0, -1.0), float2(3.0, -1.0), float2(-1.0, 3.0)};
    return float4(positions[vertex_id], 0.0, 1.0);
}
)msl";
    cy::rhi::ShaderModuleDescription description;
    description.name = "native MSL vertex module";
    description.stage = cy::rhi::ShaderStage::Vertex;
    description.native =
        cy::Span<const cy::u8>(reinterpret_cast<const cy::u8*>(source), sizeof(source) - 1);
    description.native_format = cy::rhi::ShaderFormat::Msl;
    description.entry_point = "metal_test_vertex";

    const auto shader = device.create_shader_module(description);
    CY_REQUIRE(shader);
    device.destroy_shader_module(*shader);

    constexpr char invalid_source[] = "vertex this is deliberately not valid MSL";
    description.name = "invalid native MSL";
    description.native = cy::Span<const cy::u8>(reinterpret_cast<const cy::u8*>(invalid_source),
                                                sizeof(invalid_source) - 1);
    const cy::u64 errors_before = device.statistics().validation_errors;
    CY_CHECK_FALSE(device.create_shader_module(description));
    CY_CHECK_EQ(device.statistics().validation_errors, errors_before + 1);
}

CY_TEST_CASE("Metal creates graphics and compute pipelines with function constants") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    cy::rhi::Device& device = fixture.device();

    constexpr char source[] = R"msl(
#include <metal_stdlib>
using namespace metal;
constant uint test_value [[function_constant(0)]];
vertex float4 pipeline_vertex(uint vertex_id [[vertex_id]]) {
    const float2 positions[3] = {float2(-1.0, -1.0), float2(3.0, -1.0), float2(-1.0, 3.0)};
    return float4(positions[vertex_id], 0.0, 1.0);
}
fragment float4 pipeline_fragment() {
    return float4(float(test_value) / 255.0, 0.25, 0.5, 1.0);
}
kernel void pipeline_compute(uint index [[thread_position_in_grid]]) {
    if (index == test_value) { return; }
}
)msl";
    const cy::Span<const cy::u8> bytes(reinterpret_cast<const cy::u8*>(source), sizeof(source) - 1);
    auto create_shader = [&](cy::rhi::ShaderStage stage, const char* entry) {
        cy::rhi::ShaderModuleDescription description;
        description.name = entry;
        description.stage = stage;
        description.native = bytes;
        description.native_format = cy::rhi::ShaderFormat::Msl;
        description.entry_point = entry;
        return device.create_shader_module(description);
    };

    const auto vertex = create_shader(cy::rhi::ShaderStage::Vertex, "pipeline_vertex");
    const auto fragment = create_shader(cy::rhi::ShaderStage::Fragment, "pipeline_fragment");
    const auto compute = create_shader(cy::rhi::ShaderStage::Compute, "pipeline_compute");
    CY_REQUIRE(vertex);
    CY_REQUIRE(fragment);
    CY_REQUIRE(compute);

    cy::rhi::PipelineLayoutDescription layout_description;
    layout_description.name = "native empty layout";
    const auto layout = device.create_pipeline_layout(layout_description);
    CY_REQUIRE(layout);

    const cy::rhi::SpecializationConstant specialization{.id = 0, .value = 64};
    const cy::rhi::ColorAttachmentState color{.format = cy::rhi::Format::Rgba8Unorm};
    cy::rhi::GraphicsPipelineDescription graphics_description;
    graphics_description.name = "native graphics pipeline";
    graphics_description.layout = *layout;
    graphics_description.vertex_shader = *vertex;
    graphics_description.fragment_shader = *fragment;
    graphics_description.specialization = {&specialization, 1};
    graphics_description.color_attachments = {&color, 1};
    const auto graphics = device.create_graphics_pipeline(graphics_description);
    CY_REQUIRE(graphics);

    cy::rhi::ComputePipelineDescription compute_description;
    compute_description.name = "native compute pipeline";
    compute_description.layout = *layout;
    compute_description.shader = *compute;
    compute_description.specialization = {&specialization, 1};
    const auto compute_pipeline = device.create_compute_pipeline(compute_description);
    CY_REQUIRE(compute_pipeline);
    CY_CHECK_EQ(device.statistics().pipeline_cache_misses, 2U);

    constexpr char cache_path[] = "/tmp/cy-m11d5-metal-pipelines.bin";
    (void)std::remove(cache_path);
    CY_REQUIRE(device.save_pipeline_cache(cache_path));
    CY_REQUIRE(device.load_pipeline_cache(cache_path));
    const auto warm_graphics = device.create_graphics_pipeline(graphics_description);
    const auto warm_compute = device.create_compute_pipeline(compute_description);
    CY_REQUIRE(warm_graphics);
    CY_REQUIRE(warm_compute);
    CY_CHECK_EQ(device.statistics().pipeline_cache_hits, 2U);
    device.destroy_compute_pipeline(*warm_compute);
    device.destroy_graphics_pipeline(*warm_graphics);
    (void)std::remove(cache_path);

    device.destroy_compute_pipeline(*compute_pipeline);
    device.destroy_graphics_pipeline(*graphics);
    device.destroy_pipeline_layout(*layout);
    device.destroy_shader_module(*compute);
    device.destroy_shader_module(*fragment);
    device.destroy_shader_module(*vertex);
}

CY_TEST_CASE("Metal draws a native triangle and reads the rendered pixel back") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    cy::rhi::Device& device = fixture.device();

    constexpr char source[] = R"msl(
#include <metal_stdlib>
using namespace metal;
vertex float4 readback_vertex(uint vertex_id [[vertex_id]]) {
    const float2 positions[3] = {float2(-1.0, -1.0), float2(3.0, -1.0), float2(-1.0, 3.0)};
    return float4(positions[vertex_id], 0.0, 1.0);
}
fragment float4 readback_fragment() { return float4(1.0, 0.0, 0.0, 1.0); }
)msl";
    const cy::Span<const cy::u8> code(reinterpret_cast<const cy::u8*>(source), sizeof(source) - 1);
    auto create_shader = [&](cy::rhi::ShaderStage stage, const char* entry) {
        cy::rhi::ShaderModuleDescription description;
        description.name = entry;
        description.stage = stage;
        description.native = code;
        description.native_format = cy::rhi::ShaderFormat::Msl;
        description.entry_point = entry;
        return device.create_shader_module(description);
    };
    const auto vertex = create_shader(cy::rhi::ShaderStage::Vertex, "readback_vertex");
    const auto fragment = create_shader(cy::rhi::ShaderStage::Fragment, "readback_fragment");
    CY_REQUIRE(vertex);
    CY_REQUIRE(fragment);

    cy::rhi::PipelineLayoutDescription layout_description;
    const auto layout = device.create_pipeline_layout(layout_description);
    CY_REQUIRE(layout);
    const cy::rhi::ColorAttachmentState color_state{.format = cy::rhi::Format::Rgba8Unorm};
    cy::rhi::GraphicsPipelineDescription pipeline_description;
    pipeline_description.name = "readback pipeline";
    pipeline_description.layout = *layout;
    pipeline_description.vertex_shader = *vertex;
    pipeline_description.fragment_shader = *fragment;
    pipeline_description.rasterisation.cull_mode = cy::rhi::CullMode::None;
    pipeline_description.color_attachments = {&color_state, 1};
    const auto pipeline = device.create_graphics_pipeline(pipeline_description);
    CY_REQUIRE(pipeline);

    cy::rhi::TextureDescription texture_description;
    texture_description.name = "readback color target";
    texture_description.format = cy::rhi::Format::Rgba8Unorm;
    texture_description.extent = {4, 4, 1};
    texture_description.usage =
        cy::rhi::TextureUsage::ColorAttachment | cy::rhi::TextureUsage::TransferSource;
    const auto texture = device.create_texture(texture_description);
    CY_REQUIRE(texture);
    cy::rhi::TextureViewDescription view_description;
    view_description.texture = *texture;
    const auto view = device.create_texture_view(view_description);
    CY_REQUIRE(view);

    cy::rhi::BufferDescription readback_description;
    readback_description.name = "rendered pixel readback";
    readback_description.size = 4 * 4 * 4;
    readback_description.usage = cy::rhi::BufferUsage::TransferDestination;
    readback_description.memory = cy::rhi::MemoryUse::Readback;
    const auto readback = device.create_buffer(readback_description);
    CY_REQUIRE(readback);

    const auto command_handle = device.acquire_command_buffer(cy::rhi::QueueKind::Graphics, false);
    CY_REQUIRE(command_handle);
    CY_REQUIRE(device.begin_command_buffer(*command_handle));
    cy::rhi::CommandBuffer* commands = device.command_buffer(*command_handle);
    CY_REQUIRE(commands != nullptr);

    cy::rhi::RenderAttachment attachment;
    attachment.view = *view;
    attachment.load = cy::rhi::LoadOp::Clear;
    attachment.store = cy::rhi::StoreOp::Store;
    attachment.clear.color[0] = 0.0F;
    attachment.clear.color[1] = 1.0F;
    attachment.clear.color[2] = 0.0F;
    attachment.clear.color[3] = 1.0F;
    cy::rhi::RenderingInfo rendering;
    rendering.render_area = {0, 0, 4, 4};
    rendering.color_attachments = {&attachment, 1};
    commands->begin_rendering(rendering);
    commands->set_viewport({0.0F, 0.0F, 4.0F, 4.0F, 0.0F, 1.0F});
    commands->set_scissor({0, 0, 4, 4});
    commands->bind_graphics_pipeline(*pipeline);
    commands->draw(3, 1, 0, 0);
    commands->end_rendering();

    cy::rhi::BufferTextureCopy copy;
    copy.texture_extent = {4, 4, 1};
    commands->copy_texture_to_buffer(*texture, *readback, {&copy, 1});
    CY_REQUIRE(device.end_command_buffer(*command_handle));

    cy::rhi::SubmitInfo submit;
    submit.command_buffers = {&*command_handle, 1};
    const auto signal = device.submit(submit);
    CY_REQUIRE(signal);
    CY_REQUIRE(device.wait_timeline(cy::rhi::QueueKind::Graphics, *signal, 5'000'000'000ULL));

    const auto* pixels = static_cast<const cy::u8*>(device.buffer_mapped_pointer(*readback));
    CY_REQUIRE(pixels != nullptr);
    CY_CHECK_EQ(pixels[0], 0xFFU);
    CY_CHECK_EQ(pixels[1], 0x00U);
    CY_CHECK_EQ(pixels[2], 0x00U);
    CY_CHECK_EQ(pixels[3], 0xFFU);

    device.destroy_buffer(*readback);
    device.destroy_texture_view(*view);
    device.destroy_texture(*texture);
    device.destroy_graphics_pipeline(*pipeline);
    device.destroy_pipeline_layout(*layout);
    device.destroy_shader_module(*fragment);
    device.destroy_shader_module(*vertex);
}

namespace {

/// Draws `vertices` of `source`'s two functions into a cleared RGBA8 image and reads it back.
std::vector<cy::u8> drawn(cy::rhi::Device& device, cy::Span<const cy::u8> source,
                          const char* vertex_entry, const char* fragment_entry, cy::u32 vertices,
                          cy::u32 width, cy::u32 height,
                          cy::Span<const cy::rhi::SpecializationConstant> specialization) {
    const auto shader = [&](cy::rhi::ShaderStage stage, const char* entry) {
        cy::rhi::ShaderModuleDescription description;
        description.name = entry;
        description.stage = stage;
        description.native = source;
        description.native_format = cy::rhi::ShaderFormat::Msl;
        description.entry_point = entry;
        return device.create_shader_module(description);
    };
    const auto vertex = shader(cy::rhi::ShaderStage::Vertex, vertex_entry);
    const auto fragment = shader(cy::rhi::ShaderStage::Fragment, fragment_entry);
    CY_CHECK(vertex);
    CY_CHECK(fragment);
    std::vector<cy::u8> pixels(cy::usize{width} * height * 4U);
    if (!vertex || !fragment) {
        return pixels;
    }
    const auto layout = device.create_pipeline_layout({});
    CY_REQUIRE(layout);
    const cy::rhi::ColorAttachmentState color{.format = cy::rhi::Format::Rgba8Unorm};
    cy::rhi::GraphicsPipelineDescription pipeline_description;
    pipeline_description.name = vertex_entry;
    pipeline_description.layout = *layout;
    pipeline_description.vertex_shader = *vertex;
    pipeline_description.fragment_shader = *fragment;
    pipeline_description.specialization = specialization;
    pipeline_description.rasterisation.cull_mode = cy::rhi::CullMode::None;
    pipeline_description.color_attachments = {&color, 1};
    const auto pipeline = device.create_graphics_pipeline(pipeline_description);
    CY_REQUIRE(pipeline);

    cy::rhi::TextureDescription texture_description;
    texture_description.name = vertex_entry;
    texture_description.format = cy::rhi::Format::Rgba8Unorm;
    texture_description.extent = {width, height, 1};
    texture_description.usage =
        cy::rhi::TextureUsage::ColorAttachment | cy::rhi::TextureUsage::TransferSource;
    const auto texture = device.create_texture(texture_description);
    CY_REQUIRE(texture);
    cy::rhi::TextureViewDescription view_description;
    view_description.texture = *texture;
    const auto view = device.create_texture_view(view_description);
    CY_REQUIRE(view);
    cy::rhi::BufferDescription readback_description;
    readback_description.name = vertex_entry;
    readback_description.size = pixels.size();
    readback_description.usage = cy::rhi::BufferUsage::TransferDestination;
    readback_description.memory = cy::rhi::MemoryUse::Readback;
    const auto readback = device.create_buffer(readback_description);
    CY_REQUIRE(readback);

    const auto command_handle = device.acquire_command_buffer(cy::rhi::QueueKind::Graphics, false);
    CY_REQUIRE(command_handle);
    CY_REQUIRE(device.begin_command_buffer(*command_handle));
    cy::rhi::CommandBuffer* commands = device.command_buffer(*command_handle);
    CY_REQUIRE(commands != nullptr);
    cy::rhi::RenderAttachment attachment;
    attachment.view = *view;
    attachment.load = cy::rhi::LoadOp::Clear;
    attachment.store = cy::rhi::StoreOp::Store;
    cy::rhi::RenderingInfo rendering;
    rendering.render_area = {0, 0, width, height};
    rendering.color_attachments = {&attachment, 1};
    commands->begin_rendering(rendering);
    commands->set_viewport(
        {0.0F, 0.0F, static_cast<cy::f32>(width), static_cast<cy::f32>(height), 0.0F, 1.0F});
    commands->set_scissor({0, 0, width, height});
    commands->bind_graphics_pipeline(*pipeline);
    commands->draw(vertices, 1, 0, 0);
    commands->end_rendering();
    cy::rhi::BufferTextureCopy copy;
    copy.texture_extent = {width, height, 1};
    commands->copy_texture_to_buffer(*texture, *readback, {&copy, 1});
    CY_REQUIRE(device.end_command_buffer(*command_handle));
    cy::rhi::SubmitInfo submit;
    submit.command_buffers = {&*command_handle, 1};
    const auto signal = device.submit(submit);
    CY_REQUIRE(signal);
    CY_REQUIRE(device.wait_timeline(cy::rhi::QueueKind::Graphics, *signal, 5'000'000'000ULL));
    const void* const mapped = device.buffer_mapped_pointer(*readback);
    CY_REQUIRE(mapped != nullptr);
    std::memcpy(pixels.data(), mapped, pixels.size());

    device.destroy_buffer(*readback);
    device.destroy_texture_view(*view);
    device.destroy_texture(*texture);
    device.destroy_graphics_pipeline(*pipeline);
    device.destroy_pipeline_layout(*layout);
    device.destroy_shader_module(*fragment);
    device.destroy_shader_module(*vertex);
    return pixels;
}

}  // namespace

CY_TEST_CASE("Metal gives each function constant its value as the type it was declared") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    cy::rhi::Device& device = fixture.device();
    constexpr char source[] = R"msl(
#include <metal_stdlib>
using namespace metal;
constant int curve [[function_constant(0)]];
constant uint amount [[function_constant(1)]];
constant float share [[function_constant(2)]];
constant bool shown [[function_constant(3)]];
constant short narrow [[function_constant(4)]];
vertex float4 typed_vertex(uint vertex_id [[vertex_id]]) {
    const float2 positions[3] = {float2(-1.0, -1.0), float2(3.0, -1.0), float2(-1.0, 3.0)};
    return float4(positions[vertex_id], 0.0, 1.0);
}
fragment float4 typed_fragment() {
    return float4(curve == -3 ? 1.0 : 0.0, float(amount) / 255.0, share, shown ? 1.0 : 0.0);
}
// They write what they read: Metal does not list a constant that a function has no use for.
kernel void typed_compute(device int* output [[buffer(0)]]) {
    output[0] = curve;
}
kernel void narrow_compute(device int* output [[buffer(0)]]) {
    output[0] = int(narrow);
}
)msl";
    const cy::Span<const cy::u8> bytes(reinterpret_cast<const cy::u8*>(source), sizeof(source) - 1);
    // -3, 64, 0.2, a word whose low byte is nothing, one too narrow, and one that nobody declares.
    const cy::rhi::SpecializationConstant constants[] = {
        {.id = 0, .value = 0xFFFF'FFFDU}, {.id = 1, .value = 64}, {.id = 2, .value = 0x3E4C'CCCDU},
        {.id = 3, .value = 0x100U},       {.id = 4, .value = 1},  {.id = 9, .value = 1}};
    const std::vector<cy::u8> pixel =
        drawn(device, bytes, "typed_vertex", "typed_fragment", 3, 1, 1, {constants, 6});
    CY_CHECK_EQ(pixel[0], 255U);
    CY_CHECK_EQ(pixel[1], 64U);
    CY_CHECK_EQ(pixel[2], 51U);
    CY_CHECK_EQ(pixel[3], 255U);

    const auto layout = device.create_pipeline_layout({});
    CY_REQUIRE(layout);
    const auto compute = [&](const char* entry) {
        cy::rhi::ShaderModuleDescription description;
        description.name = entry;
        description.stage = cy::rhi::ShaderStage::Compute;
        description.native = bytes;
        description.native_format = cy::rhi::ShaderFormat::Msl;
        description.entry_point = entry;
        const auto shader = device.create_shader_module(description);
        CY_REQUIRE(shader);
        cy::rhi::ComputePipelineDescription pipeline;
        pipeline.name = entry;
        pipeline.layout = *layout;
        pipeline.shader = *shader;
        pipeline.specialization = {constants, 6};
        auto made = device.create_compute_pipeline(pipeline);
        device.destroy_shader_module(*shader);
        return made;
    };
    const auto typed = compute("typed_compute");
    CY_REQUIRE(typed);
    device.destroy_compute_pipeline(*typed);

    const cy::u64 errors_before = device.statistics().validation_errors;
    const auto refused = compute("narrow_compute");
    CY_CHECK_FALSE(refused);
    if (refused) {
        device.destroy_compute_pipeline(*refused);
    } else {
        CY_CHECK_EQ(refused.error().code, cy::ErrorCode::Unsupported);
    }
    CY_CHECK_EQ(device.statistics().validation_errors, errors_before + 1);
    device.destroy_pipeline_layout(*layout);
}

// WHAT THIS RECORDS IS NOT A FAILURE EITHER WAY. The engine asks a surface's plane of the
// position's derivatives, and shadows that a Metal device drew wrong would follow if they reached
// across a triangle's edge. `cy/spot_shadow_bias.slang` stands both; this prints which it is, for
// the ball of `smoke.editor_spot_shadows`, triangle for triangle, with them in order and out of it.
CY_TEST_CASE("Metal reports how far a position's derivatives leave their own triangle") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    constexpr char source[] = R"msl(
#include <metal_stdlib>
using namespace metal;
constant uint scattered [[function_constant(0)]];
struct Corner {
    float4 position [[position]];
    float3 relative;
    float3 plane [[flat]];
    uint face [[flat]];
};
static float3 ball_point(uint ring, uint segment) {
    const float down = 3.14159265f * float(ring) / 24.0f;
    const float round = 6.28318531f * float(segment) / 48.0f;
    return 0.62f * float3(sin(down) * cos(round), cos(down), sin(down) * sin(round));
}
vertex Corner derivative_vertex(uint vertex_id [[vertex_id]]) {
    // The mesh's own order, less the two caps: its triangles 48 to 2159.
    const uint drawn = vertex_id / 3;
    const uint face = 48 + (scattered != 0 ? (drawn * 997) % 2112 : drawn);
    const uint ring = (face + 48) / 96;
    const uint segment = 60 - (face + 48) / 2 % 48;
    const bool second = (face & 1) != 0;
    const float3 eye = float3(0.0f, 0.0f, 2.0f);
    float3 corners[3];
    corners[0] = ball_point(second ? ring + 1 : ring, segment) - eye;
    corners[1] = ball_point(ring + 1, second ? segment - 1 : segment) - eye;
    corners[2] = ball_point(ring, segment - 1) - eye;
    const float3 across = cross(corners[1] - corners[0], corners[2] - corners[0]);
    const float area = length(across);
    const float3 plane = area > 1.0e-7f ? across / area : float3(0.0f, 0.0f, 1.0f);
    const float3 outward = dot(plane, corners[0] + eye) < 0.0f ? -plane : plane;
    Corner corner;
    corner.relative = corners[vertex_id % 3];
    corner.plane = outward;
    corner.face = face;
    const float focal = 2.07015724f;
    corner.position = float4(corner.relative.x * focal * 360.0f / 640.0f, corner.relative.y * focal,
                             -0.5f * corner.relative.z, -corner.relative.z);
    if (area <= 1.0e-7f || dot(outward, corners[0]) >= 0.0f) {
        corner.position = float4(0.0f, 0.0f, 0.0f, 1.0f);
    }
    return corner;
}
fragment float4 derivative_fragment(Corner corner [[stage_in]]) {
    const float3 across = cross(dfdx(corner.relative), dfdy(corner.relative));
    const float3 plane = across * rsqrt(dot(across, across));
    const float off = asin(min(length(cross(plane, corner.plane)), 1.0f)) * 57.2957795f;
    return float4(off / 25.5f, float(corner.face & 255) / 255.0f, float(corner.face >> 8) / 255.0f,
                  1.0f);
}
)msl";
    constexpr cy::u32 kWidth = 640;
    constexpr cy::u32 kHeight = 360;
    // Where the smoke's ball was dark on faces turned to the lamp, or lit on faces turned from it.
    constexpr cy::u32 kDrawnWrong[5][2] = {
        {354, 289}, {345, 73}, {345, 286}, {350, 86}, {350, 273}};
    const cy::Span<const cy::u8> bytes(reinterpret_cast<const cy::u8*>(source), sizeof(source) - 1);
    for (const cy::u32 scattered : {0U, 1U}) {
        const cy::rhi::SpecializationConstant order{.id = 0, .value = scattered};
        const std::vector<cy::u8> pixels =
            drawn(fixture.device(), bytes, "derivative_vertex", "derivative_fragment", 2112U * 3U,
                  kWidth, kHeight, {&order, 1});
        // A tenth of a degree a level.
        cy::u32 covered = 0;
        cy::u32 off = 0;
        for (cy::u32 at = 0; at < kWidth * kHeight; ++at) {
            const cy::u8* const pixel = &pixels[cy::usize{at} * 4U];
            covered += pixel[3] != 0U ? 1U : 0U;
            off += pixel[3] != 0U && pixel[0] >= 10U ? 1U : 0U;
        }
        // Short: CTest keeps the first 1024 bytes of what a passing test prints.
        std::printf("planes, triangles %s: %u of %u pixels over 1 degree off;",
                    scattered != 0U ? "scattered" : "in order", off, covered);
        for (const auto& [x, y] : kDrawnWrong) {
            const cy::u8* const pixel = &pixels[((cy::usize{y} * kWidth) + x) * 4U];
            std::printf(" %u,%u %.1f", x, y, static_cast<double>(pixel[0]) / 10.0);
        }
        std::printf("\n");
        CY_CHECK_GT(covered, 40000U);
    }
}

CY_TEST_CASE("Metal Tier 2 argument buffers are shader-readable") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    if (fixture.compatibility_path()) {
        fixture.report_skip("tier 2 argument buffers");
        return;
    }
    cy::rhi::Device& device = fixture.device();
    CY_REQUIRE(device.capabilities().has(cy::rhi::Capability::Bindless));

    constexpr char source[] = R"msl(
#include <metal_stdlib>
using namespace metal;
struct ArgumentTable {
    array<texture2d<float>, 16384> textures [[id(0)]];
    sampler texture_sampler [[id(16384)]];
};
struct OutputTable {
    device uint* output [[id(0)]];
};
kernel void read_argument_buffer(constant ArgumentTable& table [[buffer(0)]],
                                 constant OutputTable& result [[buffer(1)]],
                                 uint3 local_id [[thread_position_in_threadgroup]]) {
    const uint linear = local_id.x + 8 * (local_id.y + 4 * local_id.z);
    if (linear == 0) {
        const float4 color = table.textures[0].sample(table.texture_sampler, float2(0.5));
        result.output[0] = color.r > 0.9 && color.g < 0.1 && color.b < 0.1
                               ? 0x00C0FFEEu
                               : 0xDEADBEEFu;
    } else {
        result.output[linear] = linear + 1;
    }
}
)msl";
    cy::rhi::ShaderModuleDescription shader_description;
    shader_description.name = "argument buffer reader";
    shader_description.stage = cy::rhi::ShaderStage::Compute;
    shader_description.native = {reinterpret_cast<const cy::u8*>(source), sizeof(source) - 1};
    shader_description.native_format = cy::rhi::ShaderFormat::Msl;
    shader_description.entry_point = "read_argument_buffer";
    const auto shader = device.create_shader_module(shader_description);
    CY_REQUIRE(shader);

    const cy::rhi::DescriptorBinding bindings[] = {{
        .binding = 3,
        .kind = cy::rhi::DescriptorKind::StorageBuffer,
        .count = 1,
        .stages = cy::rhi::ShaderStage::Compute,
    }};
    cy::rhi::DescriptorSetLayoutDescription set_layout_description;
    set_layout_description.name = "argument buffer test set";
    set_layout_description.bindings = bindings;
    const auto output_set_layout = device.create_descriptor_set_layout(set_layout_description);
    CY_REQUIRE(output_set_layout);
    const auto output_set = device.allocate_descriptor_set(*output_set_layout, false);
    CY_REQUIRE(output_set);

    cy::rhi::PipelineLayoutDescription pipeline_layout_description;
    pipeline_layout_description.name = "argument buffer test layout";
    const cy::rhi::DescriptorSetLayoutHandle pipeline_sets[] = {
        device.global_texture_table_layout(), *output_set_layout};
    CY_REQUIRE_FALSE(pipeline_sets[0].is_null());
    CY_REQUIRE_FALSE(device.global_texture_table().is_null());
    pipeline_layout_description.set_layouts = pipeline_sets;
    const auto pipeline_layout = device.create_pipeline_layout(pipeline_layout_description);
    CY_REQUIRE(pipeline_layout);
    cy::rhi::ComputePipelineDescription pipeline_description;
    pipeline_description.name = "argument buffer test pipeline";
    pipeline_description.layout = *pipeline_layout;
    pipeline_description.shader = *shader;
    pipeline_description.workgroup_size[0] = 8;
    pipeline_description.workgroup_size[1] = 4;
    pipeline_description.workgroup_size[2] = 2;
    const auto pipeline = device.create_compute_pipeline(pipeline_description);
    CY_REQUIRE(pipeline);

    cy::rhi::BufferDescription upload_description;
    upload_description.name = "argument buffer texture upload";
    upload_description.size = 256;
    upload_description.usage = cy::rhi::BufferUsage::TransferSource;
    upload_description.memory = cy::rhi::MemoryUse::Upload;
    const auto upload = device.create_buffer(upload_description);
    CY_REQUIRE(upload);
    auto* upload_bytes = static_cast<cy::u8*>(device.buffer_mapped_pointer(*upload));
    CY_REQUIRE(upload_bytes != nullptr);
    upload_bytes[0] = 0xFF;
    upload_bytes[1] = 0;
    upload_bytes[2] = 0;
    upload_bytes[3] = 0xFF;

    cy::rhi::TextureDescription texture_description;
    texture_description.name = "argument buffer sampled texture";
    texture_description.format = cy::rhi::Format::Rgba8Unorm;
    texture_description.extent = {1, 1, 1};
    texture_description.usage =
        cy::rhi::TextureUsage::Sampled | cy::rhi::TextureUsage::TransferDestination;
    const auto texture = device.create_texture(texture_description);
    CY_REQUIRE(texture);
    cy::rhi::TextureViewDescription view_description;
    view_description.name = "argument buffer sampled view";
    view_description.texture = *texture;
    const auto view = device.create_texture_view(view_description);
    CY_REQUIRE(view);

    cy::rhi::SamplerDescription sampler_description;
    sampler_description.name = "argument buffer sampler";
    sampler_description.min_filter = cy::rhi::Filter::Nearest;
    sampler_description.mag_filter = cy::rhi::Filter::Nearest;
    const auto sampler = device.create_sampler(sampler_description);
    CY_REQUIRE(sampler);

    cy::rhi::BufferDescription output_description;
    output_description.name = "argument buffer result";
    output_description.size = 64 * sizeof(cy::u32);
    output_description.usage = cy::rhi::BufferUsage::Storage;
    output_description.memory = cy::rhi::MemoryUse::HostVisibleDeviceLocal;
    const auto output = device.create_buffer(output_description);
    CY_REQUIRE(output);
    *static_cast<cy::u32*>(device.buffer_mapped_pointer(*output)) = 0;

    const cy::rhi::DescriptorWrite output_write{
        .binding = 3, .kind = cy::rhi::DescriptorKind::StorageBuffer, .buffer = *output};
    CY_REQUIRE(device.update_descriptor_set(*output_set, {&output_write, 1}));
    const cy::rhi::BindlessIndex texture_index = device.bind_texture_globally(*view, *sampler);
    CY_REQUIRE_EQ(texture_index, 0U);

    const auto command = device.acquire_command_buffer(cy::rhi::QueueKind::Graphics, false);
    CY_REQUIRE(command);
    CY_REQUIRE(device.begin_command_buffer(*command));
    cy::rhi::CommandBuffer* commands = device.command_buffer(*command);
    CY_REQUIRE(commands != nullptr);
    cy::rhi::BufferTextureCopy upload_copy;
    upload_copy.buffer_row_length = 64;
    upload_copy.texture_extent = {1, 1, 1};
    commands->copy_buffer_to_texture(*upload, *texture, {&upload_copy, 1});
    commands->bind_compute_pipeline(*pipeline);
    const cy::rhi::DescriptorSetHandle descriptor_sets[] = {device.global_texture_table(),
                                                            *output_set};
    commands->bind_descriptor_sets(*pipeline_layout, 0, descriptor_sets);
    commands->dispatch(1, 1, 1);
    CY_REQUIRE(device.end_command_buffer(*command));
    cy::rhi::SubmitInfo submit;
    submit.command_buffers = {&*command, 1};
    const auto signal = device.submit(submit);
    CY_REQUIRE(signal);
    CY_REQUIRE(device.wait_timeline(cy::rhi::QueueKind::Graphics, *signal, 5'000'000'000ULL));
    CY_CHECK_EQ(*static_cast<const cy::u32*>(device.buffer_mapped_pointer(*output)), 0x00C0FFEEU);
    CY_CHECK_EQ(static_cast<const cy::u32*>(device.buffer_mapped_pointer(*output))[63], 64U);

    device.release_bindless_index(texture_index);
    device.destroy_buffer(*output);
    device.destroy_sampler(*sampler);
    device.destroy_texture_view(*view);
    device.destroy_texture(*texture);
    device.destroy_buffer(*upload);
    device.destroy_compute_pipeline(*pipeline);
    device.destroy_pipeline_layout(*pipeline_layout);
    device.destroy_descriptor_set_layout(*output_set_layout);
    device.destroy_shader_module(*shader);
}

CY_TEST_CASE("Metal reads a 3D texture through a descriptor set that declares one") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    if (fixture.compatibility_path()) {
        fixture.report_skip("a 3D texture in an argument buffer");
        return;
    }
    cy::rhi::Device& device = fixture.device();
    constexpr char source[] = R"msl(
#include <metal_stdlib>
using namespace metal;
struct Volume {
    texture3d<float> table [[id(0)]];
    device float4* output [[id(1)]];
};
kernel void read_volume(constant Volume& volume [[buffer(0)]]) {
    volume.output[0] = volume.table.read(uint3(1, 0, 1));
}
)msl";
    cy::rhi::ShaderModuleDescription shader_description;
    shader_description.name = "volume reader";
    shader_description.stage = cy::rhi::ShaderStage::Compute;
    shader_description.native = {reinterpret_cast<const cy::u8*>(source), sizeof(source) - 1};
    shader_description.native_format = cy::rhi::ShaderFormat::Msl;
    shader_description.entry_point = "read_volume";
    const auto shader = device.create_shader_module(shader_description);
    CY_REQUIRE(shader);

    cy::rhi::DescriptorBinding bindings[2];
    bindings[0].binding = 0;
    bindings[0].kind = cy::rhi::DescriptorKind::SampledTexture;
    bindings[0].stages = cy::rhi::ShaderStage::Compute;
    bindings[1] = bindings[0];
    bindings[1].binding = 1;
    bindings[1].kind = cy::rhi::DescriptorKind::StorageBuffer;
    cy::rhi::DescriptorSetLayoutDescription layout_description;
    layout_description.bindings = {bindings, 2};
    const auto flat_layout = device.create_descriptor_set_layout(layout_description);
    CY_REQUIRE(flat_layout);
    bindings[0].dimension = cy::rhi::TextureDimension::Texture3D;
    const auto layout = device.create_descriptor_set_layout(layout_description);
    CY_REQUIRE(layout);
    cy::rhi::PipelineLayoutDescription pipeline_layout_description;
    pipeline_layout_description.set_layouts = {&*layout, 1};
    const auto pipeline_layout = device.create_pipeline_layout(pipeline_layout_description);
    CY_REQUIRE(pipeline_layout);
    cy::rhi::ComputePipelineDescription pipeline_description;
    pipeline_description.name = "volume reader";
    pipeline_description.layout = *pipeline_layout;
    pipeline_description.shader = *shader;
    const auto pipeline = device.create_compute_pipeline(pipeline_description);
    CY_REQUIRE(pipeline);

    cy::rhi::TextureDescription texture_description;
    texture_description.name = "volume";
    texture_description.dimension = cy::rhi::TextureDimension::Texture3D;
    texture_description.format = cy::rhi::Format::Rgba8Unorm;
    texture_description.extent = {2, 2, 2};
    texture_description.usage =
        cy::rhi::TextureUsage::Sampled | cy::rhi::TextureUsage::TransferDestination;
    const auto texture = device.create_texture(texture_description);
    CY_REQUIRE(texture);
    cy::rhi::TextureViewDescription view_description;
    view_description.texture = *texture;
    view_description.dimension = cy::rhi::TextureDimension::Texture3D;
    const auto view = device.create_texture_view(view_description);
    CY_REQUIRE(view);
    cy::rhi::BufferDescription buffer_description;
    buffer_description.name = "volume texels";
    buffer_description.size = 8U * 4U;
    buffer_description.usage = cy::rhi::BufferUsage::TransferSource;
    buffer_description.memory = cy::rhi::MemoryUse::Upload;
    const auto upload = device.create_buffer(buffer_description);
    CY_REQUIRE(upload);
    auto* texels = static_cast<cy::u8*>(device.buffer_mapped_pointer(*upload));
    CY_REQUIRE(texels != nullptr);
    std::memset(texels, 0, 8U * 4U);
    // x 1, y 0, z 1.
    texels[(5U * 4U) + 1U] = 0xFF;
    buffer_description.name = "volume result";
    buffer_description.size = 4U * sizeof(cy::f32);
    buffer_description.usage = cy::rhi::BufferUsage::Storage;
    buffer_description.memory = cy::rhi::MemoryUse::HostVisibleDeviceLocal;
    const auto output = device.create_buffer(buffer_description);
    CY_REQUIRE(output);

    cy::rhi::DescriptorWrite writes[2];
    writes[0].binding = 0;
    writes[0].kind = cy::rhi::DescriptorKind::SampledTexture;
    writes[0].texture_view = *view;
    writes[1].binding = 1;
    writes[1].kind = cy::rhi::DescriptorKind::StorageBuffer;
    writes[1].buffer = *output;
    const auto flat = device.allocate_descriptor_set(*flat_layout, false);
    CY_REQUIRE(flat);
    CY_CHECK_FALSE(device.update_descriptor_set(*flat, {writes, 2}));
    const auto set = device.allocate_descriptor_set(*layout, false);
    CY_REQUIRE(set);
    CY_REQUIRE(device.update_descriptor_set(*set, {writes, 2}));

    const auto command = device.acquire_command_buffer(cy::rhi::QueueKind::Graphics, false);
    CY_REQUIRE(command);
    CY_REQUIRE(device.begin_command_buffer(*command));
    cy::rhi::CommandBuffer* commands = device.command_buffer(*command);
    CY_REQUIRE(commands != nullptr);
    cy::rhi::BufferTextureCopy copy;
    copy.texture_extent = {2, 2, 2};
    commands->copy_buffer_to_texture(*upload, *texture, {&copy, 1});
    commands->bind_compute_pipeline(*pipeline);
    commands->bind_descriptor_sets(*pipeline_layout, 0, {&*set, 1});
    commands->dispatch(1, 1, 1);
    CY_REQUIRE(device.end_command_buffer(*command));
    cy::rhi::SubmitInfo submit;
    submit.command_buffers = {&*command, 1};
    const auto signal = device.submit(submit);
    CY_REQUIRE(signal);
    CY_REQUIRE(device.wait_timeline(cy::rhi::QueueKind::Graphics, *signal, 5'000'000'000ULL));
    const auto* read = static_cast<const cy::f32*>(device.buffer_mapped_pointer(*output));
    CY_CHECK_EQ(read[0], 0.0F);
    CY_CHECK_EQ(read[1], 1.0F);

    device.destroy_buffer(*output);
    device.destroy_buffer(*upload);
    device.destroy_texture_view(*view);
    device.destroy_texture(*texture);
    device.destroy_compute_pipeline(*pipeline);
    device.destroy_pipeline_layout(*pipeline_layout);
    device.destroy_descriptor_set_layout(*layout);
    device.destroy_descriptor_set_layout(*flat_layout);
    device.destroy_shader_module(*shader);
}

namespace {

/// Runs `pipeline` once over `set` and waits for it.
void dispatch_once(cy::rhi::Device& device, cy::rhi::ComputePipelineHandle pipeline,
                   cy::rhi::PipelineLayoutHandle layout, cy::rhi::DescriptorSetHandle set,
                   cy::u32 groups) {
    const auto command = device.acquire_command_buffer(cy::rhi::QueueKind::Graphics, false);
    CY_REQUIRE(command);
    CY_REQUIRE(device.begin_command_buffer(*command));
    cy::rhi::CommandBuffer* commands = device.command_buffer(*command);
    CY_REQUIRE(commands != nullptr);
    commands->bind_compute_pipeline(pipeline);
    commands->bind_descriptor_sets(layout, 0, {&set, 1});
    commands->dispatch(groups, groups, 1);
    CY_REQUIRE(device.end_command_buffer(*command));
    cy::rhi::SubmitInfo submit;
    submit.command_buffers = {&*command, 1};
    const auto signal = device.submit(submit);
    CY_REQUIRE(signal);
    CY_REQUIRE(device.wait_timeline(cy::rhi::QueueKind::Graphics, *signal, 5'000'000'000ULL));
}

}  // namespace

CY_TEST_CASE("Metal keeps what a set wrote into a texture while the queue is idle") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    if (fixture.compatibility_path()) {
        fixture.report_skip("a storage texture in an argument buffer");
        return;
    }
    cy::rhi::Device& device = fixture.device();
    // The hosted Macs forgot a texture of 2048 texels a side, but not one of 960.
    constexpr cy::u32 kSide = 2048;
    constexpr cy::u32 kGroup = 8;
    constexpr char source[] = R"msl(
#include <metal_stdlib>
using namespace metal;
struct Written { texture2d<float, access::read_write> image [[id(0)]]; };
struct Counted { texture2d<float> image [[id(0)]]; device atomic_uint* lost [[id(1)]]; };
float4 at_texel(uint2 at) { return float4(at.x + 1, at.y + 1, 3, 4); }
kernel void fill(constant Written& set [[buffer(0)]], uint2 at [[thread_position_in_grid]]) {
    set.image.write(at_texel(at), at);
}
kernel void count_lost(constant Counted& set [[buffer(0)]], uint2 at [[thread_position_in_grid]]) {
    if (any(set.image.read(at) != at_texel(at))) {
        atomic_fetch_add_explicit(set.lost, 1, memory_order_relaxed);
    }
}
)msl";
    cy::rhi::TextureDescription texture_description;
    texture_description.name = "kept";
    texture_description.format = cy::rhi::Format::Rgba16Sfloat;
    texture_description.extent = {kSide, kSide, 1};
    texture_description.usage = cy::rhi::TextureUsage::Sampled | cy::rhi::TextureUsage::Storage;
    const auto texture = device.create_texture(texture_description);
    CY_REQUIRE(texture);
    cy::rhi::TextureViewDescription view_description;
    view_description.texture = *texture;
    const auto view = device.create_texture_view(view_description);
    CY_REQUIRE(view);
    cy::rhi::BufferDescription buffer_description;
    buffer_description.name = "texels lost";
    buffer_description.size = sizeof(cy::u32);
    buffer_description.usage = cy::rhi::BufferUsage::Storage;
    buffer_description.memory = cy::rhi::MemoryUse::HostVisibleDeviceLocal;
    const auto lost = device.create_buffer(buffer_description);
    CY_REQUIRE(lost);
    auto* count = static_cast<cy::u32*>(device.buffer_mapped_pointer(*lost));
    CY_REQUIRE(count != nullptr);
    *count = 0;

    const char* const entries[] = {"fill", "count_lost"};
    for (cy::u32 pass = 0; pass < 2; ++pass) {
        const bool reads = pass == 1;
        cy::rhi::ShaderModuleDescription shader_description;
        shader_description.name = entries[pass];
        shader_description.stage = cy::rhi::ShaderStage::Compute;
        shader_description.native = {reinterpret_cast<const cy::u8*>(source), sizeof(source) - 1};
        shader_description.native_format = cy::rhi::ShaderFormat::Msl;
        shader_description.entry_point = entries[pass];
        const auto shader = device.create_shader_module(shader_description);
        CY_REQUIRE(shader);
        cy::rhi::DescriptorBinding bindings[2];
        bindings[0].binding = 0;
        bindings[0].kind = reads ? cy::rhi::DescriptorKind::SampledTexture
                                 : cy::rhi::DescriptorKind::StorageTexture;
        bindings[0].stages = cy::rhi::ShaderStage::Compute;
        bindings[1].binding = 1;
        bindings[1].kind = cy::rhi::DescriptorKind::StorageBuffer;
        bindings[1].stages = cy::rhi::ShaderStage::Compute;
        cy::rhi::DescriptorSetLayoutDescription layout_description;
        layout_description.bindings = {bindings, reads ? 2U : 1U};
        const auto layout = device.create_descriptor_set_layout(layout_description);
        CY_REQUIRE(layout);
        cy::rhi::PipelineLayoutDescription pipeline_layout_description;
        pipeline_layout_description.set_layouts = {&*layout, 1};
        const auto pipeline_layout = device.create_pipeline_layout(pipeline_layout_description);
        CY_REQUIRE(pipeline_layout);
        cy::rhi::ComputePipelineDescription pipeline_description;
        pipeline_description.name = entries[pass];
        pipeline_description.layout = *pipeline_layout;
        pipeline_description.shader = *shader;
        pipeline_description.workgroup_size[0] = kGroup;
        pipeline_description.workgroup_size[1] = kGroup;
        const auto pipeline = device.create_compute_pipeline(pipeline_description);
        CY_REQUIRE(pipeline);
        cy::rhi::DescriptorWrite writes[2];
        writes[0].binding = 0;
        writes[0].kind = bindings[0].kind;
        writes[0].texture_view = *view;
        writes[1].binding = 1;
        writes[1].kind = cy::rhi::DescriptorKind::StorageBuffer;
        writes[1].buffer = *lost;
        const auto set = device.allocate_descriptor_set(*layout, false);
        CY_REQUIRE(set);
        CY_REQUIRE(device.update_descriptor_set(*set, {writes, reads ? 2U : 1U}));

        if (reads) {
            // The hosted Macs' device drops what it drops after between one second and two.
            std::this_thread::sleep_for(std::chrono::milliseconds(2500));
        }
        dispatch_once(device, *pipeline, *pipeline_layout, *set, kSide / kGroup);

        device.destroy_compute_pipeline(*pipeline);
        device.destroy_pipeline_layout(*pipeline_layout);
        device.destroy_descriptor_set_layout(*layout);
        device.destroy_shader_module(*shader);
    }
    CY_CHECK_EQ(*count, 0U);

    device.destroy_buffer(*lost);
    device.destroy_texture_view(*view);
    device.destroy_texture(*texture);
}

CY_TEST_CASE("Metal shared events drive timelines, fences, and binary submissions") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    cy::rhi::Device& device = fixture.device();

    const auto fence = device.create_fence(false);
    const auto semaphore = device.create_semaphore();
    CY_REQUIRE(fence);
    CY_REQUIRE(semaphore);
    CY_CHECK_FALSE(device.fence_signalled(*fence));

    const auto producer = device.acquire_command_buffer(cy::rhi::QueueKind::Graphics, false);
    CY_REQUIRE(producer);
    CY_REQUIRE(device.begin_command_buffer(*producer));
    CY_REQUIRE(device.end_command_buffer(*producer));
    cy::rhi::SubmitInfo produce;
    produce.command_buffers = {&*producer, 1};
    produce.signal_binary = *semaphore;
    produce.signal_fence = *fence;
    const auto produced = device.submit(produce);
    CY_REQUIRE(produced);
    CY_REQUIRE(device.wait_fence(*fence, 5'000'000'000ULL));
    CY_CHECK(device.fence_signalled(*fence));
    CY_CHECK_EQ(device.timeline_value(cy::rhi::QueueKind::Graphics), *produced);

    CY_REQUIRE(device.reset_fence(*fence));
    CY_CHECK_FALSE(device.fence_signalled(*fence));

    const auto consumer = device.acquire_command_buffer(cy::rhi::QueueKind::Graphics, false);
    CY_REQUIRE(consumer);
    CY_REQUIRE(device.begin_command_buffer(*consumer));
    CY_REQUIRE(device.end_command_buffer(*consumer));
    cy::rhi::SubmitInfo consume;
    consume.command_buffers = {&*consumer, 1};
    consume.wait_binary = *semaphore;
    consume.signal_fence = *fence;
    const auto consumed = device.submit(consume);
    CY_REQUIRE(consumed);
    CY_REQUIRE(device.wait_timeline(cy::rhi::QueueKind::Graphics, *consumed, 5'000'000'000ULL));
    CY_CHECK(device.fence_signalled(*fence));
    CY_CHECK_EQ(device.statistics().semaphore_waits, 1U);

    device.destroy_semaphore(*semaphore);
    device.destroy_fence(*fence);
}

CY_TEST_CASE("Metal timestamp queries resolve GPU counter samples") {
    Fixture fixture;
    CY_REQUIRE(fixture.ok());
    cy::rhi::Device& device = fixture.device();

    cy::rhi::QueryPoolDescription query_description;
    query_description.name = "native timestamp samples";
    query_description.kind = cy::rhi::QueryKind::Timestamp;
    query_description.count = 2;
    const auto queries = device.create_query_pool(query_description);
    // A device with no timestamp counter set refuses the pool by name — the hosted runner's
    // paravirtual GPU does — and there is nothing to sample on it. Any other refusal is a failure.
    if (!queries && queries.error().code == cy::ErrorCode::Unsupported) {
        std::fprintf(stderr, "SKIPPED timestamp queries on '%s': %s\n",
                     device.capabilities().device_name(), queries.error().message);
        return;
    }
    CY_REQUIRE(queries);

    cy::rhi::BufferDescription buffer_description;
    buffer_description.name = "timestamp copy buffer";
    buffer_description.size = 16;
    buffer_description.usage =
        cy::rhi::BufferUsage::TransferSource | cy::rhi::BufferUsage::TransferDestination;
    buffer_description.memory = cy::rhi::MemoryUse::HostVisibleDeviceLocal;
    const auto source = device.create_buffer(buffer_description);
    const auto destination = device.create_buffer(buffer_description);
    CY_REQUIRE(source);
    CY_REQUIRE(destination);

    const auto command = device.acquire_command_buffer(cy::rhi::QueueKind::Graphics, false);
    CY_REQUIRE(command);
    CY_REQUIRE(device.begin_command_buffer(*command));
    cy::rhi::CommandBuffer* commands = device.command_buffer(*command);
    CY_REQUIRE(commands != nullptr);
    commands->reset_queries(*queries, 0, 2);
    commands->write_timestamp(*queries, 0);
    const cy::rhi::BufferCopy copy{.size = 16};
    commands->copy_buffer(*source, *destination, {&copy, 1});
    commands->write_timestamp(*queries, 1);
    CY_REQUIRE(device.end_command_buffer(*command));
    cy::rhi::SubmitInfo submit;
    submit.command_buffers = {&*command, 1};
    const auto signal = device.submit(submit);
    CY_REQUIRE(signal);
    CY_REQUIRE(device.wait_timeline(cy::rhi::QueueKind::Graphics, *signal, 5'000'000'000ULL));

    cy::u64 timestamps[2]{};
    const auto read = device.read_query_results(*queries, 0, 2, timestamps);
    CY_REQUIRE(read);
    CY_CHECK_EQ(*read, 2U);
    CY_CHECK_NE(timestamps[0], ~0ULL);
    CY_CHECK_NE(timestamps[1], ~0ULL);
    CY_CHECK(timestamps[1] >= timestamps[0]);

    device.destroy_buffer(*destination);
    device.destroy_buffer(*source);
    device.destroy_query_pool(*queries);
}
