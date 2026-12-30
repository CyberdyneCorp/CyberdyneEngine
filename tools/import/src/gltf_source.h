// SPDX-License-Identifier: MIT
#pragma once
// The bytes a glTF document names: a URI beside it, a data URI, a view of one of its buffers. What
// gltf.cpp and gltf_textures.cpp share.
//
// EVERY REFUSAL IS HERE. A document is somebody else's file, so each number is checked before it is
// an offset and each path before it is opened.

#include <cy/core/assets/path.h>
#include <cy/core/base/expected.h>
#include <cy/core/base/types.h>
#include <cy/core/memory/array.h>
#include <cy/import/importer.h>
#include <cy/import/json.h>

#include <string>
#include <string_view>
#include <vector>

namespace cy::import {

/// A view's bytes. `offset`, `length` and the view itself are checked against the buffer.
[[nodiscard]] Expected<Span<const u8>, Error> gltf_buffer_view(
    const JsonDocument& json, const std::vector<Span<const u8>>& buffers, i64 index) noexcept;

/// The path a relative URI names, its percent escapes decoded, as the resolver takes it. Refuses a
/// scheme, an absolute path, and a path that leaves the project from where `source` is.
[[nodiscard]] Expected<std::string, Error> gltf_relative_path(const assets::VirtualPath& source,
                                                              std::string_view uri) noexcept;

/// The same, from the project's root: what the file is called in a dependency record.
[[nodiscard]] Expected<assets::VirtualPath, Error> gltf_project_path(
    const assets::VirtualPath& source, std::string_view relative) noexcept;

/// The bytes of a data URI, or those the request's resolver reads for a relative one. A file that
/// is not there is recorded as a dependency all the same, so that adding it is noticed.
[[nodiscard]] Expected<std::vector<u8>, Error> gltf_uri_bytes(const ImportRequest& request,
                                                              std::string_view uri) noexcept;

}  // namespace cy::import
