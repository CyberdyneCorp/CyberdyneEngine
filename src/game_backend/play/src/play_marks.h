// SPDX-License-Identifier: MIT
#pragma once
// What the behaviours marked with `World.highlight`, as the picture's outlines are keyed: by the
// authored node a mark is on, and every node below it.

#include <cy/ecs/component.h>
#include <cy/gameplay/play/session.h>
#include <cy/rendering/selection/highlight.h>
#include <cy/scene/serialization/worldfile.h>

namespace cy::game_backend {

class PlayMarks {
public:
    explicit PlayMarks(Allocator& allocator) noexcept : by_entity_(allocator) {}

    /// Registers the component, so that a behaviour finds it by name.
    [[nodiscard]] Status start(ecs::World& world) noexcept;
    /// This moment's marks by entity.
    [[nodiscard]] Status read(ecs::World& world,
                              rendering::selection::HighlightSet& out) const noexcept;
    /// Replaces `out` with this moment's marks.
    [[nodiscard]] Status gather(const gameplay::PlaySession& session, ecs::World& world,
                                const scene::serialization::World& authored,
                                rendering::selection::HighlightSet& out) noexcept;

private:
    ecs::ComponentTypeId component_{};
    rendering::selection::HighlightSet by_entity_;
};

}  // namespace cy::game_backend
