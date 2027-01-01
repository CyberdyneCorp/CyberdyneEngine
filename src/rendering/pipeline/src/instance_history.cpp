// SPDX-License-Identifier: MIT
// Last frame's instance rows, kept so the depth prepass derives per-object motion.

#include <cy/rendering/pipeline/instance_history.h>

#include <cstring>

namespace cy::rendering::pipeline {
namespace {

/// Whether two rows place a mesh identically. Bitwise, because "the same placement" here means
/// "the prepass computes the same position", and that is a statement about bits.
[[nodiscard]] bool same_placement(const InstanceTransform& a, const InstanceTransform& b) noexcept {
    // `bugprone-suspicious-memory-comparison` is right that a float has no unique representation,
    // and that is the point here, as the comment above says.
    // NOLINTBEGIN(bugprone-suspicious-memory-comparison)
    return std::memcmp(a.row0, b.row0, sizeof(a.row0)) == 0 &&
           std::memcmp(a.row1, b.row1, sizeof(a.row1)) == 0 &&
           std::memcmp(a.row2, b.row2, sizeof(a.row2)) == 0;
    // NOLINTEND(bugprone-suspicious-memory-comparison)
}

constexpr u32 kNoSlot = 0xFFFFFFFFU;

/// Whether an instance went no farther than one that moves does.
[[nodiscard]] bool walked(const InstanceTransform& before, const InstanceTransform& now) noexcept {
    const Vec3 step{now.row0[3] - before.row0[3], now.row1[3] - before.row1[3],
                    now.row2[3] - before.row2[3]};
    return dot(step, step) <= kFarthestInstanceStep * kFarthestInstanceStep;
}

}  // namespace

InstanceTransform rebase_previous_row(const InstanceTransform& row, Vec3 camera_motion) noexcept {
    InstanceTransform rebased = row;
    // The fourth column of each row is the translation; subtracting zero leaves it bit for bit.
    rebased.row0[3] = row.row0[3] - camera_motion.x;
    rebased.row1[3] = row.row1[3] - camera_motion.y;
    rebased.row2[3] = row.row2[3] - camera_motion.z;
    return rebased;
}

InstanceHistory::InstanceHistory(Allocator& allocator) noexcept
    : rows_(allocator), ids_(allocator), slots_(allocator) {}

Status InstanceHistory::index_kept() noexcept {
    slots_.clear();
    if (Status room = slots_.reserve(ids_.size()); !room) {
        return room;
    }
    for (u32 slot = 0; slot < ids_.size(); ++slot) {
        if (auto added = slots_.insert(ids_[slot], slot); !added) {
            return make_unexpected(added.error());
        }
    }
    indexed_ = true;
    return ok();
}

Expected<u32, Error> InstanceHistory::kept_slot(Span<const u64> ids, usize slot) noexcept {
    if (ids.empty() || ids_.empty()) {
        return ids.empty() && ids_.empty() && slot < rows_.size() ? static_cast<u32>(slot)
                                                                  : kNoSlot;
    }
    if (slot < ids_.size() && ids_[slot] == ids[slot]) {
        return static_cast<u32>(slot);
    }
    if (!indexed_) {
        if (Status made = index_kept(); !made) {
            return make_unexpected(made.error());
        }
    }
    const u32* found = slots_.find(ids[slot]);
    return found != nullptr ? *found : kNoSlot;
}

Status InstanceHistory::advance(Span<const InstanceTransform> current, Span<const u64> ids,
                                Vec3 camera_motion, bool cut, RowSink previous) noexcept {
    if (previous.size() != current.size()) {
        return fail(ErrorCode::InvalidArgument,
                    "instance history: the previous rows must be as many as the current ones");
    }
    if (!ids.empty() && ids.size() != current.size()) {
        return fail(ErrorCode::InvalidArgument,
                    "instance history: the stable identities must be parallel to the rows");
    }
    report_ = InstanceHistoryReport{};
    report_.previous_rows = static_cast<u32>(current.size());
    indexed_ = false;
    for (usize slot = 0; slot < current.size(); ++slot) {
        const Expected<u32, Error> then =
            cut ? Expected<u32, Error>(kNoSlot) : kept_slot(ids, slot);
        if (!then) {
            return make_unexpected(then.error());
        }
        InstanceTransform before =
            *then != kNoSlot ? rebase_previous_row(rows_[*then], camera_motion) : current[slot];
        if (*then == kNoSlot || (!ids.empty() && !walked(before, current[slot]))) {
            previous.write(slot, current[slot]);
            ++report_.new_rows;
            continue;
        }
        report_.found += *then != slot ? 1U : 0U;
        // Tint and the unused word travel with the current row: only the placement is history.
        std::memcpy(before.tint, current[slot].tint, sizeof(before.tint));
        previous.write(slot, before);
        // Its previous placement is not its current one. Under a still camera that is exactly the
        // objects that moved in the world; under a moving one the rebase rounds, and a still object
        // may count.
        if (!same_placement(before, current[slot])) {
            ++report_.moved;
        }
    }

    if (Status sized = rows_.resize(current.size()); !sized) {
        return sized;
    }
    if (!current.empty()) {
        std::memcpy(rows_.data(), current.data(), current.size() * sizeof(InstanceTransform));
    }
    if (Status sized = ids_.resize(ids.size()); !sized) {
        return sized;
    }
    if (!ids.empty()) {
        std::memcpy(ids_.data(), ids.data(), ids.size() * sizeof(u64));
    }
    return ok();
}

void InstanceHistory::reset() noexcept {
    rows_.clear();
    ids_.clear();
    slots_.clear();
    report_ = InstanceHistoryReport{};
}

}  // namespace cy::rendering::pipeline
