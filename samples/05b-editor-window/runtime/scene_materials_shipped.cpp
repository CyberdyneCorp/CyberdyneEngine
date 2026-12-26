// SPDX-License-Identifier: MIT
#include "scene_materials.h"
#include "stored_program.h"

namespace cy::sample::editor_window {

Expected<SceneProgram, Error> compile_scene_program(const SceneProgramRequest& request,
                                                    Allocator& allocator) noexcept {
    if (request.target != shader::Target::SpirV) {
        return fail(ErrorCode::Unsupported, "a packaged graph's shaders are SPIR-V");
    }
    return load_stored_program(request.source, request.project, allocator);
}

Status check_scene_program(std::string_view /*source*/, Allocator& /*allocator*/,
                           shader::Target /*target*/) noexcept {
    return fail(ErrorCode::Unsupported, "a packaged game holds no shader compiler");
}

}  // namespace cy::sample::editor_window
