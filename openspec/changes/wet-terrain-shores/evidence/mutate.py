#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the wet shore.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/wet-terrain-shores/evidence/mutate.py
Needs a configured `build/dev`. The shader is held to this processor half by `render.layered_surface`.
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SURFACE = "src/rendering/layered_surface/src/layered_surface.cpp"
TABLE = "src/rendering/layered_surface/src/layer_table.cpp"
GROUND = "src/rendering/layered_ground/src/layered_ground.cpp"

UNIT = "cy_test_unit_rendering_layered_surface"
GROUND_TEST = "cy_test_integration_rendering_layered_ground"

MUTATIONS = [
    ("a shore is a straight contour", SURFACE,
     "1.0F + (((height * 2.0F) - 1.0F) * 0.25F) - (noise(1.7F, 83.5F) * 0.3F) -\n                       (noise(0.43F, 19.5F) * 0.1F);",
     "1.0F + (noise(1.7F, 83.5F) * 0.0F) + (height * 0.0F);", UNIT),
    ("wet ground is not darker", SURFACE, "constexpr Vec3 kWetDarkening{0.45F, 0.42F, 0.30F};",
     "constexpr Vec3 kWetDarkening{0.0F, 0.0F, 0.0F};", UNIT),
    ("wet ground is as rough as dry", SURFACE, "ground.roughness *= 1.0F - (0.65F * wet);",
     "ground.roughness *= 1.0F - (0.0F * wet);", UNIT),
    ("the ground does not take on an opaque water's colour", SURFACE, "const f32 cover = 1.0F - (left * left);",
     "const f32 cover = (1.0F - (left * left)) * 0.5F;", UNIT),
    ("ground without water has a shore", SURFACE, "if ((features & kLayerWetShore) != 0U) {", "if (true) {", UNIT),
    ("a shore without a reach is packed", TABLE, "if (!positive(region.shore.reach_metres) ||", "if (", UNIT),
    ("a tier that shades shores does not", GROUND, "return kLayerNormalMaps | kLayerSideProjection | kLayerWetShore;",
     "return kLayerNormalMaps | kLayerSideProjection;", GROUND_TEST),
    ("the water's height does not reach the shader's place", GROUND,
     "const f32 words[4] = {eye_from_corner.x, eye_from_corner.y, eye_from_corner.z, water};",
     "const f32 words[4] = {eye_from_corner.x, eye_from_corner.y, eye_from_corner.z, water * 0.0F};", GROUND_TEST),
]


def judge(suite):
    """(did a test fail, which), or None when the mutant does not build."""
    built = subprocess.run(["ninja", "-C", "build/dev", "-j", "6", suite], cwd=ROOT, capture_output=True, text=True)
    if built.returncode != 0:
        return None, [built.stdout[-1500:]]
    done = subprocess.run([str(ROOT / "build/dev" / suite)], cwd=ROOT, capture_output=True, text=True, timeout=600)
    parts = re.split(r"TEST CASE:\s+", done.stdout + done.stderr)[1:]
    return done.returncode != 0, sorted({part.splitlines()[0] for part in parts if "ERROR:" in part})


def main():
    lines, bad = [], 0
    for name, path, old, new, suite in MUTATIONS:
        file = ROOT / path
        original = file.read_text()
        if original.count(old) != 1:
            sys.exit(f"{name}: the snippet is in {path} {original.count(old)} times")
        try:
            file.write_text(original.replace(old, new))
            noticed, failed = judge(suite)
        finally:
            file.write_text(original)
        word = {True: "noticed", False: "SURVIVED", None: "DID NOT BUILD"}[noticed]
        bad += noticed is not True
        lines.append(f"{word:<9} {name}\n" + "".join(f"            {case}\n" for case in failed))
        print(lines[-1], flush=True)
    (HERE / "falsification.txt").write_text("\n".join(lines))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
