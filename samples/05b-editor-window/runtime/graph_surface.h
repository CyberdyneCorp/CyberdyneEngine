// SPDX-License-Identifier: MIT
#pragma once
// What a material graph's text says before anything compiles it.

#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/allocator.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cy::sample::editor_window {

/// The subset of a compiled material the authored frame's standard-material path can represent.
struct GraphColour {
    Vec4 value;
    std::string parameter;
    bool vertex = false;
};

/// Extract the supported surface colour. Vertex roots are allowed only for the scene path that
/// also prepares their compiled pipeline variants.
[[nodiscard]] Expected<GraphColour, Error> graph_diffuse_colour(std::string_view source,
                                                                Allocator& allocator,
                                                                bool allow_vertex = false) noexcept;

struct GraphSurface {
    struct Default {
        std::string symbol;
        Vec4 value;
    };

    /// Set for a graph of one constant diffuse colour, which the standard material draws without a
    /// compiler. Any other graph has to be compiled.
    std::optional<GraphColour> flat;
    /// The colour standing for the surface where its shader does not run: the graph's own when its
    /// diffuse is a constant or a parameter, and grey otherwise.
    Vec3 colour{0.5F, 0.5F, 0.5F};
    std::vector<Default> defaults;

    [[nodiscard]] const Vec4* default_of(std::string_view symbol) const noexcept;
};

[[nodiscard]] Expected<GraphSurface, Error> read_graph_surface(std::string_view source,
                                                               Allocator& allocator) noexcept;

}  // namespace cy::sample::editor_window
