// SPDX-License-Identifier: MIT
#pragma once
// How a world's effects are read: the first shown object with the component is it, and a number
// that is none, or is outside what the engine takes, is held to it.

#include <cy/core/math/scalar.h>
#include <cy/scene/serialization/component_reader.h>
#include <cy/scene/serialization/worldfile.h>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace cy::sample::effects {

using scene::serialization::ComponentReader;
using scene::serialization::World;
using scene::serialization::WorldNode;

struct FieldRange {
    f32 low = 0.0F;
    f32 high = 1.0F;
};

/// The number a component gives, held to a range, or `fallback` where it gives none that is one.
[[nodiscard]] inline f32 number(const ComponentReader& from, std::string_view name, f32 fallback,
                                FieldRange range) noexcept {
    const f32 value = from.real(name, fallback);
    return std::isfinite(value) ? math::clamp(value, range.low, range.high) : fallback;
}

/// Whether a file has a component of this name at all: most worlds have none of an effect, and then
/// their objects need not be looked through.
[[nodiscard]] inline bool declares(const World& world, std::string_view type) noexcept {
    return std::ranges::any_of(world.types(),
                               [&world, type](const scene::serialization::WorldTypeDecl& declared) {
                                   return world.text(declared.name) == type;
                               });
}

/// `read` the component `type` of each shown node that has one, until it answers that it has
/// enough.
template <class Read>
void read_each(const World& world, std::string_view type, const Read& read) {
    if (!declares(world, type)) {
        return;
    }
    for (const WorldNode& node : world.nodes()) {
        const ComponentReader from(world, node, type);
        if (node.shown() && from.present() && read(node, from)) {
            return;
        }
    }
}

/// `read` the component `type` of the first shown node that has one.
template <class Read>
void read_first(const World& world, std::string_view type, const Read& read) {
    read_each(world, type, [&read](const WorldNode& /*node*/, const ComponentReader& from) {
        read(from);
        return true;
    });
}

}  // namespace cy::sample::effects
