// SPDX-License-Identifier: MIT
#pragma once
// Compiling a project's graph materials for `AuthoredFrame`.
//
// The host says how. The editor's runtime compiles them as they are edited (material_runtime.cpp).
// A shipped game holds no shader compiler, so it links scene_materials_shipped.cpp, which refuses,
// and the cook has already refused a world that would ask.

#include <cy/backends/shader/compiler.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/material/compiler.h>

#include <string_view>

namespace cy::sample::editor_window {

/// Compile the graph's vertex expression against the authored scene frame's actual streams,
/// transforms and descriptor convention. The returned MSL is retained for scene pipeline creation.
struct SceneMaterialVertexArtefacts {
    explicit SceneMaterialVertexArtefacts(Allocator& allocator) noexcept
        : depth(allocator), visible(allocator), shadow(allocator), fragment(allocator) {}

    shader::TargetArtefact depth;
    shader::TargetArtefact visible;
    shader::TargetArtefact shadow;
    shader::TargetArtefact fragment;
};

[[nodiscard]] Status assemble_scene_material_vertex_unit(
    const rendering::material::CompiledProgram& program, Array<char>& unit,
    bool argument_buffer = true) noexcept;
[[nodiscard]] Expected<SceneMaterialVertexArtefacts, Error> compile_scene_material_vertices(
    const rendering::material::CompiledProgram& program, Allocator& allocator,
    shader::Target target = shader::Target::Msl) noexcept;
/// Parse and compile the editor's saved graph through the engine material front end.
[[nodiscard]] Expected<rendering::material::CompiledMaterial, Error> compile_scene_graph_material(
    std::string_view source, Allocator& allocator) noexcept;

}  // namespace cy::sample::editor_window
