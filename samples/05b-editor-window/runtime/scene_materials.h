// SPDX-License-Identifier: MIT
#pragma once
// Compiling a project's graph materials for `AuthoredFrame`.
//
// The host says how. The editor's runtime compiles them as they are edited (scene_program.cpp over
// material_runtime.cpp), and so does the cook of a packaged world, which stores the result. A
// shipped game holds no shader compiler, so it links scene_materials_shipped.cpp, which reads what
// the cook stored (stored_program.h).

#include <cy/backends/shader/compiler.h>
#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/rendering/material/compiler.h>

#include <string>
#include <string_view>
#include <vector>

namespace cy::sample::editor_window {

/// A graph's shaders against the authored scene frame's streams, transforms and descriptor sets.
struct SceneMaterialArtefacts {
    explicit SceneMaterialArtefacts(Allocator& allocator) noexcept
        : depth(allocator), visible(allocator), shadow(allocator), fragment(allocator) {}

    /// The graph moves no vertex, so the frame's own depth, visible and shadow vertex stages serve
    /// and only `fragment` is filled.
    bool standard_vertex = false;
    shader::TargetArtefact depth;
    shader::TargetArtefact visible;
    shader::TargetArtefact shadow;
    shader::TargetArtefact fragment;
};

/// One graph parameter's place in the material block, and the value it has without an override.
struct SceneProgramParameter {
    std::string name;
    rendering::ParameterKind kind = rendering::ParameterKind::Float;
    u32 offset = 0;
    rendering::material::Immediate value;
};

/// One image the graph samples: the asset it names, and where its table index goes.
struct SceneProgramTexture {
    std::string name;
    std::string asset;
    u32 offset = 0;
};

/// Everything drawing a graph needs from its compilation. Shared by every object that uses it.
struct SceneProgram {
    explicit SceneProgram(Allocator& allocator) noexcept : stages(allocator) {}

    SceneMaterialArtefacts stages;
    std::vector<SceneProgramParameter> parameters;
    std::vector<SceneProgramTexture> textures;
    bool has_wind = false;
};

struct SceneProgramRequest {
    /// A graph's canonical text.
    std::string_view source;
    /// The project it is in, where a packaged game keeps its shaders.
    std::string_view project;
    shader::Target target = shader::Target::SpirV;
};

/// Compile a graph. Refuses, saying why, what the frame cannot draw: a surface
/// that is not opaque, an environment field other than wind, an attribute the mesh does not carry.
[[nodiscard]] Expected<SceneProgram, Error> compile_scene_program(
    const SceneProgramRequest& request, Allocator& allocator) noexcept;
/// `compile_scene_program`'s refusals without its shaders, which are what takes the time.
[[nodiscard]] Status check_scene_program(std::string_view source, Allocator& allocator,
                                         shader::Target target) noexcept;

/// Whether the graph can keep the frame's own vertex stages.
[[nodiscard]] bool keeps_standard_vertex(
    const rendering::material::CompiledProgram& program) noexcept;
[[nodiscard]] Status assemble_scene_material_unit(
    const rendering::material::CompiledProgram& program, Array<char>& unit,
    bool argument_buffer = true) noexcept;
[[nodiscard]] Expected<SceneMaterialArtefacts, Error> compile_scene_material_stages(
    const rendering::material::CompiledProgram& program, Allocator& allocator,
    shader::Target target = shader::Target::Msl) noexcept;
/// Parse and compile the editor's saved graph through the engine material front end.
[[nodiscard]] Expected<rendering::material::CompiledMaterial, Error> compile_scene_graph_material(
    std::string_view source, Allocator& allocator) noexcept;

}  // namespace cy::sample::editor_window
