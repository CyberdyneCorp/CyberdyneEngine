// SPDX-License-Identifier: MIT
#pragma once
// The authored world as the runtime host's seams read it: one component of one node by field name
// (`ComponentReader`), and a mesh reference's triangles from its `.cyprim` source or its cooked
// asset. Shared by the navigation (nav_sources.h) and GI (gi_runtime.h) seams, which read the same
// document.

#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/core/memory/array.h>
#include <cy/import/mesh.h>
#include <cy/scene/serialization/component_reader.h>
#include <cy/scene/serialization/worldfile.h>

#include <string>

namespace cy::sample::editor_window {

namespace ser = scene::serialization;

using ser::ComponentReader;

/// A `.cyprim` source's mesh, built by the importer's own primitive builder.
[[nodiscard]] Status read_primitive_mesh(const std::string& path, Allocator& allocator,
                                         import::MeshData& out) noexcept;

/// A cooked mesh asset's mesh.
[[nodiscard]] Status read_cooked_mesh_file(const std::string& path, Allocator& allocator,
                                           import::MeshData& out) noexcept;

/// The mesh a `MeshRenderer.mesh` reference names in `project`: its `.cyprim` beside the world, or
/// its cooked asset under `.cy/cooked/`. Validated.
[[nodiscard]] Status read_mesh_reference(const std::string& project, const std::string& reference,
                                         Allocator& allocator, import::MeshData& out) noexcept;

}  // namespace cy::sample::editor_window
