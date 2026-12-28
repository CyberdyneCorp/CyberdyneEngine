// SPDX-License-Identifier: MIT
// `integration.table_uploads`: a table a module uploads between two of the host's frames leaves the
// device's frame ring to the host.
//
// Each table here used to copy its texels in a device frame of its own — `begin_frame`, submit,
// `wait_idle`, `end_frame` — which advanced the ring behind the host's back: the host's next frame
// ran in the slot its previous one had used. `UiRenderer::upload_atlas` did the same and the device
// was lost (`fix-ui-atlas-upload-frame`); `integration.ui_atlas_upload` holds that one.
//
// The property is the ring's, so it is checked on the null device, on every leg: an upload begins
// no frame, and the host's frames take the slots in order whatever is uploaded between them. What a
// null device cannot show — that nothing retired is freed early — is `smoke.vulkan_frame`'s.

#include <cy/backends/rhi/device.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/decals/decal_table.h>
#include <cy/rendering/gi/irradiance_volume.h>
#include <cy/rendering/grading/grading_renderer.h>
#include <cy/rendering/graph/graph.h>
#include <cy/rendering/graph/upload.h>
#include <cy/rendering/light_probes/probe_volume_texture.h>
#include <cy/rendering/lightmap_bake/bake.h>
#include <cy/rendering/lightmaps/gi_debug_overlay.h>
#include <cy/rendering/lightmaps/lightmap_textures.h>
#include <cy/rendering/lights_gpu/ltc_texture.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/servers/render/server.h>
#include <cy/test/test.h>

#include <vector>

using namespace cy;

namespace {

Allocator& allocator() noexcept {
    return system_allocator(MemoryDomain::Engine);
}

/// A null device and a host that runs frames on it: `frames_out_of_order` counts the ones that did
/// not take the slot after the one before.
class Host {
public:
    Host() noexcept
        : allocator_(system_allocator(MemoryDomain::Gpu)),
          device_(rhi::null::create_null_device(allocator_, rhi::DeviceDescription{})) {}
    ~Host() {
        if (device_.has_value()) {
            rhi::null::destroy_null_device(allocator_, device_.value());
        }
    }
    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;
    Host(Host&&) = delete;
    Host& operator=(Host&&) = delete;

    [[nodiscard]] bool ok() const noexcept { return device_.has_value(); }
    [[nodiscard]] rhi::Device& device() const noexcept { return *device_.value(); }

    void frame() noexcept {
        const Expected<u32, Error> slot = device().begin_frame();
        const bool ran = slot.has_value() && device().end_frame().has_value();
        out_of_order_ += ran && *slot == frames_ % device().frames_in_flight() ? 0U : 1U;
        ++frames_;
    }
    [[nodiscard]] u32 frames_out_of_order() const noexcept { return out_of_order_; }
    [[nodiscard]] u64 frames() const noexcept { return frames_; }

private:
    Allocator& allocator_;
    Expected<rhi::Device*, Error> device_;
    u64 frames_ = 0;
    u32 out_of_order_ = 0;
};

/// A frame, `upload`, a frame, three times over. The upload must submit — one that copied nothing
/// would hold the ring trivially — and the ring must be the host's.
template <typename Upload>
void check_ring_is_the_hosts(Host& host, Upload&& upload) {
    for (u32 round = 0; round < 3; ++round) {
        host.frame();
        const u64 submissions = host.device().statistics().submissions;
        const Status uploaded = upload(round);
        CY_REQUIRE(uploaded.has_value());
        CY_CHECK(host.device().statistics().submissions > submissions);
        host.frame();
    }
    CY_CHECK_EQ(host.frames_out_of_order(), 0U);
    CY_CHECK_EQ(host.device().statistics().frames_begun, host.frames());
    CY_CHECK_EQ(host.device().frame_index(), host.frames());
}

/// Make a 4 x 4 texture and upload it as a batch of one.
[[nodiscard]] Status upload_material(render::RenderServer& server,
                                     rendering::pipeline::MaterialTextureTable& table) {
    render::TextureRecord record;
    record.format = render::TextureFormat::Rgba8Unorm;
    record.width = 4;
    record.height = 4;
    const Expected<render::TextureHandle, Error> texture = server.create_texture(record);
    if (!texture) {
        return make_unexpected(texture.error());
    }
    const std::vector<u8> pixels(64, u8{200});
    const rendering::pipeline::TextureUpload upload{*texture, {pixels.data(), pixels.size()}};
    return table.upload(server, {&upload, 1});
}

}  // namespace

CY_TEST_CASE("table uploads: material textures leave the frame ring alone") {
    Host host;
    CY_REQUIRE(host.ok());
    render::RenderServer server(allocator());
    CY_REQUIRE(server.initialize().has_value());
    rendering::pipeline::MaterialTextureTable table;
    CY_REQUIRE(table.initialize(host.device(), allocator(), rhi::SamplerDescription{}).has_value());
    check_ring_is_the_hosts(host, [&](u32) -> Status { return upload_material(server, table); });
    table.shutdown();
}

