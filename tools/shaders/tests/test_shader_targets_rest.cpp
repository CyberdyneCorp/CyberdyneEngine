// SPDX-License-Identifier: MIT
// The other half of `test_shader_targets.cpp`.
#include "shader_shards.h"

using namespace cy;
using namespace cy::shader_shards;

CY_TEST_CASE("every entry point under src/rendering compiles for every target: seventh twelfth") {
    compile_rendering_shard(6);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: eighth twelfth") {
    compile_rendering_shard(7);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: ninth twelfth") {
    compile_rendering_shard(8);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: tenth twelfth") {
    compile_rendering_shard(9);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: eleventh twelfth") {
    compile_rendering_shard(10);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: last twelfth") {
    compile_rendering_shard(11);
}
