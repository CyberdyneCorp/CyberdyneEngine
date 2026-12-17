// SPDX-License-Identifier: MIT
// A texture source edited in a running editor reaches the material instances that sample it. M11.e,
// `core-assets-and-io` — "Hot reload", scenario "Texture edited while running": "WHEN a texture's
// source file changes in the editor THEN it SHALL be re-imported and the runtime asset updated in
// place, with materials referencing it showing the new content without a restart".
//
// Every link of the chain an editor runs, end to end and on the null device so it holds on every CI
// leg: the source is imported by the real pipeline, served to the asset system by the cooked mount,
// loaded and made resident by the texture reloader, bound to material instances; then the source is
// edited, the live import session re-imports it and reloads the resident asset, and the reloader
// rebuilds the upload and the instances. The picture that results is `render.forward_material_
// texture`'s "an edited texture asset reaches the materials that sample it without a restart".
//
// It is also where the importer's cooked texture and the runtime's decoder are held to one layout:
// the payload decoded here is the one `import_texture` wrote.

#include <cy/backends/rhi/backend.h>
#include <cy/backends/rhi/null/null_device.h>
#include <cy/core/assets/asset_system.h>
#include <cy/core/assets/cooked_mount.h>
#include <cy/core/assets/derived_cache.h>
#include <cy/core/assets/file.h>
#include <cy/core/assets/vfs.h>
#include <cy/core/assets/watch.h>
#include <cy/core/jobs/async.h>
#include <cy/core/jobs/job_system.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/import/live_import.h>
#include <cy/import/pipeline.h>
#include <cy/import/texture.h>
#include <cy/rendering/material/material.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/rendering/pipeline/texture_reload.h>
#include <cy/servers/render/server.h>
#include <cy/test/test.h>

#include <atomic>
#include <cstdio>
#include <string>
#include <vector>

using namespace cy;
using namespace cy::import;

namespace {

Allocator& gpu() noexcept {
    return system_allocator(MemoryDomain::Gpu);
}

class Scratch {
public:
    explicit Scratch(const char* label) {
        static std::atomic<unsigned> serial{0};
        char buffer[256] = {};
        (void)std::snprintf(buffer, sizeof(buffer), "cy_import_live_texture_%s_%u", label,
                            serial.fetch_add(1));
        path_ = buffer;
        (void)assets::fs::remove_directory_recursive(path_.c_str());
        CY_REQUIRE(assets::fs::create_directories(path_.c_str()).has_value());
    }
    ~Scratch() { (void)assets::fs::remove_directory_recursive(path_.c_str()); }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    [[nodiscard]] std::string file(const char* name) const { return path_ + "/" + name; }

private:
    std::string path_;
};

/// A 4x4 Targa, one colour.
std::vector<u8> targa(u8 red, u8 green, u8 blue) {
    std::vector<u8> bytes(18, 0);
    bytes[2] = 2;
    bytes[12] = 4;
    bytes[14] = 4;
    bytes[16] = 32;
    bytes[17] = 0x20;
    for (usize index = 0; index < 16; ++index) {
        bytes.push_back(blue);
        bytes.push_back(green);
        bytes.push_back(red);
        bytes.push_back(255);
    }
    return bytes;
}

void write_file(const std::string& path, const std::vector<u8>& bytes) {
    const std::string::size_type slash = path.rfind('/');
    CY_REQUIRE(assets::fs::create_directories(path.substr(0, slash).c_str()).has_value());
    CY_REQUIRE(assets::fs::write_atomic(path.c_str(), bytes.data(), bytes.size()).has_value());
}

[[nodiscard]] assets::VirtualPath vpath(std::string_view text) {
    return assets::VirtualPath::normalise(text).value();
}

/// The decoded level 0 of a resident texture asset, for comparing before with after.
[[nodiscard]] std::vector<u8> level_zero(const assets::AssetData& asset) {
    auto view = rendering::pipeline::decode_cooked_texture(asset.bytes());
    CY_REQUIRE(view.has_value());
    if (!view.has_value()) {
        return {};
    }
    const u64 bytes = render::texture_format_byte_size(view->format, view->width, view->height);
    return {view->pixels.data(), view->pixels.data() + bytes};
}

}  // namespace

