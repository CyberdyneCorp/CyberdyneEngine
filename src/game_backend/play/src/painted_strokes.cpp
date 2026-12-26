// SPDX-License-Identifier: MIT
#include <cy/game_backend/painted_strokes.h>

#include <string_view>

namespace cy::game_backend {
namespace {

namespace ser = scene::serialization;

/// The value `component` holds for its type's field called `name`, or null.
[[nodiscard]] const ser::WorldValue* value_of(const ser::World& world,
                                              const ser::WorldTypeDecl& type,
                                              const ser::WorldComponent& component,
                                              std::string_view name) noexcept {
    for (const ser::WorldFieldDecl& field : type.fields()) {
        if (world.text(field.name) == name) {
            const ser::WorldField* held = component.find(field.file_field);
            return held != nullptr ? &held->value : nullptr;
        }
    }
    return nullptr;
}

[[nodiscard]] bool paints(const ser::World& world, const ser::WorldComponent& component) noexcept {
    const ser::WorldTypeDecl* type = world.type(component.file_type);
    if (type == nullptr || world.text(type->name) != "FoliageStroke") {
        return false;
    }
    const ser::WorldValue* enabled = value_of(world, *type, component, "enabled");
    const ser::WorldValue* tool = value_of(world, *type, component, "tool");
    if (enabled == nullptr || enabled->kind != ser::WorldValueKind::Bool || enabled->integer == 0 ||
        tool == nullptr || tool->kind != ser::WorldValueKind::Text) {
        return false;
    }
    const Span<const u8> bytes = world.blob(*tool);
    return std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()) == "paint";
}

}  // namespace

bool paints_plants(const ser::World& world) noexcept {
    for (const ser::WorldNode& node : world.nodes()) {
        if (!node.live) {
            continue;
        }
        for (const ser::WorldComponent& component : node.components()) {
            if (paints(world, component)) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace cy::game_backend
