// SPDX-License-Identifier: MIT
#pragma once
// The ground materials the engine ships, as a terrain layer names them: `engine:ground/<name>`.
//
// They are `content/terrain/textures/materials.txt` and the images beside it. That is content of
// the engine and not of the project being edited, so it is looked for above this program first,
// where a packaged editor has it, and then in the source tree the program was built from. The
// editor finds the same list by the same rule: `cy-editor-services/src/ground_materials.rs`.

#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>

#include <string>
#include <string_view>
#include <vector>

namespace cy::sample::editor_window {

struct GroundMaterial {
    std::string name;
    /// What it averages to, linear; its image is the variation about that.
    Vec3 colour;
    /// Metres one repeat of its textures covers.
    f32 metres = 0.0F;
    /// Its texture has a direction, which the ground must not vary: furrows.
    bool keeps_pattern = false;
};

class GroundMaterials {
public:
    /// This program's: `CY_ENGINE_CONTENT_ROOT` when it is set, else as the file comment says.
    [[nodiscard]] static const GroundMaterials& installed() noexcept;
    /// The ones in the nearest directory at or above `start` that has them. Empty when none does.
    [[nodiscard]] static GroundMaterials above(std::string start) noexcept;

    /// The directory `content/` is in, or nothing when no materials were found.
    [[nodiscard]] const std::string& root() const noexcept { return root_; }
    /// The material a layer's reference names, or null when these have no such material.
    [[nodiscard]] const GroundMaterial* named(std::string_view reference) const noexcept;
    [[nodiscard]] std::string albedo(const GroundMaterial& material) const;

private:
    std::string root_;
    std::vector<GroundMaterial> materials_;
};

/// Whether a layer's reference is for a shipped material rather than a file of the project.
[[nodiscard]] bool names_shipped_ground(std::string_view reference) noexcept;

}  // namespace cy::sample::editor_window
