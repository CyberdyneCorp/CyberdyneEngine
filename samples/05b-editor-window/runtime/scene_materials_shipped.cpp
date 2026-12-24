// SPDX-License-Identifier: MIT
#include "scene_materials.h"

namespace cy::sample::editor_window {
namespace {

constexpr const char* kNoCompiler =
    "this game was built without the shader compiler, which a graph material needs";

}  // namespace

Status assemble_scene_material_vertex_unit(const rendering::material::CompiledProgram& /*program*/,
                                           Array<char>& /*unit*/,
                                           bool /*argument_buffer*/) noexcept {
    return fail(ErrorCode::Unsupported, kNoCompiler);
}

Expected<SceneMaterialVertexArtefacts, Error> compile_scene_material_vertices(
    const rendering::material::CompiledProgram& /*program*/, Allocator& /*allocator*/,
    shader::Target /*target*/) noexcept {
    return fail(ErrorCode::Unsupported, kNoCompiler);
}

Expected<rendering::material::CompiledMaterial, Error> compile_scene_graph_material(
    std::string_view /*source*/, Allocator& /*allocator*/) noexcept {
    return fail(ErrorCode::Unsupported, kNoCompiler);
}

}  // namespace cy::sample::editor_window
