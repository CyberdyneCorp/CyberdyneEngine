// SPDX-License-Identifier: MIT
#pragma once
// A compiled graph as a packaged game carries it.
//
// The cook compiles each distinct graph text once and stores what drawing it needs: the shaders, in
// a `shader::ShaderLibrary`, and the block's layout, defaults and images. The file is named by the
// hash of the text, so a game finds the shaders of the graph it is reading and never those of an
// earlier version of it.

#include "scene_materials.h"

#include <cy/core/memory/array.h>

#include <string>
#include <string_view>

namespace cy::sample::editor_window {

/// Bumped when the layout here changes.
inline constexpr u32 kStoredProgramVersion = 2;

/// The digest of the sources this build compiles a graph with, by tools/shaders/source_digest.py.
/// Shaders are drawn only by a build that has the same.
[[nodiscard]] std::string_view scene_shader_sources() noexcept;

/// Where the shaders of the graph `source` are, below a project.
[[nodiscard]] std::string stored_program_path(std::string_view source);

/// Equal programs give equal bytes. SPIR-V only.
[[nodiscard]] Status write_stored_program(std::string_view source, const SceneProgram& program,
                                          Array<u8>& out) noexcept;

/// What `write_stored_program` wrote for `source`. Refuses bytes that are damaged, of another
/// version, compiled from other shader sources, or another graph's.
[[nodiscard]] Expected<SceneProgram, Error> read_stored_program(std::string_view source,
                                                                Span<const u8> bytes,
                                                                Allocator& allocator) noexcept;

/// `read_stored_program` of the file in `project`.
[[nodiscard]] Expected<SceneProgram, Error> load_stored_program(std::string_view source,
                                                                std::string_view project,
                                                                Allocator& allocator) noexcept;

}  // namespace cy::sample::editor_window
