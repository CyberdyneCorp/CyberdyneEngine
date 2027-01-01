// SPDX-License-Identifier: MIT
// The samples' part of `test_shader_targets.cpp`.
#include "shader_shards.h"

using namespace cy;
using namespace cy::shader_shards;

namespace {

/// The samples' shaders, in shards for the same budget. They are compiled beside
/// `src/rendering/shaders`, the module tree their imports name, which puts that tree's own entry
/// points in this set a second time; the sample set alone would fail every import.
constexpr u32 kSampleShards = 4;

void compile_sample_shard(u32 shard) {
    const std::string_view roots[] = {"src/rendering/shaders", "samples"};
    compile_shard(Span<const std::string_view>(roots, 2), shard, kSampleShards);
}

}  // namespace

// Regression: the ocean's `water.slang` included a shared CPU/GPU header with a `.h` extension,
// which the engine's Slang front end does not resolve (it reaches `.slang` modules only), so both
// of its entry points compiled for no target. Only the nightly ledger ran `build-shaders` over
// `samples/`, and it went red two nights running; these cases ask it on every smoke run.
CY_TEST_CASE("every entry point under samples compiles for every target: first quarter") {
    compile_sample_shard(0);
}

CY_TEST_CASE("every entry point under samples compiles for every target: second quarter") {
    compile_sample_shard(1);
}

CY_TEST_CASE("every entry point under samples compiles for every target: third quarter") {
    compile_sample_shard(2);
}

CY_TEST_CASE("every entry point under samples compiles for every target: last quarter") {
    compile_sample_shard(3);
}
