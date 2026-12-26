// SPDX-License-Identifier: MIT
// A packaged game's effect systems: what the cook compiled and stored.
#include "scene_effect_system.h"

#include <cy/core/assets/file.h>
#include <cy/vfx/stored.h>

namespace cy::sample::editor_window {

Expected<vfx::CompiledSystem, Error> stored_effect_system(std::string_view asset,
                                                          const std::string& project,
                                                          Allocator& allocator) noexcept {
    const std::string path = project + "/" + stored_effect_path(asset);
    Array<u8> bytes(allocator);
    if (Status read = assets::fs::read_whole(path.c_str(), bytes); !read) {
        return fail(read.error().code, "the package holds no compiled system for this effect");
    }
    return vfx::read_stored_system(bytes.span(), allocator);
}

}  // namespace cy::sample::editor_window
