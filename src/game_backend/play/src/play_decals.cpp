// SPDX-License-Identifier: MIT
#include "play_decals.h"

#include <cy/scene/serialization/component_reader.h>

#include <algorithm>
#include <string>

namespace cy::game_backend {
namespace {

constexpr f64 kStepSeconds = 1.0 / 60.0;

/// A team's, or none for `kNoTeam`.
[[nodiscard]] u32 bit_of(gameplay::TeamId team) noexcept {
    return team != gameplay::kNoTeam ? 1U << (team - 1U) : 0U;
}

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
    adapter_.set_unseen(&PlayDecals::unseen, fog_);
    bind_decals(host, &adapter_);
    return ok();
}

bool PlayDecals::unseen(Vec3 place, const void* user) noexcept {
    const PlayFog& fog = *static_cast<const PlayFog*>(user);
    return fog.shown() != gameplay::kNoTeam && fog.covers(place);
}

void PlayDecals::begin_frame(u64 tick) noexcept {
    now_ = static_cast<f64>(tick) * kStepSeconds;
    adapter_.begin_frame(now_);
    // The budget keeps what it threw out until told that it was read, and nobody reads it here.
    budget_.clear_evictions();
}

u32 PlayDecals::teams_of(usize index) const noexcept {
    const u64 id = budget_.decals()[index].id;
    // Where it was, but for the steps in which one before it went.
    if (index < seen_.size() && seen_[index].mark == id) {
        return seen_[index].teams;
    }
    const auto known = std::ranges::find(seen_, id, &Seen::mark);
    return known != seen_.end() ? known->teams : 0U;
}

void PlayDecals::update() noexcept {
    const u32 watching = bit_of(fog_->shown());
    next_.clear();
    turned_.clear();
    const Span<const rendering::DecalInstance> decals = budget_.decals();
    for (usize index = 0; index < decals.size(); ++index) {
        const rendering::DecalInstance& decal = decals[index];
        const u32 teams = teams_of(index) | fog_->seen_by(decal.center);
        next_.push_back({decal.id, teams});
        const bool withheld = watching != 0U && (teams & watching) == 0U;
        if (withheld != decal.withheld) {
            turned_.push_back({decal.id, withheld ? 0U : watching});
        }
    }
    seen_.swap(next_);
    for (const Seen& mark : turned_) {
        (void)budget_.withhold(mark.mark, watching != 0U && mark.teams == 0U, now_);
    }
}

void PlayDecals::gather(const scene::serialization::World& authored, PlayPicture& out) const {
    const u32 watching = bit_of(fog_->shown());
    const Span<const rendering::DecalInstance> decals = budget_.decals();
    for (usize index = 0; index < decals.size(); ++index) {
        const rendering::DecalInstance& decal = decals[index];
        // One of this frame, which no step has looked at yet, was looked at as it was made. And the
        // side may be another than the last step's.
        const bool seen = watching == 0U || (teams_of(index) & watching) != 0U ||
                          (!decal.withheld && !fog_->covers(decal.center));
        if (seen) {
            out.marks.push_back({authored.nodes()[decal.material_index].identity, decal});
        }
    }
}

}  // namespace cy::game_backend
