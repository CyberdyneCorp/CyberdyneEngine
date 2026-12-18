// SPDX-License-Identifier: MIT
// A second client without the world sample, terrain, a sky dome or a window.
#include <cy/backends/rhi/backend.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/graph/executor.h>
#include <cy/rendering/sky_gpu/cloud_density_pass.h>
#include <cy/test/test.h>
#include <cy_features.h>

#if defined(CY_RENDERER_METAL)
#    include <cy/backends/rhi-metal/backend.h>
#elif defined(CY_RENDERER_VULKAN)
#    include <cy/backends/rhi/vulkan/vulkan_backend.h>
#endif

#include <cstdio>

namespace {

using namespace cy;
namespace sky = cy::rendering::sky;
namespace graph = cy::rendering;

struct ClientDevice {
    Allocator& allocator = system_allocator(MemoryDomain::Gpu);
    rhi::Device* device = nullptr;
    u32 errors = 0;

    ~ClientDevice() {
        if (device != nullptr) {
            rhi::destroy_device(allocator, device);
        }
    }
};

void validate(rhi::ValidationSeverity severity, const char* message, void* user) noexcept {
    if (severity == rhi::ValidationSeverity::Error) {
        ++*static_cast<u32*>(user);
        std::fprintf(stderr, "cloud density RHI validation: %s\n", message);
    }
}

bool dispatch(ClientDevice& client, sky::CloudDensityPass& pass, bool readback = true) {
    graph::RenderGraph frame(client.allocator);
    const auto resource = pass.declare(frame, readback);
    if (resource == graph::kInvalidResource || !client.device->begin_frame()) {
        return false;
    }
    graph::GraphExecutor executor(client.allocator, *client.device);
    const auto done = executor.execute(frame, graph::CompileOptions{}, graph::ExecuteOptions{});
    const auto idle = client.device->wait_idle();
    executor.release();
    const auto end = client.device->end_frame();
    return done.has_value() && done->passes_recorded >= (readback ? 2U : 1U) && idle.has_value() &&
           end.has_value();
}

}  // namespace

