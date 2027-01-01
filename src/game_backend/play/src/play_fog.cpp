// SPDX-License-Identifier: MIT
#include "play_fog.h"

#include <cy/abi/host.h>

#include <algorithm>
#include <cmath>

namespace cy::game_backend {
namespace {

/// Cells along the ground's longer edge at most: a metre each on ground up to that long.
constexpr f32 kMostCells = 512.0F;

[[nodiscard]] i64 fixed(f32 metres) noexcept {
    return static_cast<i64>(
        std::llround(static_cast<f64>(metres) * static_cast<f64>(gameplay::fog::kOneMetreRaw)));
}

}  // namespace

bool PlayFog::place(CyEntity entity, i64& x_raw, i64& z_raw, void* user) noexcept {
    const auto* self = static_cast<const PlayFog*>(user);
    const scene::Node node = self->session_->tree()->node(abi::from_abi(entity));
    if (!node.valid()) {
        return false;
    }
    const Vec3 at = node.world_transform().translation;
    x_raw = fixed(at.x);
    z_raw = fixed(at.z);
    return true;
}

Status PlayFog::start(abi::Host& host, const terrain::RegionSnapshot& ground,
                      Vec3 origin) noexcept {
    if (ground.positions.empty()) {
        return ok();
    }
    Vec3 low = ground.positions[0];
    Vec3 high = low;
    for (const Vec3& at : ground.positions) {
        low = cwise_min(low, at);
        high = cwise_max(high, at);
    }
    const f32 along = std::max(high.x - low.x, high.z - low.z);
    const f32 cell = std::max(1.0F, std::ceil(along / kMostCells));
    gameplay::fog::FogGridDescription grid;
    grid.width = std::max(1U, static_cast<u32>(std::ceil((high.x - low.x) / cell)));
    grid.height = std::max(1U, static_cast<u32>(std::ceil((high.z - low.z) / cell)));
    grid.cell_size_raw = fixed(cell);
    grid.origin_x_raw = fixed(origin.x + low.x);
    grid.origin_z_raw = fixed(origin.z + low.z);
    if (Status made = adapter_.create(grid); !made) {
        return made;
    }
    adapter_.set_placer(&PlayFog::place, this);
    bind_fog(host, &adapter_);
    return ok();
}

Status PlayFog::update(u64 tick) noexcept {
    return in_use() ? adapter_.update(tick) : ok();
}

bool PlayFog::covers(Vec3 place) const noexcept {
    return adapter_.shown() != gameplay::kNoTeam &&
           adapter_.fog().at(adapter_.shown(), fixed(place.x), fixed(place.z)) !=
               gameplay::fog::CellState::Visible;
}

u32 PlayFog::seen_by(Vec3 place) const noexcept {
    return in_use() ? adapter_.fog().seen_by(fixed(place.x), fixed(place.z)) : 0U;
}

void PlayFog::gather(const scene::serialization::World& authored, PlayPicture& out) {
    out.hidden.clear();
    out.fog = nullptr;
    out.team = adapter_.shown();
    if (out.team == gameplay::kNoTeam || !in_use()) {
        return;
    }
    out.fog = &adapter_.fog();
    // A node is before those below it.
    rows_.assign(authored.nodes().size(), 0);
    for (usize row = 0; row < rows_.size(); ++row) {
        const scene::serialization::WorldNode& node = authored.nodes()[row];
        if (!node.shown()) {
            continue;
        }
        const bool below = node.parent < row && rows_[node.parent] != 0;
        const ecs::Entity entity = session_->entity_at(static_cast<u32>(row));
        if (below || adapter_.hides(abi::to_abi(entity))) {
            rows_[row] = 1;
            out.hidden.push_back(node.identity);
        }
    }
    std::ranges::sort(out.hidden);
}

}  // namespace cy::game_backend
