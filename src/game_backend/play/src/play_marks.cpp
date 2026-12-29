// SPDX-License-Identifier: MIT
#include "play_marks.h"

#include <cy/rendering/selection/selection_component.h>

#include <vector>

namespace cy::game_backend {

Status PlayMarks::start(ecs::World& world) noexcept {
    const auto registered = rendering::selection::register_selection_highlight(world);
    if (!registered) {
        return make_unexpected(registered.error());
    }
    component_ = *registered;
    return ok();
}

Status PlayMarks::read(ecs::World& world, rendering::selection::HighlightSet& out) const noexcept {
    const auto found = rendering::selection::gather_highlights(world, component_, out);
    return found ? ok() : Status{make_unexpected(found.error())};
}

Status PlayMarks::gather(const gameplay::PlaySession& session, ecs::World& world,
                         const scene::serialization::World& authored,
                         rendering::selection::HighlightSet& out) noexcept {
    out.clear();
    if (Status found = read(world, by_entity_); !found) {
        return found;
    }
    if (by_entity_.empty()) {
        return ok();
    }
    // A node is before those below it, so its mark is known when theirs is asked for.
    std::vector<const rendering::selection::HighlightMark*> marked(authored.nodes().size());
    for (usize row = 0; row < marked.size(); ++row) {
        const scene::serialization::WorldNode& node = authored.nodes()[row];
        if (!node.shown()) {
            continue;
        }
        marked[row] = by_entity_.find(session.entity_at(static_cast<u32>(row)).bits());
        if (marked[row] == nullptr && node.parent < row) {
            marked[row] = marked[node.parent];
        }
        if (marked[row] == nullptr) {
            continue;
        }
        if (Status kept = out.mark(node.identity, marked[row]->kind, marked[row]->colour); !kept) {
            return kept;
        }
    }
    return ok();
}

}  // namespace cy::game_backend
