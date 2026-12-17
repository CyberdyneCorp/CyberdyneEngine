// SPDX-License-Identifier: MIT
#pragma once
// A texture asset edited while the engine runs: the derived state rebuilt, the materials that
// sample it showing the new content. M11.e, `core-assets-and-io` — "Hot reload".
//
// ================================================================================================
// THE HALF OF THE REQUIREMENT THAT HAD NO CONSUMER
// ================================================================================================
//
// > In development builds, the asset system SHALL watch source files and cooked outputs and reload
// > changed assets in place, preserving existing `Ref`s. Reload SHALL notify dependents so derived
// > state (GPU uploads, material instances, shader pipelines) is rebuilt.
//
// The first sentence is `FileWatcher` (watch.h) and `AssetSystem::reload`: the bytes behind every
// `Ref` are replaced and registered observers are told. The second sentence names three dependents,
// and for a TEXTURE two of them — the GPU upload and the material instances that name its slot —
// had no observer anywhere in the tree. A reloaded texture's new bytes sat in the `AssetData` while
// the device image a material sampled still held the old pixels, so "materials referencing it
// showing the new content without a restart" was false for every material.
//
// This class is that observer. It keeps a texture asset resident on the device, remembers which
// material instance parameters name it, and when the asset reloads it uploads the new pixels into a
// new image, rewrites every one of those parameters with the new slot (which marks the material
// table dirty, so the next Prepare uploads it), and only then gives back the old image and slot.
//
// ================================================================================================
// WHY THE OBSERVER ONLY QUEUES, AND `apply()` DOES THE WORK
// ================================================================================================
//
// `AssetSystem::reload` calls its observers on whatever thread called it: an editor tick, a live
// import session, a tool. A device upload is a submission and a wait, and rewriting a material
// parameter while the frame loop is preparing the same table is a data race. So the observer
// records the asset id under a lock and returns, and `apply()` — called by the frame loop at the
// point it would prepare its materials — does the upload and the rewrite on the thread that owns
// them.
//
// ================================================================================================
// A RELOAD THAT CANNOT BE APPLIED KEEPS THE OLD TEXTURE
// ================================================================================================
//
// The specification's second scenario, "re-import fails (malformed file mid-write) THEN the
// previously loaded asset SHALL remain in use and a diagnostic SHALL be logged", has a second place
// to fail after the asset system accepted the bytes: they may read but not decode as a texture, or
// decode to a size the device cannot take. Nothing is released until the new image is resident, so
// every refusal leaves the old image, the old slot and every material parameter exactly as they
// were, logs `texture.reload.refused` and records the reason in `outcomes()`.
//
// ================================================================================================
// THE OLD SLOT IS RELEASED AFTER THE DEVICE IS IDLE
// ================================================================================================
//
// A frame recorded before the reload may still be sampling the old slot. The device defers the
// destruction of the image and the view, but not the slot, which it hands out again at once; a
// texture uploaded into a reused slot while a frame still reads it is a descriptor written while in
// use. So a reload waits for the device before it releases anything. That is one idle per reloaded
// texture, which is acceptable for an edit somebody just saved and is not a path a shipped game
// takes.

#include <cy/backends/rhi/types.h>
#include <cy/core/assets/asset_system.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/core/memory/ownership.h>
#include <cy/core/values/asset_id.h>
#include <cy/rendering/material/material.h>
#include <cy/rendering/pipeline/material_textures.h>
#include <cy/servers/render/server.h>

#include <mutex>

namespace cy::rendering::pipeline {

/// The importer's cooked texture, as the runtime reads it.
struct CookedTextureView {
    render::TextureFormat format = render::TextureFormat::Undefined;
    u32 width = 0;
    u32 height = 0;
    u16 mip_levels = 0;
    /// Every level, level 0 first, tightly packed. Points into the bytes that were decoded.
    Span<const u8> pixels;
};

/// The version of the cooked texture payload this decoder reads:
/// `cy::import::CookedTexture::kVersion`. The import suite checks the two agree, so a change to the
/// writer cannot leave the runtime reading an older layout.
inline constexpr u32 kCookedTextureVersion = 1;

/// Read a cooked texture payload: sixteen bytes of header (version, format, encoded, sRGB, width,
/// height), the mip count, then the levels. A payload still wrapped in the cooked-asset header
/// (`cy/core/assets/cooked.h`) is unwrapped and its hash checked first.
///
/// The format follows the importer's own rule: a payload whose `encoded` flag is clear carries
/// uncompressed RGBA8 whatever format it names, because no encoder was linked when it was cooked.
/// An encoded format the device has no texture format for is refused as `Unsupported`.
[[nodiscard]] Expected<CookedTextureView, Error> decode_cooked_texture(
    Span<const u8> bytes) noexcept;

/// One material instance parameter that samples a texture asset.
struct MaterialTextureUse {
    MaterialTable* table = nullptr;
    const MaterialProgram* program = nullptr;
    /// The material table slot of the instance.
    u32 instance = 0;
    ParameterId parameter{};
};

enum class TextureReloadResult : u8 {
    /// A new image is resident and every bound material parameter names it.
    Applied = 0,
    /// The new bytes could not be used. The old image is still resident and still bound.
    Refused = 1,
};

/// What one `apply()` did to one reloaded texture.
struct TextureReloadOutcome {
    static constexpr usize kReasonCapacity = 160;

