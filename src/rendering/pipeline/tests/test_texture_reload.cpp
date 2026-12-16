// SPDX-License-Identifier: MIT
// A texture asset that reloads rebuilds what derives from it. M11.e, `core-assets-and-io` — "Hot
// reload": "Reload SHALL notify dependents so derived state (GPU uploads, material instances, shader
// pipelines) is rebuilt", and "re-import fails ... THEN the previously loaded asset SHALL remain in
// use and a diagnostic SHALL be logged".
//
// These cases run on the null device, so they hold on every CI leg: the upload, the slot, the
// material parameter rewritten, the old slot given back, and the refusal that leaves all of it
// alone. Whether the frame then SHOWS the new pixels is a picture, and `render.forward_material_
// texture`'s "an edited texture asset reaches the materials that sample it without a restart" is
// that picture.

#include "texture_asset_fixture.h"

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/assets/identity.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/material/material.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/rendering/pipeline/texture_reload.h>
#include <cy/servers/render/server.h>
#include <cy/test/test.h>

using namespace cy;
using namespace cy::pipeline_test;
using rendering::pipeline::MaterialTextureTable;
using rendering::pipeline::MaterialTextureUse;
using rendering::pipeline::TextureAssetReloader;
using rendering::pipeline::TextureReloadResult;

namespace {

constexpr u32 kExtent = 8;
constexpr u32 kInstances = 3;

Allocator& gpu() noexcept {
    return system_allocator(MemoryDomain::Gpu);
}

/// One level of a flat colour, as a cooked texture payload.
[[nodiscard]] Array<u8> flat_texture(u8 red, u8 green, u8 blue) {
    Array<u8> level(gpu());
    CY_REQUIRE(level.resize(static_cast<usize>(kExtent) * kExtent * 4U).has_value());
    for (usize texel = 0; texel < level.size(); texel += 4) {
        level[texel + 0] = red;
        level[texel + 1] = green;
        level[texel + 2] = blue;
        level[texel + 3] = 255;
    }
    Array<u8> payload(gpu());
    CY_REQUIRE(cooked_rgba8_texture(kExtent, kExtent, 1, level.span(), payload).has_value());
    return payload;
}

/// A null device, a render server, a texture table and a material table with `kInstances`
/// instances of a program that samples one texture.
class Scene {
public:
    Scene() : program_(gpu()), materials_(gpu()), server_(gpu()), reloader_(gpu()) {
        (void)rhi::null::register_null_backend();
        rhi::DeviceDescription description;
        description.application_name = "cy_test_texture_reload";
        device_ = rhi::create_device(gpu(), "null", description, selection_);
        CY_REQUIRE(device_.has_value());

        render::RenderServerConfig config;
        config.debug_primitive_capacity = 16;
        config.debug_label_capacity = 4;
        CY_REQUIRE(server_.configure(config).has_value());
        CY_REQUIRE(server_.initialize().has_value());

        rhi::SamplerDescription sampler;
        sampler.name = "texture reload sampler";
        CY_REQUIRE(textures_.initialize(*device_.value(), gpu(), sampler).has_value());

        CY_REQUIRE(program_
                       .initialize(Name::intern("texture reload program"),
                                   rendering::ShadingModel::Lit, rendering::BlendMode::Opaque)
                       .has_value());
        Expected<rendering::ParameterId, Error> parameter =
            program_.add_parameter("base_color_texture", rendering::ParameterKind::Texture);
        CY_REQUIRE(parameter.has_value());
        parameter_ = *parameter;
        CY_REQUIRE(materials_.initialize(8).has_value());
        for (u32& instance : instances_) {
            Expected<u32, Error> slot = materials_.allocate();
            CY_REQUIRE(slot.has_value());
            instance = *slot;
        }
    }

