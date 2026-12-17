#pragma once
// SPDX-License-Identifier: MIT
#include <cy/water/foam.h>
#include <cy/water/query.h>
#include <cmath>

namespace cy::water {

/// Choose a continuous craft wake or spaced rings for a walking foot.
enum class ContactFoamKind { Craft, Foot };

/// One tracker per bow/stern or foot contact point. The caller supplies its ordinary water query;
/// no displacement, simulation clock, or physics state is written. Reset when reusing an actor.
class ContactFoam {
public:
    /// True once on a dry-to-wet edge; the caller may use this to emit visual spray.
    [[nodiscard]] bool update(FoamField& field, const world::WorldVec3d& point,
                              const WaterSample& water, ContactFoamKind kind) noexcept {
        const bool wet = water.body.is_valid() && water.column_thickness > 0.0F &&
                         water.in_water() && std::isfinite(point.x) && std::isfinite(point.z);
        const bool entered = known_ && !body_.is_valid() && wet;
        if (entered) {
            field.stamp_ring(point, 1.0F, 0.95F);
        } else if (wet && body_ == water.body) {
            if (kind == ContactFoamKind::Craft) {
                field.stamp_trail(previous_, point, 0.92F);
            } else if (std::hypot(point.x - previous_.x, point.z - previous_.z) >= 0.8) {
                field.stamp_ring(point, 1.2F, 0.55F);
            } else {
                // Keep the most recent stamped point until the wader has walked far enough.
                return false;
            }
        }
        previous_ = point;
        body_ = wet ? water.body : WaterBodyId{};
        known_ = true;
        return entered;
    }

private:
    world::WorldVec3d previous_{};
    WaterBodyId body_{};
    bool known_ = false;
};

}  // namespace cy::water
