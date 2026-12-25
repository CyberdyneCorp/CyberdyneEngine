// SPDX-License-Identifier: MIT
#include "scene_materials.h"

namespace cy::sample::editor_window {
namespace {

constexpr const char* kNoCompiler =
    "this game was built without the shader compiler, which a graph material needs";

}  // namespace

Expected<SceneProgram, Error> compile_scene_program(std::string_view /*source*/,
                                                    Allocator& /*allocator*/,
                                                    shader::Target /*target*/) noexcept {
    return fail(ErrorCode::Unsupported, kNoCompiler);
}

Status check_scene_program(std::string_view /*source*/, Allocator& /*allocator*/,
                           shader::Target /*target*/) noexcept {
    return fail(ErrorCode::Unsupported, kNoCompiler);
}

}  // namespace cy::sample::editor_window
