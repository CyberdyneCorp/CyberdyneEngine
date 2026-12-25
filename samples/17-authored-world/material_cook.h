// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_MATERIAL_COOK_H
#define CY_SAMPLE_AUTHORED_WORLD_MATERIAL_COOK_H
// A world's material graphs, compiled for the game that will draw them: with the code the editor's
// viewport compiles them with, once for each distinct graph, and refused where the viewport
// refuses.

#include <cy/core/base/expected.h>
#include <cy/scene/serialization/worldfile.h>

#include <string>
#include <string_view>
#include <vector>

#include "world_materials.h"

namespace sample::authored {

/// Whether this build has the shader compiler.
[[nodiscard]] bool compiles_graphs() noexcept;
/// The digest of the sources it compiles them from, which the game that draws them must share.
[[nodiscard]] std::string_view shader_sources() noexcept;

struct CookedGraph {
    std::string reference;
    /// The first object that uses it.
    std::string object;
    std::string text;
    /// The cooked images it samples.
    std::vector<std::string> images;
};

struct StoredShaders {
    /// Below the project.
    std::string path;
    std::string bytes;
};

struct CookedGraphs {
    /// One for each file, and one for each distinct text among those that need shaders.
    std::vector<CookedGraph> graphs;
    std::vector<StoredShaders> shaders;
    /// Set with the refusal of a world that needs a compiler this build does not have.
    bool needs_compiler = false;
};

/// Writes nothing. On a refusal `detail` names the object and the material.
[[nodiscard]] cy::Status compile_graphs(const std::string& project,
                                        const cy::scene::serialization::World& world,
                                        CookedGraphs& out, std::string& detail);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_MATERIAL_COOK_H
