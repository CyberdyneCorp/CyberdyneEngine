// SPDX-License-Identifier: MIT
// Fewer triangles for a mesh whose shadow is small. A part of `integration.render_pipeline`.
#include <cy/core/math/scalar.h>
#include <cy/rendering/pipeline/coarse_casters.h>
#include <cy/test/test.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>
#include <vector>

using namespace cy;
using namespace cy::rendering::pipeline;

namespace {

/// A ball a metre across about `middle`, closed, with a second set of vertices along one meridian.
struct Ball {
    std::vector<Vec3> positions;
    std::vector<u32> indices;

    explicit Ball(Vec3 middle, u32 rings = 32, u32 around = 48) {
        for (u32 ring = 0; ring <= rings; ++ring) {
            for (u32 step = 0; step <= around; ++step) {
                const f32 down = math::kPi * static_cast<f32>(ring) / static_cast<f32>(rings);
                const f32 turn =
                    2.0F * math::kPi * static_cast<f32>(step % around) / static_cast<f32>(around);
                positions.push_back(middle + (Vec3{std::sin(down) * std::cos(turn), std::cos(down),
                                                   std::sin(down) * std::sin(turn)} *
                                              0.5F));
            }
        }
        for (u32 ring = 0; ring < rings; ++ring) {
            for (u32 step = 0; step < around; ++step) {
                const u32 at = (ring * (around + 1U)) + step;
                const u32 below = at + around + 1U;
                indices.insert(indices.end(), {at, at + 1U, below, at + 1U, below + 1U, below});
            }
        }
    }
    [[nodiscard]] Span<const Vec3> places() const { return {positions.data(), positions.size()}; }
    [[nodiscard]] Span<const u32> list() const { return {indices.data(), indices.size()}; }
};

}  // namespace

CY_TEST_CASE("a coarser list has fewer triangles, all of the mesh's own corners and as closed") {
    const Vec3 middle{0.31F, 1.0F, -0.2F};
    const Ball ball(middle);
    Array<u32> coarse;
    f32 error = 0.0F;
    const f32 cell = 0.11F;
    CY_REQUIRE(coarse_casters(ball.places(), {}, ball.list(), cell, coarse, error).has_value());
    CY_CHECK_GT(coarse.size(), 100U);
    CY_CHECK_LT(coarse.size(), ball.indices.size() / 4U);
    CY_CHECK_GT(error, 0.0F);
    CY_CHECK_LE(error, cell * 1.7320508F);
    std::map<std::pair<u32, u32>, i32> edges;
    for (usize at = 0; at < coarse.size(); at += 3U) {
        const u32 corners[3] = {coarse[at], coarse[at + 1U], coarse[at + 2U]};
        const Vec3 a = ball.positions[corners[0]];
        const Vec3 b = ball.positions[corners[1]];
        const Vec3 c = ball.positions[corners[2]];
        // The sphere is no farther away than a corner went.
        const Vec3 centre = (a + b + c) * (1.0F / 3.0F);
        CY_CHECK_LT(std::fabs(length(centre - middle) - 0.5F), error);
        for (u32 side = 0; side < 3U; ++side) {
            const u32 from = corners[side];
            const u32 to = corners[(side + 1U) % 3U];
            edges[{std::min(from, to), std::max(from, to)}] += from < to ? 1 : -1;
        }
    }
    // Every edge is walked as often one way as the other: there is no hole, and no side turned
    // over.
    const auto open =
        std::ranges::count_if(edges, [](const auto& edge) { return edge.second != 0; });
    CY_CHECK_EQ(open, 0);
}

