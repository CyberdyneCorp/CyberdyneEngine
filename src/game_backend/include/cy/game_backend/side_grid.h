// SPDX-License-Identifier: MIT
#pragma once
// Who of the other sides is near a place: a uniform grid for each side. Two armies ask it of
// everybody in every tick, and most of an army's neighbours are its own, which a grid of all would
// look at too. Openspec change `fight-in-an-authored-game`.

#include <cy/core/base/expected.h>
#include <cy/core/math/vec.h>
#include <cy/core/memory/array.h>

#include <algorithm>
#include <cmath>

namespace cy::game_backend {

/// Whoever has this side has none: nobody's enemy.
inline constexpr u32 kNoSide = 0xFFFFFFFFU;

/// Those of each side sorted by where they are, made anew for a tick.
class SideGrid {
public:
    explicit SideGrid(Allocator& allocator, f32 cell_size) noexcept
        : entries_(allocator), sides_(allocator), cell_size_(cell_size) {}

    void clear() noexcept {
        entries_.clear();
        sides_.clear();
    }
    /// One of `side` at `position`, by the caller's own `index`.
    [[nodiscard]] Status add(u32 side, Vec3 position, u32 index) noexcept {
        return entries_.push_back({side, cell_of(position.z), cell_of(position.x), index});
    }
    /// After the last `add`.
    [[nodiscard]] Status sort() noexcept {
        std::ranges::sort(entries_, &before);
        sides_.clear();
        for (const Entry& entry : entries_.span()) {
            if (sides_.empty() || sides_.back() != entry.side) {
                if (Status kept = sides_.push_back(entry.side); !kept) {
                    return kept;
                }
            }
        }
        return ok();
    }
    /// How many sides there are.
    [[nodiscard]] usize sides() const noexcept { return sides_.size(); }

    /// Calls `visit(index)` for everybody of a side other than `side` whose cell is within `reach`
    /// of `centre`, which is some more than are. In an order that depends on who is where and
    /// nothing else.
    template <class Visit>
    void visit_others(u32 side, Vec3 centre, f32 reach, const Visit& visit) const noexcept {
        const i32 left = cell_of(centre.x - reach);
        const i32 right = cell_of(centre.x + reach);
        const i32 last = cell_of(centre.z + reach);
        for (const u32 other : sides_.span()) {
            for (i32 row = cell_of(centre.z - reach); other != side && row <= last; ++row) {
                const Entry first{other, row, left, 0};
                for (const auto* entry = std::ranges::lower_bound(entries_, first, &before);
                     entry != entries_.end() && entry->side == other && entry->row == row &&
                     entry->column <= right;
                     ++entry) {
                    visit(entry->index);
                }
            }
        }
    }

private:
    struct Entry {
        u32 side = 0;
        i32 row = 0;
        i32 column = 0;
        u32 index = 0;
    };

    [[nodiscard]] static bool before(const Entry& a, const Entry& b) noexcept {
        if (a.side != b.side) {
            return a.side < b.side;
        }
        if (a.row != b.row) {
            return a.row < b.row;
        }
        return a.column != b.column ? a.column < b.column : a.index < b.index;
    }
    [[nodiscard]] i32 cell_of(f32 coordinate) const noexcept {
        return static_cast<i32>(std::floor(coordinate / cell_size_));
    }

    /// By side, then row, then column, then index.
    Array<Entry> entries_;
    Array<u32> sides_;
    f32 cell_size_;
};

}  // namespace cy::game_backend