CY_TEST_CASE("live: an edited texture source reaches the material instances that sample it") {
    Scratch scratch("edit");
    const std::string project = scratch.file("project");
    const std::string cooked = scratch.file("cooked");
    write_file(project + "/textures/stone.tga", targa(200, 40, 40));

    // --- The importer, and the asset system over its output -------------------------------------
    ImporterRegistry registry;
    CY_REQUIRE(register_builtin_importers(registry).has_value());
    assets::DerivedCache cache;
    const std::string cache_root = scratch.file("cache");
    assets::DerivedCacheTiers tiers;
    tiers.local = cache_root.c_str();
    CY_REQUIRE(cache.configure(tiers).has_value());
    ImportPipeline pipeline(registry, cache);
    CY_REQUIRE(pipeline.set_project_root(project).has_value());
    CY_REQUIRE(pipeline.set_output_directory(cooked).has_value());
    const ImportSettings settings;
    auto imported = pipeline.import_file(vpath("textures/stone.tga"), settings);
    CY_REQUIRE(imported.has_value());
    CY_REQUIRE(imported->succeeded());
    const cy::AssetId id = imported->id;

    jobs::JobSystem jobs;
    jobs::JobSystemConfig job_config;
    job_config.worker_count = 2;
    CY_REQUIRE(jobs.start(job_config).has_value());
    jobs::AsyncService async;
    CY_REQUIRE(async.start(jobs).has_value());
    assets::VirtualFileSystem content;
    {
        auto mount = assets::CookedDirectoryMount::create(cooked.c_str());
        CY_REQUIRE(mount.has_value());
        CY_REQUIRE(content.mount_owned(std::move(mount.value()), 0).has_value());
    }
    assets::AssetSystem assets;
    CY_REQUIRE(assets.start(jobs, async, content, assets::AssetSystemConfig{}).has_value());
    auto loaded = assets.load(id);
    CY_REQUIRE(loaded.has_value());
    const std::vector<u8> original = level_zero(*loaded.value());

    // --- The device side: a texture table, a material table, two instances bound to the asset ---
    (void)rhi::null::register_null_backend();
    rhi::DeviceDescription description;
    description.application_name = "cy_test_import_live_texture";
    rhi::BackendSelection selection{};
    Expected<rhi::Device*, Error> device =
        rhi::create_device(gpu(), "null", description, selection);
    CY_REQUIRE(device.has_value());
    render::RenderServer server(gpu());
    render::RenderServerConfig server_config;
    server_config.debug_primitive_capacity = 16;
    server_config.debug_label_capacity = 4;
    CY_REQUIRE(server.configure(server_config).has_value());
    CY_REQUIRE(server.initialize().has_value());
    rendering::pipeline::MaterialTextureTable textures;
    rhi::SamplerDescription sampler;
    sampler.name = "live texture sampler";
    CY_REQUIRE(textures.initialize(*device.value(), gpu(), sampler).has_value());

    rendering::MaterialProgram program(gpu());
    CY_REQUIRE(program
                   .initialize(Name::intern("live texture program"), rendering::ShadingModel::Lit,
                               rendering::BlendMode::Opaque)
                   .has_value());
    auto parameter = program.add_parameter("base_color_texture", rendering::ParameterKind::Texture);
    CY_REQUIRE(parameter.has_value());
    rendering::MaterialTable materials(gpu());
    CY_REQUIRE(materials.initialize(4).has_value());
    auto first = materials.allocate();
    CY_REQUIRE(first.has_value());
    auto second = materials.instantiate(*first);
    CY_REQUIRE(second.has_value());

    rendering::pipeline::TextureAssetReloader reloader(gpu());
    CY_REQUIRE(reloader.start(assets, server, textures).has_value());
    CY_REQUIRE(reloader.track(*loaded).has_value());
    for (const u32 instance : {*first, *second}) {
        CY_REQUIRE(reloader.bind(id, {&materials, &program, instance, *parameter}).has_value());
    }
    const rhi::BindlessIndex before = reloader.slot_of(id);
    CY_REQUIRE(before != rhi::kInvalidBindlessIndex);

    // --- The editor: a live import session over the source, bound to the asset system -----------
    assets::VirtualFileSystem sources;
    {
        auto mount =
            assets::DirectoryMount::create(project.c_str(), assets::MountKind::Project, false);
        CY_REQUIRE(mount.has_value());
        CY_REQUIRE(sources.mount_owned(std::move(mount.value()), 0).has_value());
    }
    assets::FileWatcher watcher(current_allocator());
    assets::FileWatcherConfig watch_config;
    watch_config.settle_ns = 0;  // the test's clock is the only writer
    CY_REQUIRE(watcher.start(sources, watch_config).has_value());
    LiveImportSession session(pipeline, watcher);
    session.bind(&assets);
    CY_REQUIRE(session.register_source(vpath("textures/stone.tga")).has_value());
    CY_REQUIRE(session.watch(vpath("textures")).has_value());
    CY_REQUIRE(session.prime(0).has_value());

    // THE EDIT, saved in the editor.
    write_file(project + "/textures/stone.tga", targa(20, 40, 220));
    auto edited = session.poll(1'000'000, settings);
    CY_REQUIRE(edited.has_value());
    CY_CHECK_EQ(*edited, usize{1});
    CY_REQUIRE(session.last_edits().size() == 1);
    CY_CHECK(session.last_edits()[0].outcome == LiveEditOutcome::Applied);

    // The runtime asset was updated in place: the `Ref` taken before the edit decodes to new
    // pixels.
    const std::vector<u8> replaced = level_zero(*loaded.value());
    CY_CHECK(!replaced.empty());
    CY_CHECK(replaced != original);

    // And the derived state is rebuilt: a new image, both material instances naming it.
    auto applied = reloader.apply();
    CY_REQUIRE(applied.has_value());
    CY_CHECK_EQ(*applied, 1U);
    CY_REQUIRE(reloader.outcomes().size() == 1);
    CY_CHECK(reloader.outcomes()[0].result == rendering::pipeline::TextureReloadResult::Applied);
    CY_CHECK_EQ(reloader.outcomes()[0].instances_rebuilt, 2U);
    const rhi::BindlessIndex after = reloader.slot_of(id);
    CY_CHECK_EQ(reloader.outcomes()[0].previous_slot, before);
    for (const u32 instance : {*first, *second}) {
        auto slot = materials.get_texture(program, instance, *parameter);
        CY_REQUIRE(slot.has_value());
        CY_CHECK_EQ(*slot, after);
    }
    CY_CHECK_EQ(textures.resident(), usize{1});

    reloader.stop();
    textures.shutdown();
    server.shutdown();
    (void)device.value()->wait_idle();
    rhi::destroy_device(gpu(), device.value());
    assets.shutdown();
    async.stop();
    jobs.shutdown();
}
