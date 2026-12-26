// SPDX-License-Identifier: MIT
#ifndef CY_SAMPLE_AUTHORED_WORLD_MATERIALS_H
#define CY_SAMPLE_AUTHORED_WORLD_MATERIALS_H
// The material graphs a world is drawn with, and whether a package holds what drawing them needs.

#include <cy/core/base/expected.h>
#include <cy/core/memory/allocator.h>
#include <cy/scene/serialization/worldfile.h>

#include <string>
#include <string_view>
#include <vector>

namespace sample::authored {

[[nodiscard]] bool is_graph(std::string_view reference) noexcept;

struct GraphUse {
    std::string object;
    /// The `.cygraph`, below the project.
    std::string reference;
    /// Drawn by the graph's shader. A terrain layer takes the graph's colour and nothing else.
    bool shaded = false;
    /// The mesh the object draws with it, when it draws one.
    std::string mesh;
};

/// Every graph an object of the world names, in the world's order.
[[nodiscard]] std::vector<GraphUse> graph_uses(const cy::scene::serialization::World& world);

/// "'Crate', materials/steel.cygraph"
[[nodiscard]] std::string named_use(const std::string& object, const std::string& reference);

/// Whether `project`, a packaged one, holds every graph the world names and the shaders each needs.
/// On a refusal `detail` names the object and the material.
[[nodiscard]] cy::Status check_materials(const std::string& project,
                                         const cy::scene::serialization::World& world,
                                         std::string& detail);

}  // namespace sample::authored

#endif  // CY_SAMPLE_AUTHORED_WORLD_MATERIALS_H
