// SPDX-License-Identifier: MIT
#include "script_component.h"

namespace cy::game_backend {

namespace ser = scene::serialization;

ScriptComponent script_component(const ser::World& world, const ser::WorldNode& node) noexcept {
    for (const ser::WorldTypeDecl& type : world.types()) {
        if (world.text(type.name) == "ScriptBehaviour") {
            return ScriptComponent{&type, node.find(type.file_type)};
        }
    }
    return {};
}

std::string script_class(const ser::World& world, const ScriptComponent& script) {
    if (!script.present()) {
        return {};
    }
    for (const ser::WorldFieldDecl& field : script.type->fields()) {
        if (world.text(field.name) != "class") {
            continue;
        }
        const ser::WorldField* held = script.component->find(field.file_field);
        if (held == nullptr || held->value.kind != ser::WorldValueKind::Text) {
            return {};
        }
        const Span<const u8> bytes = world.blob(held->value);
        return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }
    return {};
}

bool authored_value(const ser::World& world, const ser::WorldValue& value, CyVar& out) noexcept {
    out = CyVar{};
    switch (value.kind) {
        case ser::WorldValueKind::Bool:
            out.type = CY_VAR_BOOL;
            out.payload.as_bool = value.integer != 0;
            return true;
        case ser::WorldValueKind::Int:
            out.type = CY_VAR_I64;
            out.payload.as_i64 = value.integer;
            return true;
        case ser::WorldValueKind::Float:
            out.type = CY_VAR_F32;
            out.payload.as_f32 = value.lanes[0];
            return true;
        case ser::WorldValueKind::Double:
            out.type = CY_VAR_F64;
            out.payload.as_f64 = value.real;
            return true;
        case ser::WorldValueKind::Text: {
            const Span<const u8> text = world.blob(value);
            out.type = CY_VAR_STRING;
            out.length = text.size();
            out.payload.as_bytes = text.data();
            return true;
        }
        default:
            return false;
    }
}

std::string shown_name(const ser::World& world, const ser::WorldNode& node) {
    const std::string_view name = world.text(node.name);
    return name.empty() ? "node " + std::to_string(node.ordinal) : std::string(name);
}

}  // namespace cy::game_backend
