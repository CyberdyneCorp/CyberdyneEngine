// SPDX-License-Identifier: MIT
#include "scene_materials.h"

#include <cy/graph/material/lower_material.h>
#include <cy/graph/text.h>

#include <algorithm>

namespace cy::sample::editor_window {
namespace {

using rendering::ParameterKind;
using rendering::material::CompiledProgram;
using rendering::material::Node;
using rendering::material::Op;
using rendering::material::ValueType;

/// How a target lays a constant buffer out: std140 for SPIR-V, the Metal language's own for MSL.
/// The material table's std430 is neither. They part at an array of texture slots, which std140
/// gives sixteen bytes an element, and after a three-component vector, which Metal rounds to
/// sixteen.
struct BlockRules {
    bool metal = false;
    u32 end = 0;

    static constexpr u32 align(u32 value, u32 to) noexcept { return (value + to - 1U) / to * to; }

    [[nodiscard]] u32 place(ParameterKind kind) noexcept {
        const u32 size = rendering::parameter_byte_size(kind);
        const u32 alignment = size >= 12U ? 16U : std::max(size, 4U);
        const u32 offset = align(end, alignment);
        end = offset + (metal && size == 12U ? 16U : size);
        return offset;
    }
    [[nodiscard]] u32 place_slots(u32 count) noexcept {
        const u32 offset = metal ? align(end, 4U) : align(end, 16U);
        end = offset + (count * slot_stride());
        return offset;
    }
    [[nodiscard]] u32 slot_stride() const noexcept { return metal ? 4U : 16U; }
};

[[nodiscard]] ParameterKind kind_of(ValueType type) noexcept {
    switch (type) {
        case ValueType::Vec2:
            return ParameterKind::Vec2;
        case ValueType::Vec3:
            return ParameterKind::Vec3;
        case ValueType::Vec4:
            return ParameterKind::Vec4;
        case ValueType::Int:
            return ParameterKind::Int;
        case ValueType::Bool:
            return ParameterKind::Bool;
        default:
            return ParameterKind::Float;
    }
}

/// The image each texture slot names. The material compiler keeps the slot and not the image.
[[nodiscard]] Status name_images(std::string_view source, Allocator& allocator,
                                 std::vector<SceneProgramTexture>& textures) noexcept {
    graph::NodeRegistry registry(allocator);
    if (Status status = graph::material::register_material_nodes(registry); !status) {
        return status;
    }
    graph::DiagnosticSink diagnostics(allocator);
    auto parsed = graph::parse_graph(source, &registry, allocator, diagnostics);
    if (!parsed) {
        return make_unexpected(parsed.error());
    }
    for (const graph::GraphNode& node : parsed->nodes()) {
        if (node.type.text() != "material.texture_sample") {
            continue;
        }
        const graph::Literal* symbol = parsed->property(node.key, Name::intern("symbol"));
        const graph::Literal* image = parsed->property(node.key, Name::intern("texture"));
        const std::string_view slot = symbol == nullptr ? "texture" : symbol->text.text();
        const auto named =
            std::ranges::find_if(textures, [&](const auto& entry) { return entry.name == slot; });
        if (named == textures.end() || image == nullptr || image->text.is_empty()) {
            continue;
        }
        if (!named->asset.empty() && named->asset != image->text.text()) {
            return fail(ErrorCode::InvalidArgument,
                        "two texture nodes share a slot name and name different images");
        }
        named->asset = image->text.text();
    }
    return ok();
}

/// What the frame cannot draw, by name.
[[nodiscard]] Status refuse_undrawable(const CompiledProgram& program) noexcept {
    for (const Node& node : program.module.nodes()) {
        if (node.op == Op::Transmission) {
            return fail(ErrorCode::Unsupported,
                        "it transmits light: see-through surfaces are not drawn in a scene");
        }
        if (node.op == Op::Field &&
            (node.symbol != Name::intern("wind") || node.type != ValueType::Vec3)) {
            return fail(ErrorCode::Unsupported,
                        "it reads an environment field other than wind, which a scene does not "
                        "supply");
        }
    }
    return ok();
}

struct CheckedGraph {
    rendering::material::CompiledMaterial material;
    const CompiledProgram* program = nullptr;
};

[[nodiscard]] Expected<CheckedGraph, Error> check(std::string_view source,
                                                  Allocator& allocator) noexcept {
    auto compiled = compile_scene_graph_material(source, allocator);
    if (!compiled) {
        return make_unexpected(compiled.error());
    }
    CheckedGraph checked{std::move(*compiled), nullptr};
    checked.program = checked.material.find(rendering::material::ProgramKind::Primary,
                                            rendering::material::QualityTier::High);
    if (checked.program == nullptr || checked.program->absent) {
        return fail(ErrorCode::InvalidArgument, "the material graph has no surface program");
    }
    if (Status drawable = refuse_undrawable(*checked.program); !drawable) {
        return make_unexpected(drawable.error());
    }
    return checked;
}

[[nodiscard]] Status lay_out(std::string_view source, const CompiledProgram& program,
                             shader::Target target, Allocator& allocator,
                             SceneProgram& out) noexcept {
    BlockRules rules{.metal = target == shader::Target::Msl};
    for (const auto& declared : program.module.parameters()) {
        const ParameterKind kind = kind_of(declared.type);
        out.parameters.push_back(SceneProgramParameter{std::string(declared.name.text()), kind,
                                                       rules.place(kind), declared.default_value});
    }
    const auto textures = program.module.textures();
    u32 slot = rules.place_slots(static_cast<u32>(textures.size()));
    for (const auto& declared : textures) {
        out.textures.push_back(SceneProgramTexture{std::string(declared.name.text()), {}, slot});
        slot += rules.slot_stride();
    }
    if (rules.end > rendering::kMaterialBlockBytes) {
        return fail(ErrorCode::OutOfRange,
                    "its parameters and textures do not fit the 256-byte material block");
    }
    return name_images(source, allocator, out.textures);
}

}  // namespace

Status check_scene_program(std::string_view source, Allocator& allocator,
                           shader::Target target) noexcept {
    auto checked = check(source, allocator);
    if (!checked) {
        return make_unexpected(checked.error());
    }
    SceneProgram program(allocator);
    if (Status placed = lay_out(source, *checked->program, target, allocator, program); !placed) {
        return placed;
    }
    Array<char> unit(allocator);
    return assemble_scene_material_unit(*checked->program, unit, target == shader::Target::Msl);
}

Expected<SceneProgram, Error> compile_scene_program(const SceneProgramRequest& request,
                                                    Allocator& allocator) noexcept {
    const std::string_view source = request.source;
    const shader::Target target = request.target;
    auto checked = check(source, allocator);
    if (!checked) {
        return make_unexpected(checked.error());
    }
    SceneProgram program(allocator);
    if (Status placed = lay_out(source, *checked->program, target, allocator, program); !placed) {
        return make_unexpected(placed.error());
    }
    program.has_wind = std::ranges::any_of(checked->program->module.nodes(),
                                           [](const Node& node) { return node.op == Op::Field; });
    auto stages = compile_scene_material_stages(*checked->program, allocator, target);
    if (!stages) {
        return make_unexpected(stages.error());
    }
    program.stages = std::move(*stages);
    return program;
}

}  // namespace cy::sample::editor_window
