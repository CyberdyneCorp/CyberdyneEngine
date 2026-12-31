// SPDX-License-Identifier: MIT
#include "play_decals.h"

#include <cy/scene/serialization/component_reader.h>

#include <algorithm>
#include <string>

namespace cy::game_backend {
namespace {

constexpr f64 kStepSeconds = 1.0 / 60.0;

}  // namespace

Status PlayDecals::start(abi::Host& host, const scene::serialization::World& authored) noexcept {
    budget_.set_capacity(kMostPlacedDecals);
    const auto& nodes = authored.nodes();
    for (usize row = 0; row < nodes.size(); ++row) {
        const std::string name(authored.text(nodes[row].name));
        if (!nodes[row].live || name.empty() ||
            !scene::serialization::ComponentReader(authored, nodes[row], "Decal").present()) {
            continue;
        }
        const Status added = adapter_.add_material(name.c_str(), static_cast<u32>(row));
        if (!added && added.error().code != ErrorCode::AlreadyExists) {
            return added;
        }
    }
    bind_decals(host, &adapter_);
    return ok();
}

void PlayDecals::begin_frame(u64 tick) noexcept {
    adapter_.begin_frame(static_cast<f64>(tick) * kStepSeconds);
    // The budget keeps what it threw out until told that it was read, and nobody reads it here.
    budget_.clear_evictions();
}

void PlayDecals::gather(const scene::serialization::World& authored, const PlayFog& fog,
                        PlayPicture& out) {
    const u32 team = out.fog != nullptr ? 1U << (out.team - 1U) : 0U;
    next_.clear();
    for (const rendering::DecalInstance& decal : budget_.decals()) {
        const auto known = std::ranges::find(seen_, decal.id, &Seen::mark);
        Seen mark{decal.id, known != seen_.end() ? known->teams : 0U};
        if (team != 0U && !fog.covers(decal.center)) {
            mark.teams |= team;
        }
        if (team == 0U || (mark.teams & team) != 0U) {
            out.marks.push_back({authored.nodes()[decal.material_index].identity, decal});
        }
        next_.push_back(mark);
    }
    seen_.swap(next_);
}

}  // namespace cy::game_backend
