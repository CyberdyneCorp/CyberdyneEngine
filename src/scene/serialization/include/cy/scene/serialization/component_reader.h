// SPDX-License-Identifier: MIT
#pragma once
// A component of an authored world by the names the file gave it: what a host reads a component the
// engine reflects no type for with.

#include <cy/core/base/types.h>
#include <cy/core/math/vec.h>
#include <cy/scene/serialization/worldfile.h>

#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

namespace cy::scene::serialization {

/// One component of one node, read by field name. `present` is false when the node lacks it.
class ComponentReader {
public:
    ComponentReader(const World& world, const WorldNode& node, std::string_view type_name) noexcept
        : world_(&world) {
        for (const WorldComponent& component : node.components()) {
            const WorldTypeDecl* type = world.type(component.file_type);
            if (type != nullptr && world.text(type->name) == type_name) {
                component_ = &component;
                type_ = type;
                return;
            }
        }
    }

    [[nodiscard]] bool present() const noexcept { return component_ != nullptr; }

    [[nodiscard]] const WorldValue* value(std::string_view name) const noexcept {
        if (component_ == nullptr) {
            return nullptr;
        }
        for (const WorldFieldDecl& declaration : type_->fields()) {
            if (world_->text(declaration.name) == name) {
                const WorldField* field = component_->find(declaration.file_field);
                return field == nullptr ? nullptr : &field->value;
            }
        }
        return nullptr;
    }

    [[nodiscard]] f32 real(std::string_view name, f32 fallback) const noexcept {
        const WorldValue* found = value(name);
        if (found == nullptr) {
            return fallback;
        }
        if (found->kind == WorldValueKind::Float) {
            return found->lanes[0];
        }
        return found->kind == WorldValueKind::Int ? static_cast<f32>(found->integer) : fallback;
    }

    [[nodiscard]] i64 integer(std::string_view name, i64 fallback) const noexcept {
        const WorldValue* found = value(name);
        return found != nullptr && found->kind == WorldValueKind::Int ? found->integer : fallback;
    }

    [[nodiscard]] bool flag(std::string_view name, bool fallback) const noexcept {
        const WorldValue* found = value(name);
        return found != nullptr && found->kind == WorldValueKind::Bool ? found->integer != 0
                                                                       : fallback;
    }

    [[nodiscard]] Vec3 vector(std::string_view name, Vec3 fallback) const noexcept {
        const WorldValue* found = value(name);
        return found != nullptr && found->kind == WorldValueKind::Vec3
                   ? Vec3{found->lanes[0], found->lanes[1], found->lanes[2]}
                   : fallback;
    }

    [[nodiscard]] std::string text(std::string_view name) const {
        const WorldValue* found = value(name);
        if (found == nullptr || found->kind != WorldValueKind::Text) {
            return {};
        }
        const Span<const u8> bytes = world_->blob(*found);
        return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
    }

    /// A u64 recorded as an `int` (its bit pattern) or as decimal or `0x` text.
    [[nodiscard]] u64 word(std::string_view name) const {
        const WorldValue* found = value(name);
        if (found != nullptr && found->kind == WorldValueKind::Int) {
            u64 bits = 0;
            std::memcpy(&bits, &found->integer, sizeof(bits));
            return bits;
        }
        const std::string spelled = text(name);
        return spelled.empty() ? 0 : std::strtoull(spelled.c_str(), nullptr, 0);
    }

    /// The `world` field as a navigation world's id.
    [[nodiscard]] u32 world_id() const noexcept {
        return static_cast<u32>(integer("world", 0) & 0xFFFF'FFFF);
    }

private:
    const World* world_;
    const WorldComponent* component_ = nullptr;
    const WorldTypeDecl* type_ = nullptr;
};

}  // namespace cy::scene::serialization
