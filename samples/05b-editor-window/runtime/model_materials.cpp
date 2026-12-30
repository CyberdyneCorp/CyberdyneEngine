// SPDX-License-Identifier: MIT
// See model_materials.h.

#include "model_materials.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/rendering/material/standard.h>

#include <algorithm>
#include <cstdio>
#include <system_error>
#include <utility>

#include "authored_frame.h"

namespace cy::sample::editor_window {
namespace {

namespace model = cy::rendering::model;

/// How often the files are asked after. Nobody sees half a second between an import and its
/// picture.
constexpr std::chrono::milliseconds kAskEvery{500};

[[nodiscard]] model::Wrap wrap_of(import::TextureWrap wrap) noexcept {
    switch (wrap) {
        case import::TextureWrap::Clamp:
            return model::Wrap::Clamp;
        case import::TextureWrap::Mirror:
            return model::Wrap::Mirror;
        case import::TextureWrap::Repeat:
            break;
    }
    return model::Wrap::Repeat;
}

}  // namespace

std::string cooked_path(const std::string& project, std::string_view reference) {
    return (project + "/.cy/cooked/").append(reference).append(".cyasset");
}

Status read_cooked_standard(const std::string& project, const std::string& reference,
                            Allocator& allocator, import::StandardMaterial& out) noexcept {
    Array<u8> cooked(allocator);
    if (Status status = assets::fs::read_whole(cooked_path(project, reference).c_str(), cooked);
        !status) {
        return status;
    }
    Expected<Span<const u8>, Error> payload =
        assets::read_cooked_payload(cooked.data(), cooked.size(), true);
    if (!payload) {
        return make_unexpected(payload.error());
    }
    return import::read_cooked_material(*payload, out);
}

std::optional<CookedFiles::Stamp> CookedFiles::stamp_of(
    const std::filesystem::path& path) noexcept {
    std::error_code failed;
    Stamp stamp;
    stamp.written = std::filesystem::last_write_time(path, failed);
    if (!failed) {
        stamp.bytes = std::filesystem::file_size(path, failed);
    }
    return failed ? std::nullopt : std::optional<Stamp>(stamp);
}

void CookedFiles::note(const std::string& project, const std::string& reference) {
    // The stamp of one that is known stays: `replaced` has yet to say that it changed.
    if (std::ranges::find(files_, reference, &File::reference) != files_.end()) {
        return;
    }
    const std::string path = cooked_path(project, reference);
    File file{reference, std::u8string(path.begin(), path.end()), std::nullopt};
    file.stamp = stamp_of(file.path);
    files_.push_back(std::move(file));
}

std::vector<std::string> CookedFiles::replaced() {
    std::vector<std::string> found;
    for (File& file : files_) {
        const std::optional<Stamp> now = stamp_of(file.path);
        // One that is not there now is about to be, or its object is about to go.
        if (now && now != file.stamp) {
            file.stamp = now;
            found.push_back(file.reference);
        }
    }
    return found;
}

// --- AuthoredFrame -------------------------------------------------------------------------------

Status AuthoredFrame::find_map_offsets() noexcept {
    const rendering::StandardParameters ids;
    const rendering::ParameterId maps[import::kStandardMapCount] = {
        ids.base_color_texture, ids.normal_texture, ids.orm_texture, ids.emission_texture};
    for (usize map = 0; map < import::kStandardMapCount; ++map) {
        const rendering::MaterialParameter* parameter = material_program_.find(maps[map]);
        if (parameter == nullptr) {
            return fail(ErrorCode::NotFound, "authored frame: a texture parameter is missing");
        }
        map_ids_[map] = maps[map];
        map_offsets_[map] = parameter->offset / 4U;
    }
    return ok();
}

Status AuthoredFrame::write_cooked_material(u32 slot,
                                            const import::StandardMaterial& material) noexcept {
    rendering::MaterialTable& table = assembly_.materials();
    const rendering::StandardParameters ids;
    const auto& colour = material.base_colour;
    const auto& glow = material.emissive;
    Status written = table.set_color(material_program_, slot, ids.base_color_factor,
                                     Vec4{colour[0], colour[1], colour[2], colour[3]});
    if (written) {
        written =
            table.set_float(material_program_, slot, ids.roughness_factor, material.roughness);
    }
    if (written) {
        written = table.set_float(material_program_, slot, ids.metallic_factor, material.metallic);
    }
    if (written) {
        written = table.set_color(material_program_, slot, ids.emission_color,
                                  Vec4{glow[0], glow[1], glow[2], 1.0F});
    }
    model::SurfaceTraits traits;
    traits.cutoff = material.alpha_mode == 1U ? material.alpha_cutoff : 0.0F;
    traits.two_sided = material.double_sided;
    if (material.see_through) {
        const bool glass = material.transmission > 0.0F;
        traits.see_through = glass ? model::SeeThrough::Glass : model::SeeThrough::Blend;
        traits.transmission = material.transmission;
        traits.alpha_is_cover = material.alpha_mode != 0U;
    }
    for (usize map = 0; written && map < import::kStandardMapCount; ++map) {
        written = write_cooked_map(slot, map, material.maps[map], traits.maps[map]);
    }
    if (written) {
        model_surface_.set(slot, traits);
    }
    return written;
}

Status AuthoredFrame::write_cooked_map(u32 slot, usize map, const import::StandardMapLink& link,
                                       model::MapTraits& traits) noexcept {
    rhi::BindlessIndex texture = rendering::pipeline::kNoMaterialTexture;
    if (!link.texture.is_nil()) {
        const Expected<rhi::BindlessIndex, Error> found = texture_slot(link.texture);
        if (!found) {
            return make_unexpected(found.error());
        }
        texture = *found;
        maps_used_[map] = true;
        const auto held = std::ranges::find(texture_handles_, link.texture,
                                            &std::pair<AssetId, render::TextureHandle>::first);
        const render::TextureRecord* record = texture_server_.texture(held->second);
        traits = {wrap_of(link.wrap[0]), wrap_of(link.wrap[1]), record->width, record->height};
    }
    return assembly_.materials().set_texture(material_program_, slot, map_ids_[map], texture);
}

Status AuthoredFrame::place_models(u32 frame_slot) noexcept {
    if (!model_surface_.ready() && model_surface_.wanted() &&
        model::ModelSurface::supported(*device_)) {
        if (Status made = model_surface_.create(*device_, pipelines_, material_capacity(),
                                                skinned_supported_);
            !made) {
            return made;
        }
    }
    model_surface_.place(frame_slot);
    return ok();
}

Status AuthoredFrame::take_up_imports() noexcept {
    const auto now = std::chrono::steady_clock::now();
    if (now < ask_imports_at_) {
        return ok();
    }
    ask_imports_at_ = now + kAskEvery;
    const std::vector<std::string> replaced = cooked_files_.replaced();
    if (replaced.empty()) {
        return ok();
    }
    (void)device_->wait_idle();
    history_.cut();
    ++imports_taken_;
    cooked_looks_.clear();
    textures_full_ = false;
    // One that cannot be taken up does not stop the others: their old textures are gone.
    Status taken = ok();
    bool moved = false;
    for (const std::string& reference : replaced) {
        if (const Expected<AssetId, Error> id = AssetId::parse(reference); id) {
            drop_texture(*id);
        }
        const Expected<bool, Error> mesh = reload_mesh(reference);
        if (!mesh) {
            taken = make_unexpected(mesh.error());  // And the mesh stays as it was.
        }
        moved = moved || mesh.value_or(false);
    }
    rewrite_cooked_materials();
    if (moved) {
        if (Status uploaded = upload_geometry(); !uploaded) {
            return uploaded;
        }
    }
    return taken;
}

void AuthoredFrame::rewrite_cooked_materials() noexcept {
    unusable_materials_.clear();
    // A material keeps its slot, and finds its textures again.
    for (const auto& [reference, slot] : material_slots_) {
        if (reference.find(".cygraph") != std::string::npos) {
            continue;
        }
        import::StandardMaterial material;
        Status written = read_cooked_standard(project_, reference, *allocator_, material);
        written = written ? write_cooked_material(slot, material) : written;
        if (!written) {
            unusable_materials_.emplace_back(slot, written.error());
        }
    }
}

void AuthoredFrame::drop_texture(AssetId identity) noexcept {
    const auto held = std::ranges::find(texture_handles_, identity,
                                        &std::pair<AssetId, render::TextureHandle>::first);
    if (held == texture_handles_.end()) {
        return;
    }
    const render::TextureHandle texture = held->second;
    texture_handles_.erase(held);
    if (std::ranges::find(texture_handles_, texture,
                          &std::pair<AssetId, render::TextureHandle>::second) !=
        texture_handles_.end()) {
        return;
    }
    std::erase_if(texture_contents_,
                  [texture](const TextureContent& entry) { return entry.second == texture; });
    (void)texture_table_.release(texture_server_, texture);
    texture_server_.destroy_texture(texture);
}

}  // namespace cy::sample::editor_window
