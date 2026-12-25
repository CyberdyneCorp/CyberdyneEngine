// SPDX-License-Identifier: MIT
#include "graph_surface.h"

#include <cy/graph/material/lower_material.h>
#include <cy/graph/text.h>

#include <algorithm>

namespace cy::sample::editor_window {
namespace {

[[nodiscard]] Expected<graph::Graph, Error> parse(std::string_view source,
                                                  Allocator& allocator) noexcept {
    graph::NodeRegistry registry(allocator);
    if (Status status = graph::material::register_material_nodes(registry); !status) {
        return make_unexpected(status.error());
    }
    graph::DiagnosticSink diagnostics(allocator);
    auto parsed = graph::parse_graph(source, &registry, allocator, diagnostics);
    if (!parsed) {
        return make_unexpected(parsed.error());
    }
    if (diagnostics.errors() != 0) {
        return fail(ErrorCode::InvalidArgument, "authored frame: material graph has unknown nodes");
    }
    return std::move(*parsed);
}

[[nodiscard]] bool has_vertex_stage(const graph::Graph& authored) noexcept {
    return std::ranges::any_of(authored.nodes(), [](const graph::GraphNode& node) {
        return node.type.text() == "material.vertex_output" ||
               node.type.text() == "material.vertex_interpolant";
    });
}

/// The node wired into `pin` of `node`; the last one, where a pin was wired twice.
[[nodiscard]] graph::NodeKey feeding(const graph::Graph& authored, graph::NodeKey node,
                                     std::string_view pin) noexcept {
    graph::NodeKey from = graph::kInvalidNodeKey;
    for (const graph::Link& link : authored.links()) {
        if (link.to == node && link.to_pin.text() == pin) {
            from = link.from;
        }
    }
    return from;
}

[[nodiscard]] Expected<GraphColour, Error> diffuse_colour(const graph::Graph& authored,
                                                          bool allow_vertex) noexcept {
    if (has_vertex_stage(authored)) {
        if (!allow_vertex) {
            return fail(ErrorCode::Unsupported,
                        "authored scene renderer has no vertex-stage material pass");
        }
        // The compiled fragment owns this graph's surface. The standard material table still
        // needs a valid row for depth and draw setup, but its colour is not the shaded result.
        return GraphColour{Vec4{1.0F, 1.0F, 1.0F, 1.0F}, {}, true};
    }
    if (authored.nodes().size() != 4 || authored.links().size() != 4) {
        return fail(ErrorCode::Unsupported,
                    "authored frame: only constant-colour diffuse graphs are supported here");
    }
    graph::NodeKey output = graph::kInvalidNodeKey;
    for (const graph::GraphNode& node : authored.nodes()) {
        if (node.type.text() == "material.output") {
            output = node.key;
        }
    }
    const graph::NodeKey diffuse = feeding(authored, output, "surface");
    const graph::NodeKey opacity = feeding(authored, output, "opacity");
    const graph::NodeKey colour = feeding(authored, diffuse, "colour");
    const graph::NodeKey weight = feeding(authored, diffuse, "weight");
    const graph::GraphNode* closure = authored.find_node(diffuse);
    const graph::GraphNode* constant = authored.find_node(colour);
    const graph::GraphNode* opacity_node = authored.find_node(opacity);
    if (closure == nullptr || closure->type.text() != "material.diffuse" || constant == nullptr ||
        (constant->type.text() != "material.constant" &&
         constant->type.text() != "material.parameter") ||
        opacity_node == nullptr || opacity_node->type.text() != "material.constant" ||
        weight != opacity) {
        return fail(ErrorCode::Unsupported,
                    "authored frame: graph material requires a constant-colour diffuse surface");
    }
    const bool parameter = constant->type.text() == "material.parameter";
    const graph::Literal* value =
        authored.property(colour, Name::intern(parameter ? "default" : "value"));
    const graph::Literal* type = authored.property(colour, Name::intern("type"));
    const graph::Literal* alpha = authored.property(opacity, Name::intern("value"));
    const graph::Literal* alpha_type = authored.property(opacity, Name::intern("type"));
    if (value == nullptr || type == nullptr || type->text.text() != "float3") {
        return fail(ErrorCode::Unsupported,
                    "authored frame: graph material diffuse colour must be float3");
    }
    if (alpha == nullptr || alpha_type == nullptr || alpha_type->text.text() != "float" ||
        alpha->value.x != 1.0F) {
        return fail(ErrorCode::Unsupported,
                    "authored frame: graph material opacity must be constant one");
    }
    const graph::Literal* symbol = authored.property(colour, Name::intern("symbol"));
    return GraphColour{Vec4{value->value.x, value->value.y, value->value.z, 1.0F},
                       parameter && symbol != nullptr ? std::string(symbol->text.text()) : "",
                       false};
}

/// The value of the node feeding the first diffuse closure's colour, when it is one value.
[[nodiscard]] std::optional<Vec3> plain_diffuse(const graph::Graph& authored) noexcept {
    for (const graph::Link& link : authored.links()) {
        const graph::GraphNode* closure = authored.find_node(link.to);
        const graph::GraphNode* colour = authored.find_node(link.from);
        if (closure == nullptr || colour == nullptr || closure->type.text() != "material.diffuse" ||
            link.to_pin.text() != "colour") {
            continue;
        }
        const bool parameter = colour->type.text() == "material.parameter";
        if (!parameter && colour->type.text() != "material.constant") {
            return std::nullopt;
        }
        const graph::Literal* value =
            authored.property(link.from, Name::intern(parameter ? "default" : "value"));
        if (value == nullptr) {
            return std::nullopt;
        }
        return Vec3{value->value.x, value->value.y, value->value.z};
    }
    return std::nullopt;
}

}  // namespace

Expected<GraphColour, Error> graph_diffuse_colour(std::string_view source, Allocator& allocator,
                                                  bool allow_vertex) noexcept {
    auto authored = parse(source, allocator);
    if (!authored) {
        return make_unexpected(authored.error());
    }
    return diffuse_colour(*authored, allow_vertex);
}

const Vec4* GraphSurface::default_of(std::string_view symbol) const noexcept {
    for (const Default& entry : defaults) {
        if (entry.symbol == symbol) {
            return &entry.value;
        }
    }
    return nullptr;
}

Expected<GraphSurface, Error> read_graph_surface(std::string_view source,
                                                 Allocator& allocator) noexcept {
    auto authored = parse(source, allocator);
    if (!authored) {
        return make_unexpected(authored.error());
    }
    GraphSurface surface;
    if (auto flat = diffuse_colour(*authored, false); flat) {
        surface.flat = std::move(*flat);
        surface.colour = surface.flat->value.xyz();
    } else {
        surface.colour = plain_diffuse(*authored).value_or(surface.colour);
    }
    for (const graph::GraphNode& node : authored->nodes()) {
        const graph::Literal* symbol = authored->property(node.key, Name::intern("symbol"));
        const graph::Literal* value = authored->property(node.key, Name::intern("default"));
        if (node.type.text() == "material.parameter" && symbol != nullptr && value != nullptr) {
            surface.defaults.push_back(
                {std::string(symbol->text.text()),
                 Vec4{value->value.x, value->value.y, value->value.z, value->value.w}});
        }
    }
    return surface;
}

}  // namespace cy::sample::editor_window
