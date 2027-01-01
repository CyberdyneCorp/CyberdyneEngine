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
// THREE SUITES, so that none of them runs out of time as the set grows: this one has the first half
// of `src/rendering/`, `smoke.shader_targets_rest` the other and `smoke.shader_targets_samples` the
// samples. Together they are the whole set.
//
// SMOKE, for `shader_slang`'s reason: this loads the Slang compiler and DXC and compiles about
// a hundred entry points three times each, which costs seconds rather than milliseconds.
//
// THE ROOTS ARE RELATIVE TO THE SOURCE TREE, because that is how the tool reads them and how the
// recipe runs it; the case moves there first. HOW MANY TARGETS is the build's configuration and not
// the tool's probe: a build configured with `CY_SHADER_DXIL` must produce three artefacts an entry
// point, so one whose DXC did not load fails here rather than comparing two targets and passing.

#include "shader_shards.h"

using namespace cy;
using namespace cy::shader_shards;

CY_TEST_CASE("every entry point under src/rendering compiles for every target: first twelfth") {
    compile_rendering_shard(0);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: second twelfth") {
    compile_rendering_shard(1);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: third twelfth") {
    compile_rendering_shard(2);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: fourth twelfth") {
    compile_rendering_shard(3);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: fifth twelfth") {
    compile_rendering_shard(4);
}

CY_TEST_CASE("every entry point under src/rendering compiles for every target: sixth twelfth") {
    compile_rendering_shard(5);
}
