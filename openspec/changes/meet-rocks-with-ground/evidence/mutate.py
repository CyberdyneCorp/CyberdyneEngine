#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for a mesh that meets the ground.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/meet-rocks-with-ground/evidence/mutate.py
Needs a configured `build/dev` with its slangc built, and a Vulkan device for the shader's mutations.
"""
import pathlib
import re
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SURFACE = "src/rendering/layered_surface/src/layered_surface.cpp"
TABLE = "src/rendering/layered_surface/src/layer_table.cpp"
GROUND = "src/rendering/layered_ground/src/layered_ground.cpp"
FORMAT = "samples/13-rts-api/map/map_format.cpp"
LAYERS = "samples/13-rts-api/map/map_layers.cpp"
SHADER = "src/rendering/shaders/cy/layered_surface.slang"

UNIT = "cy_test_unit_rendering_layered_surface"
GROUND_TEST = "cy_test_integration_rendering_layered_ground"
MAP_TEST = "cy_test_integration_rts_map"
DEVICE_TEST = "cy_test_render_layered_surface"

PROBE = "src/rendering/layered_surface/tests/shaders"
PROBE_HEADER = f"{PROBE}/layer_probe_spirv.h"

MUTATIONS = [
    ("the ground's edge follows a contour", SURFACE,
     "const f32 strays = 1.0F - (noise(0.61F, 41.5F) * 0.5F) - (noise(0.13F, 77.5F) * 0.25F);",
     "const f32 strays = 1.0F - (noise(0.61F, 41.5F) * 0.0F);", UNIT),
    ("the ground climbs any height", SURFACE, "if (above >= reach * kClimbLimit) {\n        return 0.0F;",
     "if (above >= reach * kClimbLimit) {\n        return 0.5F;", UNIT),
    ("a layer's height does not move the edge", SURFACE,
     "saturate(climb + (((ground.height * 2.0F) - 1.0F) * 2.0F * climb * (1.0F - climb)));",
     "saturate(climb + (ground.height * 0.0F));", UNIT),
    ("the foot faces as the mesh does", SURFACE, "return size > 1.0e-3F ? turned * (1.0F / size) : ground;",
     "return size > 1.0e-3F ? own : ground;", UNIT),
    ("an overhang is lit as open ground", SURFACE, "mix(saturate(1.0F + dot(own, ground)), 1.0F, touching);",
     "mix(1.0F, 1.0F, touching);", UNIT),
    ("a height is read across the wrong axis", SURFACE, "const u32 index = (z * table[23]) + x;",
     "const u32 index = (x * table[23]) + z;", UNIT),
    ("a mesh meets ground at a tier that does not", TABLE,
     "return table[22] != 0 && (table[10] & kLayerMeetsMeshes) != 0U;", "return table[22] != 0;", UNIT),
    ("heights that are not a square are packed", TABLE,
     "ground.samples.size() != static_cast<usize>(ground.edge) * ground.edge) {", "ground.samples.empty()) {", UNIT),
    ("a tier that meets meshes does not", GROUND,
     "kLayerSideProjection | kLayerWetShore | kLayerMeetsMeshes;", "kLayerSideProjection | kLayerWetShore;",
     GROUND_TEST),
    ("a mesh is drawn by the terrain's pipeline", GROUND, "select(standing_pipeline_, out);", "select(pipeline_, out);",
     GROUND_TEST),
    ("a mesh is drawn as meeting ground that has no heights", GROUND,
     "if (!meets_ || standing_pipeline_.is_null()) {", "if (standing_pipeline_.is_null()) {", GROUND_TEST),
    ("a larger table is written past the buffer", GROUND, "if (table.size() > table_words_) {",
     "if (table.size() > table_words_ + 65536U) {", GROUND_TEST),
    ("the package forgets which material meets the ground", FORMAT, "material.meets_ground = reader.get<u8>() != 0;",
     "material.meets_ground = reader.get<u8>() > 1;", MAP_TEST),
    ("the terrain's heights are packed a step apart", LAYERS, "region.ground.spacing = terrain.spacing;",
     "region.ground.spacing = terrain.spacing * 1.01F;", MAP_TEST),
    ("shader: the edge follows a contour", SHADER, "let strays = 1.0 - broad * 0.5 - fine * 0.25;",
     "let strays = 1.0 - broad * 0.0 - fine * 0.25;", DEVICE_TEST),
    ("shader: a height is read across the wrong axis", SHADER, "let index = at.y * source.word(23) + at.x;",
     "let index = at.x * source.word(23) + at.y;", DEVICE_TEST),
    ("shader: an overhang is lit as open ground", SHADER,
     "lerp(saturate(1.0 + dot(own, ground)), 1.0, smoothstep(0.7, 1.0, share))", "1.0", DEVICE_TEST),
    ("shader: the ground's relief is lost on the mesh", SHADER,
     "normalize(facing + (ground.normal - receiver.normal) * share);", "facing;", DEVICE_TEST),
]


def compile_probe(scratch):
    """The device test's shader, as `tools/shaders/embedded_headers.toml` builds it. False if it does not compile."""
    module = pathlib.Path(scratch) / "layer_probe.spv"
    built = subprocess.run([str(ROOT / "build/dev/Development/bin/slangc"), "layer_probe.slang", "-I",
                            "../../../shaders", "-target", "spirv", "-profile", "spirv_1_5", "-entry",
                            "evaluateLayers", "-stage", "compute", "-fvk-use-entrypoint-name", "-o", str(module)],
                           cwd=ROOT / PROBE, capture_output=True, text=True)
    if built.returncode != 0:
        return False
    subprocess.run([sys.executable, "tests/render/shaders/embed_spirv.py", PROBE_HEADER,
                    f"kLayerProbeSpirv={module}"], cwd=ROOT, check=True, capture_output=True)
    return True


def judge(suite):
    """(did a test fail, which), or None when the mutant does not build."""
    built = subprocess.run(["ninja", "-C", "build/dev", "-j", "6", suite], cwd=ROOT, capture_output=True, text=True)
    if built.returncode != 0:
        return None, [built.stdout[-1500:]]
    binary = next((ROOT / "build/dev").rglob(suite))
    done = subprocess.run([str(binary)], cwd=ROOT, capture_output=True, text=True, timeout=600)
    parts = re.split(r"TEST CASE:\s+", done.stdout + done.stderr)[1:]
    return done.returncode != 0, sorted({part.splitlines()[0] for part in parts if "ERROR:" in part})


def main():
    lines, bad = [], 0
    for name, path, old, new, suite in MUTATIONS:
        file = ROOT / path
        original = file.read_text()
        header = (ROOT / PROBE_HEADER).read_text()
        if original.count(old) != 1:
            sys.exit(f"{name}: the snippet is in {path} {original.count(old)} times")
        try:
            file.write_text(original.replace(old, new))
            with tempfile.TemporaryDirectory() as scratch:
                compiled = path != SHADER or compile_probe(scratch)
            noticed, failed = judge(suite) if compiled else (None, ["the shader does not compile"])
        finally:
            file.write_text(original)
            if path == SHADER:
                (ROOT / PROBE_HEADER).write_text(header)
        word = {True: "noticed", False: "SURVIVED", None: "DID NOT BUILD"}[noticed]
        bad += noticed is not True
        lines.append(f"{word:<9} {name}\n" + "".join(f"            {case}\n" for case in failed))
        print(lines[-1], flush=True)
    (HERE / "falsification.txt").write_text("\n".join(lines))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