CY_TEST_CASE("table uploads: textures loaded one at a time share their staging") {
    // A buffer given back is freed when the host's frames have come round, and a level that loads
    // its textures runs none: one staging buffer a texture would hold them all at once.
    Host host;
    CY_REQUIRE(host.ok());
    render::RenderServer server(allocator());
    CY_REQUIRE(server.initialize().has_value());
    rendering::pipeline::MaterialTextureTable table;
    CY_REQUIRE(table.initialize(host.device(), allocator(), rhi::SamplerDescription{}).has_value());
    const u64 freed = host.device().statistics().resources_freed;
    for (u32 index = 0; index < 8; ++index) {
        CY_REQUIRE(upload_material(server, table).has_value());
    }
    CY_CHECK_EQ(table.resident(), 8U);
    CY_CHECK_EQ(host.device().statistics().resources_freed, freed);
    table.shutdown();
}

CY_TEST_CASE("table uploads: the decal table leaves the frame ring alone") {
    Host host;
    CY_REQUIRE(host.ok());
    rendering::decals::DecalTableTexture table;
    table.initialize(host.device(), allocator());
    std::vector<u32> words(rendering::decals::kDecalTableWidth, 0U);
    words[0] = rendering::decals::kDecalMagic;
    check_ring_is_the_hosts(
        host, [&](u32) -> Status { return table.upload({words.data(), words.size()}); });
    table.shutdown();
}

CY_TEST_CASE("table uploads: a grading table leaves the frame ring alone") {
    Host host;
    CY_REQUIRE(host.ok());
    rendering::grading::GradingRenderer grading;
    rendering::grading::GradingRendererDescription description;
    description.output_format = rhi::Format::Rgba8Unorm;
    CY_REQUIRE(grading.initialize(host.device(), allocator(), description).has_value());
    const std::vector<Vec3> table(8, Vec3{0.5F, 0.25F, 0.125F});
    check_ring_is_the_hosts(
        host, [&](u32) -> Status { return grading.force_lut({table.data(), table.size()}, 2); });
    grading.shutdown();
}

CY_TEST_CASE("table uploads: an irradiance volume leaves the frame ring alone") {
    Host host;
    CY_REQUIRE(host.ok());
    rendering::light_probes::ProbeVolumeTexture texture;
    texture.initialize(host.device(), allocator());
    rendering::gi::IrradianceVolume volume;
    rendering::gi::IrradianceVolumeSettings settings;
    settings.rays_per_probe = 4;
    CY_REQUIRE(volume.configure(settings).has_value());
    check_ring_is_the_hosts(host, [&](u32) -> Status {
        // Captured again each round: an unchanged volume is not copied again.
        (void)volume.capture_all({});
        return texture.upload(volume);
    });
    texture.shutdown();
}

CY_TEST_CASE("table uploads: a lightmap leaves the frame ring alone") {
    Host host;
    CY_REQUIRE(host.ok());
    rendering::lightmaps::LightmapTextures textures;
    textures.initialize(host.device(), allocator());
    check_ring_is_the_hosts(host, [&](u32 round) -> Status {
        rendering::lightmap_bake::BakedLightmap lightmap;
        lightmap.texels.width = 4;
        lightmap.texels.height = 4;
        lightmap.texels.planes = 1;
        if (Status sized = lightmap.texels.texels.resize(16); !sized) {
            return sized;
        }
        // Another value each round: an unchanged lightmap is not copied again.
        lightmap.texels.texels[0] = Vec4{static_cast<f32>(round), 0.0F, 0.0F, 1.0F};
        return textures.upload(lightmap);
    });
    textures.shutdown();
}

CY_TEST_CASE("table uploads: the GI debug overlay leaves the frame ring alone") {
    Host host;
    CY_REQUIRE(host.ok());
    rendering::lightmaps::GiDebugOverlayTexture overlay;
    overlay.initialize(host.device(), allocator());
    const std::vector<u32> texels(16, 0xFF00FF00U);
    check_ring_is_the_hosts(
        host, [&](u32) -> Status { return overlay.upload({texels.data(), texels.size()}, 4, 4); });
    overlay.shutdown();
}

CY_TEST_CASE("table uploads: the LTC table leaves the frame ring alone") {
    Host host;
    CY_REQUIRE(host.ok());
    rendering::LtcTable table;
    table.build();
    rendering::lights_gpu::LtcTableTexture texture;
    texture.initialize(host.device(), allocator());
    check_ring_is_the_hosts(host, [&](u32) -> Status { return texture.upload(table); });
    texture.shutdown();
}