    cy::AssetId id;
    TextureReloadResult result = TextureReloadResult::Refused;
    rhi::BindlessIndex previous_slot = rhi::kInvalidBindlessIndex;
    rhi::BindlessIndex slot = rhi::kInvalidBindlessIndex;
    /// Material instance parameters rewritten with the new slot.
    u32 instances_rebuilt = 0;
    /// Why it was refused. Empty when it was applied.
    char reason[kReasonCapacity] = {};
};

struct TextureReloadStats {
    /// Reload notifications received for textures this reloader tracks.
    u64 notified = 0;
    u64 applied = 0;
    u64 refused = 0;
    u64 instances_rebuilt = 0;
};

/// Keeps texture assets resident on the device and rebuilds what derives from them when they
/// reload.
///
/// `track`, `bind`, `apply` and `stop` belong to one thread — the one that owns the frame. Only the
/// reload observer runs elsewhere, and it only queues.
class TextureAssetReloader {
public:
    explicit TextureAssetReloader(Allocator& allocator) noexcept;
    ~TextureAssetReloader();

    TextureAssetReloader(const TextureAssetReloader&) = delete;
    TextureAssetReloader& operator=(const TextureAssetReloader&) = delete;
    TextureAssetReloader(TextureAssetReloader&&) = delete;
    TextureAssetReloader& operator=(TextureAssetReloader&&) = delete;

    /// Register with the asset system. None of the three is owned, and all three must outlive
    /// `stop()`. The texture table must be initialized.
    [[nodiscard]] Status start(assets::AssetSystem& assets, render::RenderServer& server,
                               MaterialTextureTable& textures) noexcept;

    /// Unregister, and give back every image this reloader made resident. Idempotent.
    void stop() noexcept;

    /// Make a loaded texture asset resident and keep it: the `Ref` held here is what keeps the
    /// asset resident, which `AssetSystem::reload` requires. Tracking an asset twice returns its
    /// slot.
    [[nodiscard]] Expected<rhi::BindlessIndex, Error> track(
        const Ref<assets::AssetData>& texture) noexcept;

    /// Point a material instance parameter at a tracked texture. Writes the current slot now, and
    /// the new one on every reload that is applied.
    [[nodiscard]] Status bind(cy::AssetId texture, const MaterialTextureUse& use) noexcept;

    /// Rebuild every tracked texture that reloaded since the last call. Returns how many changed
    /// slot. A caller whose frame set mirrors the texture table (`FrameBindings::
    /// set_material_textures`) rewrites it when this is not zero.
    [[nodiscard]] Expected<u32, Error> apply() noexcept;

    /// The slot a tracked texture is resident at, or `kInvalidBindlessIndex`.
    [[nodiscard]] rhi::BindlessIndex slot_of(cy::AssetId texture) const noexcept;

    /// One record per reloaded texture the last `apply()` handled.
    [[nodiscard]] Span<const TextureReloadOutcome> outcomes() const noexcept {
        return outcomes_.span();
    }
    [[nodiscard]] const TextureReloadStats& stats() const noexcept { return stats_; }
    [[nodiscard]] usize tracked() const noexcept { return tracked_.size(); }

private:
    struct Tracked {
        cy::AssetId id;
        Ref<assets::AssetData> asset;
        render::TextureHandle texture;
    };
    struct Binding {
        cy::AssetId texture;
        MaterialTextureUse use;
    };

    static void on_reload(void* user, const assets::ReloadEvent& event) noexcept;

    [[nodiscard]] Tracked* find(cy::AssetId id) noexcept;
    [[nodiscard]] const Tracked* find(cy::AssetId id) const noexcept;
    /// Decode, describe and upload one texture. On failure nothing is left behind.
    [[nodiscard]] Expected<render::TextureHandle, Error> make_resident(
        cy::AssetId id, Span<const u8> bytes) noexcept;
    /// Point every binding of `id` at `slot`, returning how many were rewritten.
    [[nodiscard]] Expected<u32, Error> rebind(cy::AssetId id, rhi::BindlessIndex slot) noexcept;
    /// Replace one tracked texture's image with its asset's current bytes.
    [[nodiscard]] Status rebuild(Tracked& tracked, TextureReloadOutcome& outcome) noexcept;
    /// Move the ids the observer queued into `out`, under the queue's mutex.
    [[nodiscard]] Status take_pending(Array<cy::AssetId>& out) noexcept;
    /// Rebuild one tracked texture and count what happened; the outcome is Applied or Refused.
    [[nodiscard]] TextureReloadOutcome reload_one(Tracked& tracked, cy::AssetId id) noexcept;
    void release(render::TextureHandle texture) noexcept;

    Allocator* allocator_ = nullptr;
    assets::AssetSystem* assets_ = nullptr;
    render::RenderServer* server_ = nullptr;
    MaterialTextureTable* textures_ = nullptr;
    Array<Tracked> tracked_;
    Array<Binding> bindings_;
    Array<TextureReloadOutcome> outcomes_;
    TextureReloadStats stats_{};

    /// Written by the observer on the reloading thread, drained by `apply()`.
    std::mutex pending_mutex_;
    Array<cy::AssetId> pending_;
};

}  // namespace cy::rendering::pipeline
