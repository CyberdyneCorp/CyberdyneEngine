// SPDX-License-Identifier: MIT
#pragma once
// A group sent to one place along one flow field: where each member stands when it gets there, and
// what it walks towards on the way.
//
// The field says how to reach the TARGET. A group cannot all stand on it, so each member has a slot
// near it that a straight walk from the target reaches. Every member follows the field until the
// line from it to its own slot is clear, and walks that line. Nothing here searches a path.

#include <cy/core/base/expected.h>
#include <cy/core/memory/array.h>
#include <cy/navigation/flow_field.h>

namespace cy::navigation {

/// Up to `count` places to stand, `spacing` apart, nearest `target` first. Each is on the field and
/// in a clear line from `target`, so whoever reaches the target can reach it. Fewer where there is
/// no more room.
[[nodiscard]] Status group_slots(const FlowField& field, Vec3 target, f32 spacing, u32 count,
                                 Array<Vec3>& out) noexcept;

/// Which slot each member takes: `out[member]` indexes `slots`, no slot twice. Members keep their
/// places in the group, front to back and side to side, so few of them cross. `slots` has at least
/// as many entries as `members`.
[[nodiscard]] Status assign_slots(Span<const Vec3> members, Span<const Vec3> slots, Vec3 target,
                                  Array<u32>& out) noexcept;

/// The point a member at `position` walks straight towards: its slot when nothing is between them,
/// and otherwise the furthest cell along the field that nothing is between. A member just off the
/// field is sent back onto it. False when the field cannot say.
[[nodiscard]] bool group_waypoint(const FlowField& field, Vec3 position, Vec3 slot,
                                  Vec3& out) noexcept;

/// Whether the search of `field` has yet to come to somewhere that a member at `position` could set
/// off along; `where` is then the first such place.
[[nodiscard]] bool group_waits_for(const FlowField& field, Vec3 position, Vec3& where) noexcept;

/// As much of `step` from `position` as stays on the field: all of it, or the part along whatever
/// it runs into. Others push a member aside, and nothing else keeps it out of a wall. A member
/// already off the field is not held.
[[nodiscard]] Vec3 group_step(const FlowField& field, Vec3 position, Vec3 step) noexcept;

}  // namespace cy::navigation
