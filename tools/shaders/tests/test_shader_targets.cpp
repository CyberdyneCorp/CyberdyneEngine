// SPDX-License-Identifier: MIT
// THE ENGINE'S OWN SHADERS, COMPILED FOR EVERY TARGET THIS BUILD EMITS. M11.d, which closed
// `m11c:every-shader-reaches-every-target`.
//
// `just build-shaders --strict src samples` asks this of the whole tree and is a ledger criterion;
// this suite asks it of `src/rendering/` and `samples/` on every `just test-smoke`, so the question
// is answered by the build that breaks it rather than by the next ledger run. It exists because of
// the two defects that run found, and a third (the samples cases at the end):
//
//   * FOUR VERTEX STAGES THAT ONE TARGET REFUSED. `fullscreenVertex`, `cyParticleVertex`,
//     `cyStripVertex` and `vgVisHwVertex` took `SV_VulkanVertexID` (and the last one
//     `SV_VulkanInstanceID`), which DXC rejects for every vertex shader model. They take the
//     portable `SV_VertexID` and `SV_InstanceID` now; see `cy/fullscreen.slang` for what that costs
//     on each target and why every draw feeding them starts at zero.
//   * ONE MODULE THAT NO TARGET COMPILED. `cy/particle.slang` named `cyFrame`, which
//     `cy/frame.slang` turned into a macro when its view block became a parameter block — and a
//     macro does not cross an `import`. The checked-in `particle_spirv.h` hid it: it was compiled
//     before the change, so the renderer kept drawing while its source compiled for nothing.
//
// SMOKE, for `shader_slang`'s reason: this loads the Slang compiler and DXC and compiles about
// thirty-five entry points three times each, which costs seconds rather than milliseconds.
//
// THE ROOTS ARE RELATIVE TO THE SOURCE TREE, because that is how the tool reads them and how the
// recipe runs it; the case moves there first. HOW MANY TARGETS is the build's configuration and not
// the tool's probe: a build configured with `CY_SHADER_DXIL` must produce three artefacts an entry
// point, so one whose DXC did not load fails here rather than comparing two targets and passing.

#include <cy/core/memory/system_allocator.h>
#include <cy/shaders/targets.h>
#include <cy/test/test.h>

#include <cstdio>
#include <filesystem>
#include <string_view>
#include <system_error>

using namespace cy;

namespace {

/// EIGHT SHARDS, ONE CASE EACH, because the smoke budget is 30 s of CPU a case and the set grows
/// with the renderer. It was one case, then thirds of the modules, then quarters of the ENTRY
/// POINTS, which differ by at most one; at 115 entry points a quarter held 29 and spent 32.34 s on
/// a hosted linux-x86_64 runner (PR #224's `test linux-x86_64`). An eighth holds 15 at most. When
/// one nears thirty again, split again rather than raise the budget. Each shard loads every module
/// — imports resolve as in a whole run — so the cases together are exactly the whole set, with
/// every check below applied to each.
constexpr u32 kShards = 8;

/// The samples' shaders, in three shards for the same budget reason (about 23 s of CPU together).
/// They are compiled beside `src/rendering/shaders`, the module tree their imports name, which puts
/// that tree's own entry points in this set a second time; the sample set alone would fail every
/// import.
constexpr u32 kSampleShards = 3;

void compile_shard(Span<const std::string_view> roots, u32 shard, u32 shards) {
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
    CY_CHECK_GE(report->entry_points, 10U);
    CY_CHECK_GT(report->comparisons, 0U);
    // Every entry point produced an artefact for every target this build is configured to emit. A
    // build whose DXC did not load would otherwise compare two targets and pass.
    CY_CHECK_EQ(report->artefacts, report->entry_points * CY_SHADER_TARGETS_EXPECTED);
    CY_CHECK_EQ(report->failures, 0U);
    CY_CHECK_EQ(report->disagreements, 0U);
    CY_CHECK_EQ(report->target_refusals, 0U);
}

void compile_rendering_shard(u32 shard) {
    const std::string_view roots[] = {"src/rendering"};
    compile_shard(Span<const std::string_view>(roots, 1), shard, kShards);
}

void compile_sample_shard(u32 shard) {
    const std::string_view roots[] = {"src/rendering/shaders", "samples"};
    compile_shard(Span<const std::string_view>(roots, 2), shard, kSampleShards);
}

}  // namespace

CY_TEST_CASE("every entry point under src/rendering compiles for every target: first eighth") {
    compile_rendering_shard(0);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: second eighth") {
    compile_rendering_shard(1);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: third eighth") {
    compile_rendering_shard(2);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: fourth eighth") {
    compile_rendering_shard(3);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: fifth eighth") {
    compile_rendering_shard(4);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: sixth eighth") {
    compile_rendering_shard(5);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: seventh eighth") {
    compile_rendering_shard(6);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: last eighth") {
    compile_rendering_shard(7);
}

// Regression: the ocean's `water.slang` included a shared CPU/GPU header with a `.h` extension,
// which the engine's Slang front end does not resolve (it reaches `.slang` modules only), so both
// of its entry points compiled for no target. Only the nightly ledger ran `build-shaders` over
// `samples/`, and it went red two nights running; these cases ask it on every smoke run.
CY_TEST_CASE("every entry point under samples compiles for every target: first third") {
    compile_sample_shard(0);
}

CY_TEST_CASE("every entry point under samples compiles for every target: second third") {
    compile_sample_shard(1);
}

CY_TEST_CASE("every entry point under samples compiles for every target: last third") {
    compile_sample_shard(2);
}
