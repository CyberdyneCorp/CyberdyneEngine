// SPDX-License-Identifier: MIT
// See actor_marks.h.

#include "actor_marks.h"

#include <cy/servers/render/picking.h>

#include <algorithm>

namespace cy::sample::editor_window {
namespace {

/// How far from the middle of a mark a click still takes it, pixels.
constexpr f32 kReach = 13.0F;

}  // namespace

bool mark_pixel(const MarkedFrame& frame, Vec3 position, Vec2& pixel) noexcept {
    return render::project_to_pixel(*frame.view, position - frame.eye, pixel) && pixel.x >= 0.0F &&
           pixel.y >= 0.0F && pixel.x < static_cast<f32>(frame.width) &&
           pixel.y < static_cast<f32>(frame.height);
}

u64 picked_mark(const MarkedFrame& frame, const PickRequest& pick,
                Span<const ActorMark> marks) noexcept {
    if (pick.kind != PickKind::Click) {
        return kNoMark;
    }
    const auto hit = std::ranges::find_if(marks, [&](const ActorMark& mark) {
        Vec2 pixel;
        return std::ranges::find(pick.excluded, mark.identity) == pick.excluded.end() &&
               mark_pixel(frame, mark.position, pixel) &&
               length(Vec2{pixel.x - pick.x, pixel.y - pick.y}) <= kReach;
    });
    return hit == marks.end() ? kNoMark : hit->identity;
}

}  // namespace cy::sample::editor_window
