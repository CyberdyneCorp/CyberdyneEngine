// SPDX-License-Identifier: MIT
#include <cy/rendering/pipeline/texture_reload.h>

#include <cy/backends/rhi/device.h>
#include <cy/core/assets/cooked.h>
#include <cy/core/diagnostics/log.h>
#include <cy/servers/render/types.h>

#include <cstdio>
#include <cstring>

namespace cy::rendering::pipeline {
namespace {

CY_LOG_CATEGORY(reload_category, "rendering.texture_reload")

/// The cooked texture header: sixteen fixed bytes, then the mip count.
constexpr usize kCookedTextureHeaderBytes = 20;

// The importer's `TextureFormat` values this decoder maps, by number: the runtime does not link the
// importer, and the import suite checks the payloads it writes decode here.
constexpr u16 kCookedRgba8 = 3;
constexpr u16 kCookedBc7 = 5;

[[nodiscard]] u32 read_u32(const u8* bytes) noexcept {
    return static_cast<u32>(bytes[0]) | (static_cast<u32>(bytes[1]) << 8U) |
           (static_cast<u32>(bytes[2]) << 16U) | (static_cast<u32>(bytes[3]) << 24U);
}

[[nodiscard]] bool is_wrapped(Span<const u8> bytes) noexcept {
    return bytes.size() >= sizeof(assets::kCookedMagic) &&
           std::memcmp(bytes.data(), assets::kCookedMagic, sizeof(assets::kCookedMagic)) == 0;
}

[[nodiscard]] Expected<render::TextureFormat, Error> device_format(u16 cooked, bool encoded,
                                                                   bool srgb) noexcept {
    if (!encoded || cooked == kCookedRgba8) {
        return srgb ? render::TextureFormat::Rgba8Srgb : render::TextureFormat::Rgba8Unorm;
    }
    if (cooked == kCookedBc7) {
        return srgb ? render::TextureFormat::Bc7Srgb : render::TextureFormat::Bc7Unorm;
    }
    return fail(ErrorCode::Unsupported,
                "cooked texture: the encoded format has no device texture format here");
}

void set_reason(TextureReloadOutcome& outcome, const char* reason) noexcept {
    std::snprintf(outcome.reason, sizeof(outcome.reason), "%s",
                  reason != nullptr ? reason : "(no reason given)");
}

}  // namespace

Expected<CookedTextureView, Error> decode_cooked_texture(Span<const u8> bytes) noexcept {
    Span<const u8> payload = bytes;
    if (is_wrapped(bytes)) {
        Expected<Span<const u8>, Error> unwrapped =
            assets::read_cooked_payload(bytes.data(), bytes.size(), true);
        if (!unwrapped) {
            return make_unexpected(unwrapped.error());
        }
        payload = *unwrapped;
    }
    if (payload.size() < kCookedTextureHeaderBytes) {
        return fail(ErrorCode::InvalidArgument, "cooked texture: shorter than its header");
    }
    if (read_u32(payload.data()) != kCookedTextureVersion) {
        return fail(ErrorCode::Unsupported,
                    "cooked texture: a header version this build does not read");
    }
    const auto cooked = static_cast<u16>(static_cast<u16>(payload[4]) |
                                         static_cast<u16>(static_cast<u16>(payload[5]) << 8U));
    Expected<render::TextureFormat, Error> format =
        device_format(cooked, payload[6] != 0, payload[7] != 0);
    if (!format) {
        return make_unexpected(format.error());
    }
    CookedTextureView view;
    view.format = *format;
    view.width = read_u32(payload.data() + 8);
    view.height = read_u32(payload.data() + 12);
    const u32 mips = read_u32(payload.data() + 16);
    if (view.width == 0 || view.height == 0 || mips == 0 || mips > 0xFFFFU) {
        return fail(ErrorCode::InvalidArgument, "cooked texture: an empty extent or mip chain");
    }
    view.mip_levels = static_cast<u16>(mips);
    view.pixels = Span<const u8>(payload.data() + kCookedTextureHeaderBytes,
                                 payload.size() - kCookedTextureHeaderBytes);
    const u64 expected =
        render::texture_mip_chain_byte_size(view.format, view.width, view.height, view.mip_levels);
    if (expected != view.pixels.size()) {
        return fail(ErrorCode::InvalidArgument,
                    "cooked texture: the levels are not the size the header describes");
    }
    return view;
}

TextureAssetReloader::TextureAssetReloader(Allocator& allocator) noexcept
    : allocator_(&allocator),
      tracked_(allocator),
      bindings_(allocator),
      outcomes_(allocator),
      pending_(allocator) {}

TextureAssetReloader::~TextureAssetReloader() {
    stop();
}

Status TextureAssetReloader::start(assets::AssetSystem& assets, render::RenderServer& server,
                                   MaterialTextureTable& textures) noexcept {
    if (assets_ != nullptr) {
        return fail(ErrorCode::InvalidArgument, "the texture reloader is already started");
    }
    if (!textures.ready()) {
        return fail(ErrorCode::InvalidArgument,
                    "the texture reloader needs an initialized material texture table");
    }
    if (Status added = assets.add_reload_observer(&TextureAssetReloader::on_reload, this); !added) {
        return added;
    }
    assets_ = &assets;
    server_ = &server;
    textures_ = &textures;
    return ok();
}

void TextureAssetReloader::stop() noexcept {
    if (assets_ == nullptr) {
        return;
    }
    assets_->remove_reload_observer(&TextureAssetReloader::on_reload, this);
    if (rhi::Device* device = textures_->device(); device != nullptr) {
        (void)device->wait_idle();
    }
    for (Tracked& tracked : tracked_) {
        release(tracked.texture);
    }
    tracked_.clear();
    bindings_.clear();
    outcomes_.clear();
    {
        std::lock_guard<std::mutex> guard(pending_mutex_);
        pending_.clear();
    }
    assets_ = nullptr;
    server_ = nullptr;
    textures_ = nullptr;
}

void TextureAssetReloader::on_reload(void* user, const assets::ReloadEvent& event) noexcept {
    auto* self = static_cast<TextureAssetReloader*>(user);
    std::lock_guard<std::mutex> guard(self->pending_mutex_);
    for (const cy::AssetId queued : self->pending_) {
        if (queued == event.id) {
            return;  // Two saves before one frame are one rebuild.
        }
    }
    // A failed push loses one notification; the next save of the file queues it again. There is no
    // caller on this thread to report it to.
    (void)self->pending_.push_back(event.id);
}

TextureAssetReloader::Tracked* TextureAssetReloader::find(cy::AssetId id) noexcept {
    for (Tracked& tracked : tracked_) {
        if (tracked.id == id) {
            return &tracked;
        }
    }
    return nullptr;
}

const TextureAssetReloader::Tracked* TextureAssetReloader::find(cy::AssetId id) const noexcept {
    for (const Tracked& tracked : tracked_) {
        if (tracked.id == id) {
            return &tracked;
        }
    }
    return nullptr;
}

Expected<render::TextureHandle, Error> TextureAssetReloader::make_resident(
    cy::AssetId id, Span<const u8> bytes) noexcept {
    Expected<CookedTextureView, Error> view = decode_cooked_texture(bytes);
    if (!view) {
        return make_unexpected(view.error());
    }
    char name[cy::AssetId::kTextLength + 1] = {};
    (void)id.format(name);
    render::TextureRecord record;
    record.name = Name::intern(name);
    record.format = view->format;
    record.usage_class = render::TextureUsageClass::Color;
    record.width = view->width;
    record.height = view->height;
    record.mip_levels = view->mip_levels;
    Expected<render::TextureHandle, Error> handle = server_->create_texture(record);
    if (!handle) {
        return make_unexpected(handle.error());
    }
    const TextureUpload upload{*handle, view->pixels};
    if (Status uploaded = textures_->upload(*server_, Span<const TextureUpload>(&upload, 1));
        !uploaded) {
        server_->destroy_texture(*handle);
        return make_unexpected(uploaded.error());
    }
    return *handle;
}

Expected<rhi::BindlessIndex, Error> TextureAssetReloader::track(
    const Ref<assets::AssetData>& texture) noexcept {
    if (assets_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the texture reloader is not started");
    }
    if (texture.get() == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the texture reloader was given no asset");
    }
    if (const Tracked* existing = find(texture->id()); existing != nullptr) {
        return textures_->slot_of(existing->texture);
    }
    Expected<render::TextureHandle, Error> resident =
        make_resident(texture->id(), texture->bytes());
    if (!resident) {
        return make_unexpected(resident.error());
    }
    Tracked tracked;
    tracked.id = texture->id();
    tracked.asset = texture;
    tracked.texture = *resident;
    if (Status pushed = tracked_.push_back(std::move(tracked)); !pushed) {
        release(*resident);
        return make_unexpected(pushed.error());
    }
    return textures_->slot_of(*resident);
}

Status TextureAssetReloader::bind(cy::AssetId texture, const MaterialTextureUse& use) noexcept {
    const Tracked* tracked = find(texture);
    if (tracked == nullptr) {
        return fail(ErrorCode::NotFound, "the texture reloader does not track that texture");
    }
    if (use.table == nullptr || use.program == nullptr) {
        return fail(ErrorCode::InvalidArgument, "a material texture use names no table or program");
    }
    if (Status set = use.table->set_texture(*use.program, use.instance, use.parameter,
                                            textures_->slot_of(tracked->texture));
        !set) {
        return set;
    }
    return bindings_.push_back(Binding{texture, use});
}

Expected<u32, Error> TextureAssetReloader::rebind(cy::AssetId id,
                                                  rhi::BindlessIndex slot) noexcept {
    u32 rewritten = 0;
    for (const Binding& binding : bindings_) {
        if (binding.texture != id) {
            continue;
        }
        const MaterialTextureUse& use = binding.use;
        if (Status set = use.table->set_texture(*use.program, use.instance, use.parameter, slot);
            !set) {
            return make_unexpected(set.error());
        }
        ++rewritten;
    }
    return rewritten;
}

Status TextureAssetReloader::rebuild(Tracked& tracked, TextureReloadOutcome& outcome) noexcept {
    const render::TextureHandle previous = tracked.texture;
    outcome.previous_slot = textures_->slot_of(previous);
    Expected<render::TextureHandle, Error> replacement =
        make_resident(tracked.id, tracked.asset->bytes());
    if (!replacement) {
        return make_unexpected(replacement.error());
    }
    const rhi::BindlessIndex slot = textures_->slot_of(*replacement);
    Expected<u32, Error> rewritten = rebind(tracked.id, slot);
    if (!rewritten) {
        // Put every parameter back on the image that is still resident, then drop the new one.
        (void)rebind(tracked.id, outcome.previous_slot);
        release(*replacement);
        return make_unexpected(rewritten.error());
    }
    // Frames recorded before this point may still sample the old slot: see the header.
    if (Status idle = textures_->device()->wait_idle(); !idle) {
        return idle;
    }
    release(previous);
    tracked.texture = *replacement;
    outcome.slot = slot;
    outcome.instances_rebuilt = *rewritten;
    return ok();
}

Status TextureAssetReloader::take_pending(Array<cy::AssetId>& out) noexcept {
    std::lock_guard<std::mutex> guard(pending_mutex_);
    if (Status taken = out.append(pending_.span()); !taken) {
        return taken;
    }
    pending_.clear();
    return ok();
}

TextureReloadOutcome TextureAssetReloader::reload_one(Tracked& tracked, cy::AssetId id) noexcept {
    ++stats_.notified;
    TextureReloadOutcome outcome;
    outcome.id = id;
    if (Status rebuilt = rebuild(tracked, outcome); !rebuilt) {
        outcome.result = TextureReloadResult::Refused;
        outcome.slot = outcome.previous_slot;
        set_reason(outcome, rebuilt.error().message);
        ++stats_.refused;
        CY_LOG(reload_category(), diag::LogLevel::Warning, "texture.reload.refused");
        return outcome;
    }
    outcome.result = TextureReloadResult::Applied;
    ++stats_.applied;
    stats_.instances_rebuilt += outcome.instances_rebuilt;
    return outcome;
}

Expected<u32, Error> TextureAssetReloader::apply() noexcept {
    outcomes_.clear();
    if (assets_ == nullptr) {
        return fail(ErrorCode::InvalidArgument, "the texture reloader is not started");
    }
    Array<cy::AssetId> pending(*allocator_);
    if (Status taken = take_pending(pending); !taken) {
        return make_unexpected(taken.error());
    }
    u32 changed = 0;
    for (const cy::AssetId id : pending) {
        Tracked* tracked = find(id);
        if (tracked == nullptr) {
            continue;  // Some other asset reloaded; it is not a texture this reloader keeps.
        }
        const TextureReloadOutcome outcome = reload_one(*tracked, id);
        changed += outcome.result == TextureReloadResult::Applied ? 1U : 0U;
        if (Status recorded = outcomes_.push_back(outcome); !recorded) {
            return make_unexpected(recorded.error());
        }
    }
    return changed;
}

rhi::BindlessIndex TextureAssetReloader::slot_of(cy::AssetId texture) const noexcept {
    const Tracked* tracked = find(texture);
    return tracked != nullptr ? textures_->slot_of(tracked->texture) : rhi::kInvalidBindlessIndex;
}

void TextureAssetReloader::release(render::TextureHandle texture) noexcept {
    (void)textures_->release(*server_, texture);
    server_->destroy_texture(texture);
}

}  // namespace cy::rendering::pipeline
