// SPDX-License-Identifier: MIT
#include <cy/game_backend/distant_poses.h>

#include <algorithm>
#include <utility>

namespace cy::game_backend {
namespace {

/// By how much one has to be smaller than a threshold to be posed less often, so that one that
/// stands at it does not go back and forth.
constexpr f32 kMargin = 0.85F;

[[nodiscard]] u32 ticks_at(f32 pixels) noexcept {
    if (pixels >= DistantPoses::kEveryTick) {
        return 1;
    }
    if (pixels >= DistantPoses::kEverySecond) {
        return 2;
    }
    return pixels >= DistantPoses::kEveryFourth ? 4U : 8U;
}

/// Straight from one matrix to another. What is between two turns of a joint is a little smaller
/// than the joint; the interval is short enough for that not to be seen.
void mix(Span<const Mat4> from, Span<const Mat4> to, f32 weight, std::vector<Mat4>& out) noexcept {
    for (usize joint = 0; joint < out.size(); ++joint) {
        for (u32 column = 0; column < 4U; ++column) {
            const Vec4& a = from[joint].columns[column];
            out[joint].columns[column] = a + ((to[joint].columns[column] - a) * weight);
        }
    }
}

}  // namespace

u32 ticks_a_pose(f32 pixels, u32 current) noexcept {
    const u32 wanted = ticks_at(pixels);
    return wanted > current ? std::max(current, ticks_at(pixels / kMargin)) : wanted;
}

void DistantPoses::clear() noexcept {
    entries_.clear();
    entries_of_.clear();
    looked_ = false;
}

DistantPoses::Entry* DistantPoses::entry_of(ecs::Entity entity) noexcept {
    const u32* const found = entries_of_.find(entity.bits());
    return found != nullptr ? &entries_[*found] : nullptr;
}

Span<const Mat4> DistantPoses::pose_of(ecs::Entity entity) const noexcept {
    const u32* const found = entries_of_.find(entity.bits());
    if (found == nullptr) {
        return {};
    }
    const std::vector<Mat4>& drawn = entries_[*found].drawn;
    return {drawn.data(), drawn.size()};
}

Expected<DistantPoses::Entry*, Error> DistantPoses::begin(ecs::Entity entity) noexcept {
    const auto index = static_cast<u32>(entries_.size());
    if (auto added = entries_of_.insert(entity.bits(), index); !added) {
        return make_unexpected(added.error());
    }
    Entry& entry = entries_.emplace_back();
    entry.entity = entity;
    return &entry;
}

void DistantPoses::forget(usize index) noexcept {
    (void)entries_of_.remove(entries_[index].entity.bits());
    if (index + 1U != entries_.size()) {
        std::swap(entries_[index], entries_.back());
        if (u32* const moved = entries_of_.find(entries_[index].entity.bits()); moved != nullptr) {
            *moved = static_cast<u32>(index);
        }
    }
    entries_.pop_back();
}

void DistantPoses::forget_unseen() noexcept {
    for (usize index = entries_.size(); index-- > 0;) {
        if (!entries_[index].seen) {
            forget(index);
        }
    }
}

Status DistantPoses::choose(animation::AnimationSystem& system, const Drawn& drawn,
                            const PoseViewer& viewer, bool elsewhere) noexcept {
    const Span<const Mat4> posed = system.poses().current(system.pose_of(drawn.entity));
    Entry* entry = entry_of(drawn.entity);
    if (entry != nullptr && entry->drawn.size() != posed.size()) {
        // It wears another rig now.
        forget(static_cast<usize>(entry - entries_.data()));
        entry = nullptr;
    }
    const f32 away = std::max(length(drawn.position - viewer.eye) - drawn.reach, 0.01F);
    const f32 pixels = drawn.reach / away * viewer.pixels_per_radian;
    // One that a game gave a rate of its own, or none, is drawn as the game sees it.
    const u32 every = system.deferrable(drawn.entity)
                          ? ticks_a_pose(pixels, entry != nullptr ? entry->every : 1U)
                          : 1U;
    if (every == 1U) {
        system.defer(drawn.entity, false);
        if (entry == nullptr || elsewhere) {
            return ok();
        }
        entry->seen = true;
        entry->every = 1U;
        if (!entry->returning) {
            entry->returning = true;
            entry->from = entry->drawn;
            entry->start = drawn_at_;
            entry->ticks = kReturnTicks;
        }
        return ok();
    }
    if (entry == nullptr) {
        // From the exact pose, which it was drawn in until now or is drawn in for the first time.
        if (Status settled = system.settle(drawn.entity); !settled) {
            return settled;
        }
        const Span<const Mat4> pose = system.poses().current(system.pose_of(drawn.entity));
        auto made = begin(drawn.entity);
        if (!made) {
            return make_unexpected(made.error());
        }
        entry = *made;
        entry->to.assign(pose.begin(), pose.end());
        entry->drawn = entry->to;
        entry->start = now_;
    } else if (entry->returning) {
        entry->to = entry->drawn;
        entry->start = now_;
        entry->ticks = 0;
        entry->returning = false;
    }
    entry->seen = true;
    entry->every = every;
    return ok();
}

void DistantPoses::renew(Entry& entry, f32 seconds) noexcept {
    if (entry.returning || now_ < entry.start + entry.ticks) {
        return;
    }
    const bool first = entry.ticks == 0U;
    // The pose of the end of the last interval, which may be a tick or two ago.
    std::swap(entry.from, entry.to);
    entry.start = std::max(entry.start + entry.ticks, now_ - std::min<u64>(now_, entry.every - 1U));
    // Each begins with an interval of another length, and they stay apart from then on.
    entry.ticks = first ? 1U + (turn_++ % entry.every) : entry.every;
    entry.to.resize(entry.from.size());
    wanted_.push_back({entry.entity,
                       static_cast<f32>(entry.start + entry.ticks - now_) * seconds,
                       {entry.to.data(), entry.to.size()}});
}

void DistantPoses::blend(Entry& entry, const animation::AnimationSystem& system) const noexcept {
    const f32 weight =
        std::min(static_cast<f32>(now_ - entry.start) / static_cast<f32>(entry.ticks), 1.0F);
    const Span<const Mat4> to = entry.returning
                                    ? system.poses().current(system.pose_of(entry.entity))
                                    : Span<const Mat4>(entry.to.data(), entry.to.size());
    entry.drawn.resize(entry.from.size());
    if (to.size() == entry.from.size()) {
        mix({entry.from.data(), entry.from.size()}, to, weight, entry.drawn);
    }
}

Status DistantPoses::update(animation::AnimationSystem& system, const PoseViewer& viewer,
                            Span<const Drawn> drawn, f32 seconds,
                            jobs::JobSystem* workers) noexcept {
    now_ = system.stats().ticks_total;
    const bool elsewhere = !looked_ || length(viewer.eye - viewer_.eye) > kElsewhere;
    system.defer_all();
    for (Entry& entry : entries_) {
        entry.seen = false;
    }
    for (const Drawn& each : drawn) {
        if (Status chosen = choose(system, each, viewer, elsewhere); !chosen) {
            return chosen;
        }
    }
    forget_unseen();
    if (Status posed = system.evaluate(workers); !posed) {
        return posed;
    }
    wanted_.clear();
    for (Entry& entry : entries_) {
        renew(entry, seconds);
    }
    if (Status posed = system.foresee({wanted_.data(), wanted_.size()}, workers); !posed) {
        return posed;
    }
    for (usize index = entries_.size(); index-- > 0;) {
        Entry& entry = entries_[index];
        if (entry.returning && now_ >= entry.start + entry.ticks) {
            forget(index);
        } else {
            blend(entry, system);
        }
    }
    viewer_ = viewer;
    drawn_at_ = now_;
    looked_ = true;
    return ok();
}

}  // namespace cy::game_backend
