// SPDX-License-Identifier: MIT
#pragma once
// A texture asset as a running development build has one: cooked bytes in the namespace, a loaded
// `Ref`, and a watcher over the cooked output that turns an edit into `AssetSystem::reload`. Shared
// by `render.pipeline`'s null-device cases and `render.forward_material_texture`'s device case.

#include <cy/core/assets/asset_system.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/assets/package.h>
#include <cy/core/assets/vfs.h>
#include <cy/core/assets/watch.h>
#include <cy/core/jobs/async.h>
#include <cy/core/jobs/job_system.h>
#include <cy/core/memory/array.h>
#include <cy/core/memory/system_allocator.h>
#include <cy/rendering/pipeline/texture_reload.h>
#include <cy/servers/render/types.h>
#include <cy/test/test.h>

namespace cy::pipeline_test {

/// The importer's cooked texture payload for an uncompressed RGBA8 chain: the header
/// `cy::import::CookedTexture` describes, then the levels.
[[nodiscard]] inline Status cooked_rgba8_texture(u32 width, u32 height, u16 mip_levels,
                                                 Span<const u8> levels, Array<u8>& out) noexcept {
    u8 header[20] = {};
    const auto put = [&header](usize at, u32 value) noexcept {
        for (u32 index = 0; index < 4; ++index) {
            header[at + index] = static_cast<u8>((value >> (index * 8U)) & 0xFFU);
        }
    };
    put(0, rendering::pipeline::kCookedTextureVersion);
    header[4] = 3;  // RGBA8
    header[6] = 0;  // not encoded: the levels are RGBA8
    header[7] = 0;  // linear
    put(8, width);
    put(12, height);
    put(16, mip_levels);
    out.clear();
    if (Status added = out.append(Span<const u8>(header, sizeof(header))); !added) {
        return added;
    }
    return out.append(levels);
}

/// A loaded texture asset over a memory mount, and the watch that reloads it.
class TextureAssetHarness {
public:
    TextureAssetHarness() {
        jobs::JobSystemConfig config;
        config.worker_count = 2;
        CY_REQUIRE(jobs_.start(config).has_value());
        CY_REQUIRE(async_.start(jobs_).has_value());
        auto mount = make_unique<assets::MemoryMount>(current_allocator(), "cooked");
        CY_REQUIRE(mount.has_value());
        memory_ = mount.value().get();
        CY_REQUIRE(files_.mount_owned(std::move(mount.value()), 0).has_value());
        CY_REQUIRE(assets_.start(jobs_, async_, files_, assets::AssetSystemConfig{}).has_value());
    }

    ~TextureAssetHarness() {
        watcher_.stop();
        assets_.shutdown();
        async_.stop();
        jobs_.shutdown();
    }

    TextureAssetHarness(const TextureAssetHarness&) = delete;
    TextureAssetHarness& operator=(const TextureAssetHarness&) = delete;

    /// Write a cooked texture where the loader looks for `id`, wrapped in the cooked-asset header
    /// exactly as the importer writes a `.cyasset`.
    void publish(cy::AssetId id, Span<const u8> texture_payload) {
        Array<u8> cooked(current_allocator());
        CY_REQUIRE(assets::write_cooked_asset(assets::AssetKind::Texture, assets::VariantKey::any(),
                                              texture_payload, cooked)
                       .has_value());
        auto path = assets::package_entry_path(id, assets::VariantKey::any());
        CY_REQUIRE(path.has_value());
        CY_REQUIRE(memory_->add(path.value(), cooked.data(), cooked.size()).has_value());
    }

    /// Load it, and watch its cooked output from now on.
    [[nodiscard]] Ref<assets::AssetData> load_and_watch(cy::AssetId id) {
        Expected<Ref<assets::AssetData>, Error> loaded = assets_.load(id);
        CY_REQUIRE(loaded.has_value());
        watched_ = id;
        CY_REQUIRE(watcher_.start(files_, assets::FileWatcherConfig{}).has_value());
        auto path = assets::package_entry_path(id, assets::VariantKey::any());
        CY_REQUIRE(path.has_value());
        CY_REQUIRE(watcher_.watch(path.value()).has_value());
        CY_REQUIRE(watcher_.prime(now_ns_).has_value());
        return loaded.has_value() ? *loaded : Ref<assets::AssetData>{};
    }

    /// Poll the watcher across its settle period, as an editor tick does, reloading what changed.
    /// Returns how many reloads the watcher caused.
    [[nodiscard]] u32 settle() {
        u32 reloads = 0;
        for (u32 poll = 0; poll < 3; ++poll) {
            now_ns_ += 200'000'000;  // longer than the default settle period
            Expected<u32, Error> seen =
                watcher_.poll(now_ns_, &TextureAssetHarness::on_change, this);
            CY_REQUIRE(seen.has_value());
            reloads += seen.has_value() ? *seen : 0U;
        }
        return reloads;
    }

    [[nodiscard]] assets::AssetSystem& assets() noexcept { return assets_; }
    [[nodiscard]] u32 reload_failures() const noexcept { return reload_failures_; }

private:
    static void on_change(void* user, const assets::WatchEvent& event) noexcept {
        auto* self = static_cast<TextureAssetHarness*>(user);
        if (event.change != assets::FileChange::Modified) {
            return;
        }
        if (!self->assets_.reload(self->watched_)) {
            ++self->reload_failures_;
        }
    }

    jobs::JobSystem jobs_;
    jobs::AsyncService async_;
    assets::VirtualFileSystem files_;
    assets::MemoryMount* memory_ = nullptr;
    assets::AssetSystem assets_;
    assets::FileWatcher watcher_{current_allocator()};
    cy::AssetId watched_;
    i64 now_ns_ = 1'000'000'000;
    u32 reload_failures_ = 0;
};

}  // namespace cy::pipeline_test
