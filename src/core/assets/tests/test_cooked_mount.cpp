// SPDX-License-Identifier: MIT
// The importer's loose output, served where the asset system loads from. M11.e,
// `core-assets-and-io` — "Hot reload": a running editor must be able to load what it just imported
// through the asset system, and reload it there, or there is nothing resident for a reload to
// replace.

#include "temp_dir.h"

#include <cy/core/assets/asset_system.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/assets/cooked_mount.h>
#include <cy/core/assets/identity.h>
#include <cy/core/assets/package.h>
#include <cy/core/jobs/async.h>
#include <cy/core/jobs/job_system.h>
#include <cy/test/test.h>

#include <string>
#include <string_view>
#include <vector>

using namespace cy::assets;

namespace {

/// Publish `text` as the pipeline does: a cooked asset at `<directory>/<id>.cyasset`.
void publish(const test::TempDir& directory, cy::AssetId id, std::string_view text) {
    cy::Array<cy::u8> cooked(cy::current_allocator());
    CY_REQUIRE(write_cooked_asset(AssetKind::Binary, VariantKey::any(),
                                  cy::Span<const cy::u8>(
                                      reinterpret_cast<const cy::u8*>(text.data()), text.size()),
                                  cooked)
                   .has_value());
    char name[cy::AssetId::kTextLength + 1] = {};
    (void)id.format(name);
    const std::string path = directory.file(name) + kCookedAssetExtension;
    CY_REQUIRE(fs::write_atomic(path.c_str(), cooked.data(), cooked.size()).has_value());
}

[[nodiscard]] std::string payload_of(const AssetData& data) {
    auto payload = read_cooked_payload(data.bytes().data(), data.size(), true);
    CY_REQUIRE(payload.has_value());
    return payload.has_value()
               ? std::string(reinterpret_cast<const char*>(payload->data()), payload->size())
               : std::string();
}

}  // namespace

CY_TEST_CASE("the cooked mount serves an imported asset at the path the asset system loads") {
    const test::TempDir directory("cooked_mount_paths");
    const cy::AssetId id = mint_asset_id();
    publish(directory, id, "cooked");
    // The pipeline's sidecars and a stray file sit beside the cooked assets; none is an asset.
    CY_REQUIRE(fs::write_atomic(directory.file("notes.txt").c_str(), "x", 1).has_value());

    auto mount = CookedDirectoryMount::create(directory.c_str());
    CY_REQUIRE(mount.has_value());
    const auto served = package_entry_path(id, VariantKey::any());
    CY_REQUIRE(served.has_value());
    CY_CHECK(mount.value()->contains(*served));
    CY_CHECK(mount.value()->size_of(*served).has_value());

    // A variant's path, a path outside the package root and an id with no file are not served.
    auto variant = VariantKey::parse("desktop");
    CY_REQUIRE(variant.has_value());
    const auto with_variant = package_entry_path(id, *variant);
    CY_REQUIRE(with_variant.has_value());
    CY_CHECK_FALSE(mount.value()->contains(*with_variant));
    const auto elsewhere = VirtualPath::normalise("notes.txt");
    CY_REQUIRE(elsewhere.has_value());
    CY_CHECK_FALSE(mount.value()->contains(*elsewhere));
    const auto absent = package_entry_path(mint_asset_id(), VariantKey::any());
    CY_REQUIRE(absent.has_value());
    CY_CHECK_FALSE(mount.value()->contains(*absent));

    // Enumerating the package root lists the cooked asset under its served path, and nothing else.
    std::vector<std::string> listed;
    const auto root = VirtualPath::normalise(kPackageMountRoot);
    CY_REQUIRE(root.has_value());
    CY_REQUIRE(mount.value()
                   ->enumerate(
                       *root, false,
                       [](void* user, const VirtualEntry& entry) noexcept {
                           static_cast<std::vector<std::string>*>(user)->emplace_back(
                               entry.path->view());
                           return true;
                       },
                       &listed)
                   .has_value());
    CY_REQUIRE(listed.size() == 1);
    CY_CHECK(listed.front() == served->view());

    // A directory that does not exist is refused at creation, not at the first missing asset.
    CY_CHECK_FALSE(CookedDirectoryMount::create(directory.file("missing").c_str()).has_value());
}

CY_TEST_CASE(
    "an asset imported into the cooked directory loads, and reloads, through the asset "
    "system") {
    const test::TempDir directory("cooked_mount_load");
    const cy::AssetId id = mint_asset_id();
    publish(directory, id, "first import");

    cy::jobs::JobSystem jobs;
    cy::jobs::JobSystemConfig job_config;
    job_config.worker_count = 2;
    CY_REQUIRE(jobs.start(job_config).has_value());
    cy::jobs::AsyncService async;
    CY_REQUIRE(async.start(jobs).has_value());
    VirtualFileSystem files;
    auto mount = CookedDirectoryMount::create(directory.c_str());
    CY_REQUIRE(mount.has_value());
    CY_REQUIRE(files.mount_owned(std::move(mount.value()), 0).has_value());
    AssetSystem assets;
    CY_REQUIRE(assets.start(jobs, async, files, AssetSystemConfig{}).has_value());

    {
        const auto loaded = assets.load(id);
        CY_REQUIRE(loaded.has_value());
        CY_CHECK_FALSE(loaded.value()->is_placeholder());
        CY_CHECK(payload_of(*loaded.value()) == "first import");

        // A re-import rewrites the file; the reload replaces the bytes behind the same `Ref`.
        publish(directory, id, "second import, longer");
        CY_REQUIRE(assets.reload(id).has_value());
        CY_CHECK(payload_of(*loaded.value()) == "second import, longer");
    }

    assets.shutdown();
    async.stop();
    jobs.shutdown();
}