    ~Scene() {
        reloader_.stop();
        textures_.shutdown();
        server_.shutdown();
        if (device_.has_value()) {
            (void)device_.value()->wait_idle();
            rhi::destroy_device(gpu(), device_.value());
        }
    }

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    /// Start the reloader, track the texture and bind every instance to it.
    void bind_all(assets::AssetSystem& assets, const Ref<assets::AssetData>& texture) {
        CY_REQUIRE(reloader_.start(assets, server_, textures_).has_value());
        CY_REQUIRE(reloader_.track(texture).has_value());
        for (const u32 instance : instances_) {
            const MaterialTextureUse use{&materials_, &program_, instance, parameter_};
            CY_REQUIRE(reloader_.bind(texture->id(), use).has_value());
        }
    }

    /// The slot an instance's texture parameter holds.
    [[nodiscard]] u32 sampled_by(u32 index) const {
        Expected<u32, Error> slot = materials_.get_texture(program_, instances_[index], parameter_);
        CY_REQUIRE(slot.has_value());
        return slot.has_value() ? *slot : rhi::kInvalidBindlessIndex;
    }

    [[nodiscard]] TextureAssetReloader& reloader() noexcept { return reloader_; }
    [[nodiscard]] MaterialTextureTable& textures() noexcept { return textures_; }
    [[nodiscard]] rendering::MaterialTable& materials() noexcept { return materials_; }

private:
    rhi::BackendSelection selection_{};
    Expected<rhi::Device*, Error> device_ = fail(ErrorCode::Unavailable, "not created");
    rendering::MaterialProgram program_;
    rendering::MaterialTable materials_;
    rendering::ParameterId parameter_ = 0;
    u32 instances_[kInstances] = {};
    render::RenderServer server_;
    MaterialTextureTable textures_;
    TextureAssetReloader reloader_;
};

}  // namespace

CY_TEST_CASE("a reloaded texture asset is re-uploaded and every material instance naming it is "
             "rebuilt") {
    TextureAssetHarness harness;
    const cy::AssetId id = assets::mint_asset_id();
    const Array<u8> red = flat_texture(255, 0, 0);
    harness.publish(id, red.span());
    const Ref<assets::AssetData> texture = harness.load_and_watch(id);
    CY_REQUIRE(texture.get() != nullptr);

    Scene scene;
    scene.bind_all(harness.assets(), texture);
    const rhi::BindlessIndex before = scene.reloader().slot_of(id);
    CY_REQUIRE(before != rhi::kInvalidBindlessIndex);
    for (u32 index = 0; index < kInstances; ++index) {
        CY_CHECK_EQ(scene.sampled_by(index), before);
    }
    CY_CHECK_EQ(scene.textures().resident(), usize{1});

    // Nothing reloaded, nothing rebuilt: a frame that calls apply() every frame pays nothing.
    Expected<u32, Error> idle = scene.reloader().apply();
    CY_REQUIRE(idle.has_value());
    CY_CHECK_EQ(*idle, 0U);
    CY_CHECK(scene.reloader().outcomes().empty());

    // THE EDIT. The cooked output changes, the watcher reports it once it settles, the asset
    // system reloads it in place, and the reloader is told.
    scene.materials().clear_dirty();
    const Array<u8> blue = flat_texture(0, 0, 255);
    harness.publish(id, blue.span());
    CY_CHECK_EQ(harness.settle(), 1U);
    CY_CHECK_EQ(harness.reload_failures(), 0U);

    Expected<u32, Error> applied = scene.reloader().apply();
    CY_REQUIRE(applied.has_value());
    CY_CHECK_EQ(*applied, 1U);
    CY_REQUIRE(scene.reloader().outcomes().size() == 1);
    const auto& outcome = scene.reloader().outcomes()[0];
    CY_CHECK(outcome.result == TextureReloadResult::Applied);
    CY_CHECK(outcome.id == id);
    CY_CHECK_EQ(outcome.previous_slot, before);
    CY_CHECK_EQ(outcome.instances_rebuilt, kInstances);

    // Every instance names the new image, and the material table has a change to upload.
    const rhi::BindlessIndex after = scene.reloader().slot_of(id);
    CY_CHECK_EQ(outcome.slot, after);
    for (u32 index = 0; index < kInstances; ++index) {
        CY_CHECK_EQ(scene.sampled_by(index), after);
    }
    u32 offset = 0;
    u32 size = 0;
    CY_CHECK(scene.materials().dirty_range(offset, size));
    CY_CHECK(size > 0);

    // The old image went back: one texture resident, not two.
    CY_CHECK_EQ(scene.textures().resident(), usize{1});
    CY_CHECK_EQ(scene.reloader().stats().applied, 1U);
    CY_CHECK_EQ(scene.reloader().stats().instances_rebuilt, u64{kInstances});
}

