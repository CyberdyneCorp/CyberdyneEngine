// SPDX-License-Identifier: MIT
#include <cy/rendering/pipeline/coarse_casters.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <compare>
#include <numeric>

namespace cy::rendering::pipeline {
namespace {

struct Cell {
    u32 part = 0;
    i32 x = 0;
    i32 y = 0;
    i32 z = 0;
    [[nodiscard]] auto operator<=>(const Cell&) const noexcept = default;
};

using Triangle = std::array<u32, 3>;

[[nodiscard]] Cell cell_of(Vec3 at, u32 part, f32 cell) noexcept {
    const auto along = [cell](f32 value) { return static_cast<i32>(std::floor(value / cell)); };
    return {part, along(at.x), along(at.y), along(at.z)};
}

/// The one of `members` nearest their middle: of several there the first, whatever their order.
[[nodiscard]] u32 middle_of(Span<const Vec3> positions, Span<const u32> members) noexcept {
    Vec3 sum;
    for (const u32 member : members) {
        sum = sum + positions[member];
    }
    const Vec3 middle = sum * (1.0F / static_cast<f32>(members.size()));
    u32 best = members[0];
    f32 nearest = length_squared(positions[best] - middle);
    for (const u32 member : members) {
        const f32 away = length_squared(positions[member] - middle);
        if (away < nearest) {
            nearest = away;
            best = member;
        }
    }
    return best;
}

/// For each vertex the one that stands for it.
[[nodiscard]] Status stand_ins(Span<const Vec3> positions, Span<const u32> parts, f32 cell,
                               Array<u32>& out) noexcept {
    const usize count = positions.size();
    Array<Cell> cells(out.allocator());
    Array<u32> order(out.allocator());
    if (Status sized = cells.resize(count); !sized) {
        return sized;
    }
    if (Status sized = order.resize(count); !sized) {
        return sized;
    }
    if (Status sized = out.resize(count); !sized) {
        return sized;
    }
    for (usize vertex = 0; vertex < count; ++vertex) {
        cells[vertex] = cell_of(positions[vertex], parts.empty() ? 0U : parts[vertex], cell);
    }
    std::iota(order.begin(), order.end(), 0U);
    std::ranges::sort(order, [&cells](u32 a, u32 b) {
        const auto by_cell = cells[a] <=> cells[b];
        return by_cell != 0 ? by_cell < 0 : a < b;
    });
    for (usize first = 0; first < count;) {
        usize last = first + 1U;
        while (last < count && cells[order[last]] == cells[order[first]]) {
            ++last;
        }
        const u32 stands = middle_of(positions, {order.data() + first, last - first});
        for (usize at = first; at < last; ++at) {
            out[order[at]] = stands;
        }
        first = last;
    }
    return ok();
}

/// The same triangle from its least corner on: which way it faces is kept.
[[nodiscard]] Triangle turned(Triangle corners) noexcept {
    std::ranges::rotate(corners, std::ranges::min_element(corners));
    return corners;
}

}  // namespace

Status coarse_casters(Span<const Vec3> positions, Span<const u32> parts, Span<const u32> indices,
                      f32 cell, Array<u32>& out, f32& error) noexcept {
    if (cell <= 0.0F || (!parts.empty() && parts.size() != positions.size())) {
        return fail(ErrorCode::InvalidArgument, "coarse casters: no cells, or a vertex of no part");
    }
    Array<u32> stands(out.allocator());
    if (Status chosen = stand_ins(positions, parts, cell, stands); !chosen) {
        return chosen;
    }
    f32 farthest = 0.0F;
    for (const u32 corner : indices) {
        farthest =
            std::max(farthest, length_squared(positions[corner] - positions[stands[corner]]));
    }
    error = std::sqrt(farthest);
    Array<Triangle> left(out.allocator());
    for (usize at = 0; at + 2U < indices.size(); at += 3U) {
        const Triangle corners{stands[indices[at]], stands[indices[at + 1U]],
                               stands[indices[at + 2U]]};
        if (corners[0] == corners[1] || corners[1] == corners[2] || corners[0] == corners[2]) {
            continue;
        }
        if (Status kept = left.push_back(turned(corners)); !kept) {
            return kept;
        }
    }
    std::ranges::sort(left);
    const Triangle* const end = std::ranges::unique(left).begin();
    for (const Triangle* triangle = left.begin(); triangle != end; ++triangle) {
        if (Status added = out.append({triangle->data(), triangle->size()}); !added) {
            return added;
        }
    }
    return ok();
}

Status CoarseMesh::build_run(Span<const Vec3> positions, Span<const u32> parts, Span<const u32> run,
                             f32 across) noexcept {
    // A call costs what a few hundred triangles do.
    constexpr usize kFewIndices = 3U * usize{256};
    usize finer = run.size();
    for (u32 level = 0; level < kCoarseLevels; ++level) {
        CoarseLevel made;
        const usize first = indices_.size();
        if (finer >= kFewIndices && across > 0.0F) {
            const f32 cell = coarse_cell(across, level);
            f32 error = 0.0F;
            if (Status built = coarse_casters(positions, parts, run, cell, indices_, error);
                !built) {
                return built;
            }
            const usize count = indices_.size() - first;
            if (count * 4U <= finer * 3U && count != 0U) {
                made = {static_cast<u32>(first), static_cast<u32>(count), error};
                finer = count;
            } else if (Status dropped = indices_.resize(first); !dropped) {
                return dropped;
            }
        }
        if (Status kept = levels_.push_back(made); !kept) {
            return kept;
        }
    }
    return ok();
}

Status CoarseMesh::build(Span<const Vec3> positions, Span<const u32> parts, Span<const u32> indices,
                         Span<const IndexRun> runs) noexcept {
    indices_.clear();
    levels_.clear();
    if (positions.empty()) {
        return ok();
    }
    Vec3 least = positions[0];
    Vec3 most = positions[0];
    for (const Vec3& at : positions) {
        least = cwise_min(least, at);
        most = cwise_max(most, at);
    }
    for (const IndexRun& run : runs) {
        if (usize{run.first} + run.count > indices.size()) {
            return fail(ErrorCode::OutOfRange, "coarse casters: a run past the mesh's indices");
        }
        if (Status built = build_run(positions, parts, {indices.data() + run.first, run.count},
                                     length(most - least));
            !built) {
            return built;
        }
    }
    return ok();
}

Span<const CoarseLevel> CoarseMesh::levels(u32 run) const noexcept {
    const usize first = usize{run} * kCoarseLevels;
    return first + kCoarseLevels <= levels_.size()
               ? Span<const CoarseLevel>{levels_.data() + first, kCoarseLevels}
               : Span<const CoarseLevel>{};
}

const CoarseLevel* coarse_level(Span<const CoarseLevel> levels, f32 allowed) noexcept {
    const CoarseLevel* found = nullptr;
    for (const CoarseLevel& level : levels) {
        if (level.index_count != 0U && level.error <= allowed) {
            found = &level;
        }
    }
    return found;
}

}  // namespace cy::rendering::pipeline
