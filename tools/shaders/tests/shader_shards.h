// SPDX-License-Identifier: MIT
// One shard of a shader set, compiled for every target and compared: what the three suites of
// `smoke.shader_targets` share. See `test_shader_targets.cpp`.

#ifndef CY_SHADERS_TESTS_SHADER_SHARDS_H
#define CY_SHADERS_TESTS_SHADER_SHARDS_H

#include <cy/core/memory/system_allocator.h>
#include <cy/shaders/targets.h>
#include <cy/test/test.h>

#include <cstdio>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace cy::shader_shards {

/// TWELVE SHARDS OF `src/rendering/`, ONE CASE EACH, because the smoke budget is 30 s of CPU a case
/// and the set grows with the renderer. It was one case, then thirds of the modules, then quarters
/// of the ENTRY POINTS, which differ by at most one, then eighths. When a shard nears thirty
/// seconds, split again rather than raise the budget. Each shard loads every module, as imports
/// resolve in a whole run, so the cases together are exactly the whole set.
///
/// SIX TO A SUITE, because a suite has 300 s on the clock and CI's Windows machine takes two and a
/// half times as long as a desktop: all of them and the samples' in one took from 157 to 267 s
/// there, and then ran out of time (PR #294's `test windows-x86_64`).
constexpr u32 kRenderingShards = 12;

inline void compile_shard(Span<const std::string_view> roots, u32 shard, u32 shards) {
    std::error_code moved;
    std::filesystem::current_path(CY_SOURCE_DIR, moved);
    CY_REQUIRE_FALSE(moved);

    shadertool::Options options;
    options.roots = roots;
    options.shard = shard;
    options.shards = shards;

    auto report =
        shadertool::build_shader_set(system_allocator(MemoryDomain::Assets), options, stdout);
    CY_REQUIRE(report.has_value());
    if (!report) {
        return;
    }
    // A floor, so a run that found nothing — a moved directory, an emptied glob, a shard that
    // selects no module — cannot pass. The whole set had 63 entry points when this was split.
    CY_CHECK_GE(report->entry_points, 8U);
    CY_CHECK_GT(report->comparisons, 0U);
    // Every entry point produced an artefact for every target this build is configured to emit. A
    // build whose DXC did not load would otherwise compare two targets and pass.
    CY_CHECK_EQ(report->artefacts, report->entry_points * CY_SHADER_TARGETS_EXPECTED);
    CY_CHECK_EQ(report->failures, 0U);
    CY_CHECK_EQ(report->disagreements, 0U);
    CY_CHECK_EQ(report->target_refusals, 0U);
}

inline void compile_rendering_shard(u32 shard) {
    const std::string_view roots[] = {"src/rendering"};
    compile_shard(Span<const std::string_view>(roots, 1), shard, kRenderingShards);
}

}  // namespace cy::shader_shards

#endif  // CY_SHADERS_TESTS_SHADER_SHARDS_H
