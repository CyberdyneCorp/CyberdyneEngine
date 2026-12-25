// SPDX-License-Identifier: MIT
#pragma once
// The `ScriptBehaviour` component a world file holds: the class a node runs, and the exports it
// overrides.

#include <cy/abi/cy_abi.h>
#include <cy/scene/serialization/worldfile.h>

#include <string>
#include <string_view>

namespace cy::game_backend {

struct ScriptComponent {
    const scene::serialization::WorldTypeDecl* type = nullptr;
    const scene::serialization::WorldComponent* component = nullptr;

    [[nodiscard]] bool present() const noexcept { return component != nullptr; }
};

[[nodiscard]] ScriptComponent script_component(
    const scene::serialization::World& world, const scene::serialization::WorldNode& node) noexcept;

/// The class the component names, or empty.
[[nodiscard]] std::string script_class(const scene::serialization::World& world,
                                       const ScriptComponent& script);

/// An authored override as the `CyVar` it crosses as; false for a kind no export has. Text is
/// BORROWED from the world, which outlives the call it is passed to.
[[nodiscard]] bool authored_value(const scene::serialization::World& world,
                                  const scene::serialization::WorldValue& value,
                                  CyVar& out) noexcept;

/// The node's name for a person: its own, or its identity where it has none.
[[nodiscard]] std::string shown_name(const scene::serialization::World& world,
                                     const scene::serialization::WorldNode& node);

}  // namespace cy::game_backend
