# tools/shaders — the shader toolchain's front end

`cy_shaderc` compiles the engine's Slang shader set for every target this build can emit, and
measures the agreement between them. `just build-shaders` is this tool.

    cy_shaderc targets
    cy_shaderc build [root...] [--target spirv|msl|dxil]... [--out-dir <dir>] [--verbose] [--strict]

## What it is for

`shader-system` fixes the offline pipeline as five steps, and step 4 is *"per backend: SPIR-V
retained (Vulkan), or translated (MSL for Metal, DXIL for D3D12)"*. Until M11.c the Slang front end
hard-coded `SLANG_SPIRV`, `SLANG_ENABLE_DXIL` was `OFF`, and neither MSL nor DXIL was emitted
anywhere in the tree — which is why M11.d, whose first task is a Metal and a D3D12 backend, carries
`shader-targets-emitted` as a hard prerequisite and M11.c carries
`shader-targets-for-the-next-rung` as the same claim from the other side.

## What it measures, and what it refuses to accept as evidence

**Emitting a file is not the claim.** A check that a `.metal` and a `.dxil` exist and are not empty
passes on a stub that writes the SPIR-V twice under two names. This tool makes three assertions that
such a stub fails:

1. **Each artefact is in the form its target names** — the SPIR-V magic word, a DXBC container with
   a DXIL chunk inside it, Metal Shading Language that includes `<metal_stdlib>`. The front end
   itself refuses to return an artefact that is not (`cy::shader::bytes_match_target`), so a caller
   that forgot to check cannot be handed one.
2. **The artefacts of one entry point differ from each other**, by content hash.
3. **They declare the same interface**: the same entry point name, the same stage, the same
   workgroup size, and the same parameters in the same order with the same kinds and counts.

What is deliberately **not** compared is where each target put each parameter. Metal gives buffers,
textures and samplers three separate index spaces and D3D12 gives them four register classes, so one
`Texture2D` is `(set 0, binding 2)` in SPIR-V, `texture(0)` in MSL and `t1` in DXIL for the same
declaration. Requiring those to match would be requiring a falsehood; they are printed and not
asserted.

## Telling builds apart

`source_digest.py` digests what a scene material's graph compiles to depends on: the engine's `.slang` modules,
the C++ that writes the Slang around them and drives the compiler, and the Slang version that
`deps/manifest.toml` pins. The build puts it into `cy_world_cook` and the packaged world's game, so that
packaging can refuse a cook older than the game. It does not cover the core libraries under those sources, the
C++ compiler and its flags, or a Slang that is not the pinned one.

## The set is discovered, not listed

Every `.slang` file under the roots is read into one module set, and an entry point is a
`[shader("stage")]` attribute — which is how Slang itself finds one. A list of shaders maintained
beside a directory of shaders goes stale the day somebody adds a file, and the point of this
exercise is a claim that cannot go stale quietly. Each file is reachable by every suffix of its
dotted path, so `import cy.view` and `#include "hzb_common.slang"` both resolve without the
`-I` directories the checked-in `slangc` invocations use.

A file that declares no entry point by attribute is counted and reported; it is still part of the
module set, because that is what an include-only module is.

## DXIL needs DXC, and the tool says so rather than assuming

DXIL is produced by Microsoft's DXC, which Slang fetches as a prebuilt release (`CY_SHADER_DXIL`,
on by default in Debug and Development) and loads dynamically when it is first asked to emit DXIL.
`cy_shaderc targets` answers by **compiling a shader for each target**, so a machine where that
library is missing is reported as a machine that does not emit DXIL — not as one where an option
was set.

## Every entry point, every target — and the suite that keeps it so

`--strict` also ends the run red when ONE target refused an entry point another compiled. That is a
different fact from a failure — a portability finding about one shader on one API, not a broken
shader — and the report counts the two separately (`target_refusals`, `failures`).

`m11c:every-shader-reaches-every-target` asked it of the whole tree and was declared red at M11.c.
M11.d closed it, and the strict run on the tree it started from was worse than the declaration:
`failures=2 target_refusals=3`. Four vertex stages drew from `SV_VulkanVertexID`, which DXC rejects
for every vertex shader model — `fullscreenVertex`, `cyParticleVertex`, and `cyStripVertex` and
`vgVisHwVertex`, which had landed after M11.c's measurement — and `cy/particle.slang` compiled for
no target at all, because it named `cy/frame.slang`'s `cyFrame` macro and a macro does not cross an
`import`. All four take `SV_VertexID` (and `SV_InstanceID`) now; `cy/fullscreen.slang` records what
that spelling costs on each target and why every draw of those stages starts at zero.

`tests/` is `smoke.shader_targets` and `smoke.shader_targets_rest`, a half of `src/rendering/` each, and
`smoke.shader_targets_samples`: the same measurement over the sources and the samples, on every smoke run,
requiring no failure, no disagreement and no target refusal. It was red on the tree M11.d started
from for both reasons above, so the next shader that reaches for a one-target semantic is found by
the build that adds it rather than by the next ledger run.

## The committed shader headers, and the check that keeps them current

`cy_shaderc` compiles the tree's shaders. It does not produce the compiled shaders the tree
**commits**: the `*_spirv.h` and `*_msl.h` headers that passes embed because they must exist in a
build with `CY_SHADER_SLANG` off. Each of those comes from a script beside its sources, either a
`regenerate.py` or a slangc invocation written in the `.slang` file's header comment followed by
an `embed_*.py`. None of those scripts can tell when a Slang edit left its header behind. The
particle and strip renderers' headers had been compiled against a `CyFrameData` fourteen fields
shorter than the frame's, and nothing reported it.

`embedded_headers.toml` records how every committed header is produced. `embedded_headers.py`
reads it:

    python3 tools/shaders/embedded_headers.py check --slangc <build>/Development/bin/slangc
    python3 tools/shaders/embedded_headers.py regenerate --slangc <slangc> [--group <name>]

`check` copies the working tree into a scratch directory, runs every group there, formats the
output with clang-format, and compares bytes. It fails on a stale header, on a declared header
that is missing, and on a header that matches the name patterns but is not declared. A header that
is deliberately not regenerated has an `[[excluded]]` entry with the reason: the DXIL header (DXC,
checked by its own Windows workflow) and the three render-test fixtures pinned to old commits.
It also refuses a string literal longer than 65,535 bytes, which MSVC and AppleClang do and GCC does not. Compile
MSL with `-line-directive-mode none`, or split the array, when one grows past it.

`just quality-shader-headers` runs the check's own negative cases, then the check. It is the
permanent gate `shader-headers`, and CI's `quality` job runs it after building the dev tree.

**Regenerate with a GCC-built slangc,** which is what a Linux dev build and CI's build produce. The
same Slang release built by clang orders some SPIR-V ids and decorations differently. The modules
are equivalent but the bytes differ, and several headers on main had been committed that way. When
the check fails in CI, the job uploads the regenerated headers as the `regenerated-shader-headers`
artefact, so a machine with a different slangc can commit those files as they are.

Adding a header means adding a group. For a new header whose name matches a pattern, the check
fails until a group declares it.
