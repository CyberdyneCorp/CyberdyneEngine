// SPDX-License-Identifier: MIT
// See cy/navigation/group_move.h.

#include <cy/navigation/group_move.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace cy::navigation {
namespace {

/// How many cells ahead a member looks for a straight walk.
constexpr u32 kLookAhead = 12;
/// How many cells off the field a member may have been pushed.
constexpr i32 kStrayCells = 2;

[[nodiscard]] Vec3 level(Vec3 v) noexcept {
    return Vec3{v.x, 0.0F, v.z};
}

/// The nearest cell of the field to a position that is just off it.
[[nodiscard]] bool nearest_cell(const FlowField& field, Vec3 position, Vec3& out) noexcept {
    const f32 size = field.params().cell_size;
    f32 best = math::kInfinity;
    for (i32 z = -kStrayCells; z <= kStrayCells; ++z) {
        for (i32 x = -kStrayCells; x <= kStrayCells; ++x) {
            const Vec3 near =
                position + Vec3{static_cast<f32>(x) * size, 0.0F, static_cast<f32>(z) * size};
            if (!field.reachable_at(near)) {
                continue;
            }
            const Vec3 centre = field.centre_at(near);
            const f32 away = length_squared(level(centre - position));
            if (away < best) {
                best = away;
                out = centre;
            }
        }
    }
    return best < math::kInfinity;
}

struct Ranked {
    u32 index = 0;
    f32 along = 0.0F;
    f32 across = 0.0F;
};

/// `places` ordered front to back in rows of `row`, and each row side to side. Ties go to the lower
/// index, so the order is the same on every run.
[[nodiscard]] Status rank(Span<const Vec3> places, usize count, Vec3 heading, usize row,
                          Array<Ranked>& out) noexcept {
    out.clear();
    for (usize index = 0; index < count; ++index) {
        const Vec3 at = places[index];
        const Ranked ranked{static_cast<u32>(index), (at.x * heading.x) + (at.z * heading.z),
                            (at.x * heading.z) - (at.z * heading.x)};
        if (Status kept = out.push_back(ranked); !kept) {
            return kept;
        }
    }
    std::ranges::sort(out, [](const Ranked& a, const Ranked& b) {
        return a.along != b.along ? a.along > b.along : a.index < b.index;
    });
    for (usize first = 0; first < count; first += row) {
        const usize last = std::min(first + row, count);
        std::ranges::sort(out.begin() + first, out.begin() + last,
                          [](const Ranked& a, const Ranked& b) {
                              return a.across != b.across ? a.across < b.across : a.index < b.index;
                          });
    }
    return ok();
}

}  // namespace

Status group_slots(const FlowField& field, Vec3 target, f32 spacing, u32 count,
                   Array<Vec3>& out) noexcept {
    out.clear();
    if (count == 0 || spacing <= 0.0F || !field.reachable_at(target)) {
        return ok();
    }
    struct Candidate {
        i32 x = 0;
        i32 z = 0;
        i32 away = 0;
    };
    Array<Candidate> candidates(out.allocator());
    // Four times the room the group needs in the open, for a target beside walls.
    const auto side = static_cast<i32>(std::ceil(std::sqrt(static_cast<f32>(count))));
    for (i32 z = -side; z <= side; ++z) {
        for (i32 x = -side; x <= side; ++x) {
            if (Status kept = candidates.push_back(Candidate{x, z, (x * x) + (z * z)}); !kept) {
                return kept;
            }
        }
    }
    std::ranges::stable_sort(candidates, {}, &Candidate::away);
    for (const Candidate& candidate : candidates) {
        const Vec3 slot = target + Vec3{static_cast<f32>(candidate.x) * spacing, 0.0F,
                                        static_cast<f32>(candidate.z) * spacing};
        if (!field.clear_line(target, slot)) {
            continue;
        }
        if (Status kept = out.push_back(slot); !kept) {
            return kept;
        }
        if (out.size() == count) {
            break;
        }
    }
    return ok();
}

Status assign_slots(Span<const Vec3> members, Span<const Vec3> slots, Vec3 target,
                    Array<u32>& out) noexcept {
    const usize count = members.size();
    if (slots.size() < count) {
        return fail(ErrorCode::InvalidArgument, "a group has fewer slots than members");
    }
    if (Status sized = out.resize(count); !sized || count == 0) {
        return sized;
    }
    Vec3 middle{};
    for (const Vec3& member : members) {
        middle = middle + member;
    }
    const Vec3 towards = level(target - (middle * (1.0F / static_cast<f32>(count))));
    const f32 distance = length(towards);
    const Vec3 heading = distance > 1e-3F ? towards * (1.0F / distance) : Vec3{0.0F, 0.0F, 1.0F};
    const auto row = static_cast<usize>(std::ceil(std::sqrt(static_cast<f32>(count))));
    Array<Ranked> stand(out.allocator());
    Array<Ranked> places(out.allocator());
    Status ranked = rank(members, count, heading, row, stand);
    ranked = ranked ? rank(slots, count, heading, row, places) : ranked;
    if (!ranked) {
        return ranked;
    }
    for (usize index = 0; index < count; ++index) {
        out[stand[index].index] = places[index].index;
    }
    return ok();
}

bool group_waypoint(const FlowField& field, Vec3 position, Vec3 slot, Vec3& out) noexcept {
    if (field.clear_line(position, slot)) {
        out = slot;
        return true;
    }
    if (!field.reachable_at(position)) {
        return nearest_cell(field, position, out);
    }
    Vec3 cell = field.centre_at(position);
    out = cell;
    for (u32 step = 0; step < kLookAhead; ++step) {
        const Vec3 direction = field.direction_at(cell);
        if (direction.x == 0.0F && direction.z == 0.0F) {
            break;
        }
        // Onto the neighbouring cell the direction names, straight or diagonal.
        const f32 size = field.params().cell_size;
        const auto towards = [size](f32 part) noexcept {
            return std::fabs(part) < 0.1F ? 0.0F : std::copysign(size, part);
        };
        cell = field.centre_at(cell + Vec3{towards(direction.x), 0.0F, towards(direction.z)});
        // The first is taken whatever is in the way: it is the way.
        if (step > 0 && !field.clear_line(position, cell)) {
            break;
        }
        out = cell;
    }
    return true;
}

bool group_waits_for(const FlowField& field, Vec3 position, Vec3& where) noexcept {
    if (field.passable_at(position)) {
        where = position;
        return !field.covers(position);
    }
    // Off the field it would go to the nearest cell of it, so all of those near have to be known.
    const f32 size = field.params().cell_size;
    for (i32 z = -kStrayCells; z <= kStrayCells; ++z) {
        for (i32 x = -kStrayCells; x <= kStrayCells; ++x) {
            where = position + Vec3{static_cast<f32>(x) * size, 0.0F, static_cast<f32>(z) * size};
            if (field.passable_at(where) && !field.covers(where)) {
                return true;
            }
        }
    }
    return false;
}

Vec3 group_step(const FlowField& field, Vec3 position, Vec3 step) noexcept {
    if (!field.reachable_at(position) || field.clear_line(position, position + step)) {
        return step;
    }
    const Vec3 along_x{step.x, step.y, 0.0F};
    const Vec3 along_z{0.0F, step.y, step.z};
    const bool x_first = std::fabs(step.x) >= std::fabs(step.z);
    for (const Vec3& part : {x_first ? along_x : along_z, x_first ? along_z : along_x}) {
        if (field.clear_line(position, position + part)) {
            return part;
        }
    }
    return Vec3{0.0F, step.y, 0.0F};
}

}  // namespace cy::navigation
