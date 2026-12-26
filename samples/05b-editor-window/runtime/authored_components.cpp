// SPDX-License-Identifier: MIT
// See authored_components.h.

#include "authored_components.h"

#include <cy/core/assets/cooked.h>
#include <cy/core/assets/file.h>
#include <cy/import/gltf.h>
#include <cy/import/primitive.h>

#include <utility>

namespace cy::sample::editor_window {

std::string cooked_path(const std::string& project, const std::string& reference) {
    return project + "/.cy/cooked/" + reference + ".cyasset";
}

Status read_primitive_spec(const std::string& path, Allocator& allocator,
                           import::PrimitiveSpec& out) noexcept {
    Array<u8> source(allocator);
    if (Status status = assets::fs::read_whole(path.c_str(), source); !status) {
        return status;
    }
    const std::string_view text(reinterpret_cast<const char*>(source.data()), source.size());
    Expected<import::PrimitiveSpec, Error> spec = import::parse_primitive_source(text);
    if (!spec) {
        return make_unexpected(spec.error());
    }
    out = std::move(spec.value());
    return ok();
}

Status read_primitive_mesh(const std::string& path, Allocator& allocator,
                           import::MeshData& out) noexcept {
    import::PrimitiveSpec spec;
    if (Status status = read_primitive_spec(path, allocator, spec); !status) {
        return status;
    }
    return import::build_primitive_mesh(spec, out);
}

Status read_cooked_content(const std::string& path, Allocator& allocator,
                           assets::ContentHash& out) noexcept {
    Array<u8> cooked(allocator);
    if (Status status = assets::fs::read_whole(path.c_str(), cooked); !status) {
        return status;
    }
    const Expected<assets::CookedAssetHeader, Error> header =
        assets::read_cooked_header(cooked.data(), cooked.size());
    if (!header) {
        return make_unexpected(header.error());
    }
    out = header->content;
    return ok();
}

Status read_cooked_mesh_file(const std::string& path, Allocator& allocator,
                             import::MeshData& out) noexcept {
    Array<u8> cooked(allocator);
    if (Status status = assets::fs::read_whole(path.c_str(), cooked); !status) {
        return status;
    }
    Expected<Span<const u8>, Error> payload =
        assets::read_cooked_payload(cooked.data(), cooked.size(), true);
    if (!payload) {
        return make_unexpected(payload.error());
    }
    return import::read_cooked_mesh(*payload, out);
}

Status read_mesh_reference(const std::string& project, const std::string& reference,
                           Allocator& allocator, import::MeshData& out) noexcept {
    const bool primitive = is_primitive(reference);
    const std::string path =
        primitive ? project + "/" + reference : cooked_path(project, reference);
    Status read = primitive ? read_primitive_mesh(path, allocator, out)
                            : read_cooked_mesh_file(path, allocator, out);
    if (read) {
        read = out.validate();
    }
    return read;
}

}  // namespace cy::sample::editor_window