CY_TEST_CASE("a reloaded texture that does not decode keeps the old texture bound and says why") {
    TextureAssetHarness harness;
    const cy::AssetId id = assets::mint_asset_id();
    const Array<u8> red = flat_texture(255, 0, 0);
    harness.publish(id, red.span());
    const Ref<assets::AssetData> texture = harness.load_and_watch(id);
    CY_REQUIRE(texture.get() != nullptr);

    Scene scene;
    scene.bind_all(harness.assets(), texture);
    const rhi::BindlessIndex before = scene.reloader().slot_of(id);

    // A file caught mid-write: a texture header that promises more levels than arrived. The asset
    // system reads it — the bytes are a well-formed cooked asset — and only the texture decoder can
    // tell it is not a texture.
    Array<u8> truncated(gpu());
    CY_REQUIRE(truncated.append(Span<const u8>(red.data(), red.size() / 2)).has_value());
    harness.publish(id, truncated.span());
    CY_CHECK_EQ(harness.settle(), 1U);

    Expected<u32, Error> applied = scene.reloader().apply();
    CY_REQUIRE(applied.has_value());
    CY_CHECK_EQ(*applied, 0U);
    CY_REQUIRE(scene.reloader().outcomes().size() == 1);
    const auto& outcome = scene.reloader().outcomes()[0];
    CY_CHECK(outcome.result == TextureReloadResult::Refused);
    CY_CHECK(outcome.reason[0] != '\0');
    CY_CHECK_EQ(outcome.slot, before);

    // THE OLD TEXTURE IS STILL IN USE: same slot, every instance still naming it, one resident.
    CY_CHECK_EQ(scene.reloader().slot_of(id), before);
    for (u32 index = 0; index < kInstances; ++index) {
        CY_CHECK_EQ(scene.sampled_by(index), before);
    }
    CY_CHECK_EQ(scene.textures().resident(), usize{1});
    CY_CHECK_EQ(scene.reloader().stats().refused, 1U);

    // And the next good save goes through: a refusal is not a stuck state.
    const Array<u8> green = flat_texture(0, 255, 0);
    harness.publish(id, green.span());
    CY_CHECK_EQ(harness.settle(), 1U);
    Expected<u32, Error> recovered = scene.reloader().apply();
    CY_REQUIRE(recovered.has_value());
    CY_CHECK_EQ(*recovered, 1U);
    CY_CHECK(scene.reloader().slot_of(id) != rhi::kInvalidBindlessIndex);
    CY_CHECK_EQ(scene.sampled_by(0), scene.reloader().slot_of(id));
}

CY_TEST_CASE("a cooked texture payload decodes to its format, extent and levels, and a short one "
             "is refused") {
    const Array<u8> red = flat_texture(255, 0, 0);
    Expected<rendering::pipeline::CookedTextureView, Error> view =
        rendering::pipeline::decode_cooked_texture(red.span());
    CY_REQUIRE(view.has_value());
    CY_CHECK(view->format == render::TextureFormat::Rgba8Unorm);
    CY_CHECK_EQ(view->width, kExtent);
    CY_CHECK_EQ(view->height, kExtent);
    CY_CHECK_EQ(view->mip_levels, u16{1});
    CY_CHECK_EQ(view->pixels.size(), usize{kExtent} * kExtent * 4U);
    CY_CHECK_EQ(view->pixels[0], u8{255});

    CY_CHECK_FALSE(rendering::pipeline::decode_cooked_texture(
                       Span<const u8>(red.data(), red.size() - 1))
                       .has_value());
    CY_CHECK_FALSE(rendering::pipeline::decode_cooked_texture(Span<const u8>(red.data(), 12))
                       .has_value());
}