CY_TEST_CASE("a game-owned cloud pass consumes authored weather without the demo") {
#if defined(CY_RENDERER_METAL)
    (void)cy::rhi::metal::register_metal_backend();
    constexpr auto backend = cy::rhi::metal::kMetalBackendName;
#else
    (void)cy::rhi::vulkan::register_vulkan_backend();
    constexpr const char* backend = "vulkan";
#endif
    ClientDevice client;
    rhi::DeviceDescription device_desc;
    device_desc.application_name = "cloud density independent client";
    device_desc.enable_validation = true;
    device_desc.enable_synchronisation_validation = true;
    rhi::BackendSelection selected{};
    auto device = rhi::create_device(client.allocator, backend, device_desc, selected);
    if (!device) {
        std::puts("no requested graphics device on this machine");
        return;
    }
    client.device = *device;
    client.device->set_validation_callback(&validate, &client.errors);

    constexpr auto perf = sky::cloud_render_profile(sky::CloudRenderTier::Performance);
    constexpr auto balanced = sky::cloud_render_profile(sky::CloudRenderTier::Balanced);
    constexpr auto cinematic = sky::cloud_render_profile(sky::CloudRenderTier::Cinematic);
    static_assert(perf.voxel_count() < balanced.voxel_count());
    static_assert(balanced.voxel_count() < cinematic.voxel_count());
    static_assert(perf.max_view_steps == 48U && balanced.max_view_steps == 64U &&
                  cinematic.max_view_steps == 112U);

    sky::CloudDensityPass pass;
    sky::CloudDensityDescription desc;
    desc.width = 33;
    desc.height = 20;
    desc.near_half_cells = 10;
    desc.near_radius = 10'000.0F;
    desc.far_radius = 35'000.0F;
    desc.weather_edge_capacity = 8;
    desc.readback = true;
    desc.anchor_to_world = true;
    auto invalid = desc;
    invalid.width = 32;
    CY_CHECK(!pass.create(*client.device, invalid).has_value());
    CY_REQUIRE(pass.create(*client.device, desc).has_value());
    CY_CHECK(!pass.volume().is_null());
    graph::RenderGraph unprepared(client.allocator);
    CY_CHECK_EQ(pass.declare(unprepared), graph::kInvalidResource);

    sky::CloudWeatherMap map;
    CY_REQUIRE(map.configure(8, 1500.0F).has_value());
    for (i32 z = 0; z < 8; ++z) {
        for (i32 x = 0; x < 8; ++x) {
            CY_REQUIRE(map.set(x, z, 0.95F, 0.3F, 0.86F).has_value());
        }
    }
    sky::CloudField field;
    field.map = &map;
    field.seed = 0x4A11U;
    sky::CloudLayer authored;
    authored.base_altitude = 1100.0F;
    authored.thickness = 1800.0F;
    authored.wind = {13.0F, 0.0F, -6.0F};
    CY_REQUIRE(field.layers.add(authored).has_value());
    sky::CloudDensityFrame frame;
    frame.field = &field;
    frame.eye = {-3200.0F, 140.0F, 315.0F};
    frame.time_seconds = 37.25;
    frame.quality.octaves = 3;
    CY_REQUIRE(pass.prepare(frame).has_value());
    CY_REQUIRE(dispatch(client, pass));
    const auto populated = pass.compare(frame);
    CY_REQUIRE(populated.has_value());
    CY_CHECK(populated->occupied_probes > 100U);
    CY_CHECK(populated->worst_error < 2e-5F);

    field.layers.layers[0].base_scale = 0.0F;
    CY_CHECK(!pass.prepare(frame).has_value());
    graph::RenderGraph rejected(client.allocator);
    CY_CHECK_EQ(pass.declare(rejected), graph::kInvalidResource);
    field.layers.layers[0].base_scale = authored.base_scale;

    sky::CloudDensityPass game_pass;
    desc.readback = false;
    CY_REQUIRE(game_pass.create(*client.device, desc).has_value());
    CY_REQUIRE(game_pass.prepare(frame).has_value());
    CY_REQUIRE(dispatch(client, game_pass, false));
    CY_CHECK(!game_pass.compare(frame).has_value());

    // A weather map whose edge is not a power of two, with distinct cells, seen from an eye that
    // puts most of the lattice at negative cell indices. A uniform or power-of-two map cannot tell
    // a Euclidean wrap from an unsigned remainder; this one disagrees with the CPU field if the
    // kernel wraps -61 into 35 instead of 19, as NVIDIA's Vulkan driver did for a signed `%`.
    sky::CloudWeatherMap uneven;
    CY_REQUIRE(uneven.configure(5, 1000.0F).has_value());
    for (i32 z = 0; z < 5; ++z) {
        for (i32 x = 0; x < 5; ++x) {
            const f32 coverage = 0.35F + (0.13F * static_cast<f32>(((x * 3) + (z * 7)) % 5));
            CY_REQUIRE(uneven.set(x, z, coverage, 0.4F, 0.2F * static_cast<f32>(z)).has_value());
        }
    }
    field.map = &uneven;
    frame.eye = {-21'700.0F, 140.0F, -9'400.0F};
    CY_REQUIRE(pass.prepare(frame).has_value());
    CY_REQUIRE(dispatch(client, pass));
    const auto wrapped = pass.compare(frame);
    CY_REQUIRE(wrapped.has_value());
    CY_CHECK(wrapped->occupied_probes > 100U);
    CY_CHECK(wrapped->worst_error < 2e-5F);
    field.map = &map;

    frame.field = nullptr;
    CY_REQUIRE(pass.prepare(frame).has_value());
    CY_CHECK_EQ(pass.prepared_workgroups(), 1U);
    CY_REQUIRE(dispatch(client, pass));
    const auto clear = pass.compare(frame);
    CY_REQUIRE(clear.has_value());
    CY_CHECK_EQ(clear->occupied_probes, 0U);
    CY_CHECK_EQ(client.errors, 0U);
}