CY_TEST_CASE("what two joints move is not sewn together, however near it is at rest") {
    // Two balls that touch, as an arm and a body do.
    Ball body(Vec3{});
    const Ball arm(Vec3{1.0F, 0.0F, 0.0F});
    const auto first = static_cast<u32>(body.positions.size());
    std::vector<u32> parts(body.positions.size(), 3U);
    parts.resize(body.positions.size() + arm.positions.size(), 7U);
    body.positions.insert(body.positions.end(), arm.positions.begin(), arm.positions.end());
    for (const u32 index : arm.indices) {
        body.indices.push_back(first + index);
    }
    Array<u32> coarse;
    f32 error = 0.0F;
    CY_REQUIRE(coarse_casters(body.places(), {parts.data(), parts.size()}, body.list(), 0.2F,
                              coarse, error)
                   .has_value());
    CY_CHECK_GT(coarse.size(), 0U);
    for (usize at = 0; at < coarse.size(); at += 3U) {
        CY_CHECK_EQ(parts[coarse[at]], parts[coarse[at + 1U]]);
        CY_CHECK_EQ(parts[coarse[at]], parts[coarse[at + 2U]]);
    }
    CY_CHECK(!coarse_casters(body.places(), {parts.data(), 2}, body.list(), 0.2F, coarse, error));
}

CY_TEST_CASE("a mesh is drawn with the coarsest list that its map cannot tell from it") {
    const Ball ball(Vec3{}, 64, 96);
    const auto all = static_cast<u32>(ball.indices.size());
    // The whole, and a few triangles of it that are not worth a list.
    const IndexRun runs[] = {{0, all}, {0, 60}};
    CoarseMesh mesh(current_allocator());
    CY_REQUIRE(mesh.build(ball.places(), {}, ball.list(), {runs, 2}).has_value());
    const Span<const CoarseLevel> levels = mesh.levels(0);
    CY_REQUIRE_EQ(levels.size(), usize{kCoarseLevels});
    CY_CHECK(coarse_level(levels, 0.0F) == nullptr);
    u32 before = all;
    for (const CoarseLevel& level : levels) {
        if (level.index_count == 0U) {
            continue;
        }
        CY_CHECK_LT(level.index_count, before);
        CY_CHECK_LE(level.first_index + level.index_count, mesh.indices().size());
        before = level.index_count;
        // It, or a coarser one that is off by no more.
        const CoarseLevel* const found = coarse_level(levels, level.error);
        CY_REQUIRE(found != nullptr);
        CY_CHECK_LE(found->index_count, level.index_count);
        CY_CHECK_LE(found->error, level.error);
    }
    CY_CHECK_LT(before, all / 4U);
    CY_CHECK(coarse_level(mesh.levels(1), 100.0F) == nullptr);
    CY_CHECK(mesh.levels(2).empty());
    const IndexRun past[] = {{all, 3}};
    CY_CHECK(!mesh.build(ball.places(), {}, ball.list(), {past, 1}));
}

CY_TEST_CASE("a mesh of many materials is put into a grid once a level, and not once a material") {
    const Ball ball(Vec3{}, 96, 128);
    constexpr u32 kRuns = 12;
    const auto each = static_cast<u32>(ball.indices.size() / kRuns / 3U * 3U);
    std::vector<IndexRun> runs;
    runs.reserve(kRuns);
    for (u32 run = 0; run < kRuns; ++run) {
        runs.push_back({run * each, each});
    }
    CoarseMesh mesh(current_allocator());
    CY_REQUIRE(mesh.build(ball.places(), {}, ball.list(), {runs.data(), runs.size()}).has_value());
    CY_CHECK_GT(mesh.grids(), 0U);
    CY_CHECK_LE(mesh.grids(), kCoarseLevels);
    // And each run has the triangles that it has by itself.
    for (u32 run = 0; run < kRuns; ++run) {
        CoarseMesh alone(current_allocator());
        CY_REQUIRE(alone.build(ball.places(), {}, ball.list(), {&runs[run], 1}).has_value());
        const Span<const CoarseLevel> together = mesh.levels(run);
        const Span<const CoarseLevel> single = alone.levels(0);
        CY_REQUIRE_EQ(together.size(), single.size());
        CY_CHECK(coarse_level(together, 1.0F) != nullptr);
        for (usize level = 0; level < single.size(); ++level) {
            CY_REQUIRE_EQ(together[level].index_count, single[level].index_count);
            CY_CHECK_EQ(together[level].error, single[level].error);
            const u32* const first = mesh.indices().data() + together[level].first_index;
            CY_CHECK(std::equal(first, first + together[level].index_count,
                                alone.indices().data() + single[level].first_index));
        }
    }
}
