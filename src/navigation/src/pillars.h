// SPDX-License-Identifier: MIT
#pragma once
// Which cells of a voxelised tile a `NavPillar` keeps an agent off. Both back ends ask here, after
// they have eroded by the agent radius, so one input leaves the same gap in either mesh.

#include <cy/navigation/build.h>

#include <algorithm>
#include <cmath>

namespace cy::navigation::detail {

/// A half-open range of cells of a tile's grid.
struct CellRange {
    i32 first_x = 0;
    i32 last_x = 0;
    i32 first_z = 0;
    i32 last_z = 0;
};

class PillarReach {
public:
    PillarReach(const NavPillar& pillar, const NavBuildParams& params) noexcept
        : pillar_(pillar),
          agent_height_(params.agent_height),
          // To a cell's centre, so that no part of a cell that is kept is in reach.
          metres_(pillar.radius + params.agent_radius + (params.cell_size * kHalfDiagonal)) {}

    /// The cells that can be in reach, of a grid of `width` by `depth` from (`x`, `z`).
    [[nodiscard]] CellRange cells(f32 x, f32 z, f32 cell, u32 width, u32 depth) const noexcept {
        const auto index = [cell](f32 metres, u32 limit) noexcept {
            return static_cast<i32>(
                std::fmin(std::fmax(std::floor(metres / cell), 0.0F), static_cast<f32>(limit)));
        };
        const Vec3 a = pillar_.foot;
        const Vec3 b = pillar_.top;
        return {index(std::fmin(a.x, b.x) - metres_ - x, width),
                index(std::fmax(a.x, b.x) + metres_ - x + cell, width),
                index(std::fmin(a.z, b.z) - metres_ - z, depth),
                index(std::fmax(a.z, b.z) + metres_ - z + cell, depth)};
    }

    /// Whether an agent standing on `floor`, a cell's centre, would touch the pillar. Only the part
    /// of it between the agent's feet and head counts: a leaning one is walked under.
    [[nodiscard]] bool blocks(Vec3 floor) const noexcept {
        const Vec3 along = pillar_.top - pillar_.foot;
        const f32 low = floor.y - pillar_.radius - pillar_.foot.y;
        const f32 high = floor.y + agent_height_ + pillar_.radius - pillar_.foot.y;
        f32 from = 0.0F;
        f32 to = 1.0F;
        if (std::fabs(along.y) > 1e-6F) {
            from = std::fmax(from, std::fmin(low / along.y, high / along.y));
            to = std::fmin(to, std::fmax(low / along.y, high / along.y));
        } else if (low > 0.0F || high < 0.0F) {
            return false;
        }
        if (from > to) {
            return false;
        }
        const f32 x = floor.x - pillar_.foot.x;
        const f32 z = floor.z - pillar_.foot.z;
        const f32 length = (along.x * along.x) + (along.z * along.z);
        const f32 nearest = length > 0.0F ? ((x * along.x) + (z * along.z)) / length : from;
        const f32 at = std::clamp(nearest, from, to);
        const f32 dx = x - (at * along.x);
        const f32 dz = z - (at * along.z);
        return (dx * dx) + (dz * dz) < metres_ * metres_;
    }

private:
    static constexpr f32 kHalfDiagonal = 0.70710678F;

    NavPillar pillar_;
    f32 agent_height_ = 0.0F;
    f32 metres_ = 0.0F;
};

}  // namespace cy::navigation::detail
