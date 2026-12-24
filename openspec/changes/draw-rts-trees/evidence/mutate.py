#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the RTS map's trees.

Each mutation replaces one exact snippet, runs the named test, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/draw-rts-trees/evidence/mutate.py
Needs a configured `build/dev`, and a Vulkan device for the last two.
"""
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
DRAW = "samples/plants/plant_draw.cpp"
RENDER = "samples/13-rts-api/host/map_render.cpp"
PLANTS = ("cy_test_integration_rts_map_plants", "integration.rts_map_plants")
DRAWN = ("cy_test_smoke_rts_api_map", "smoke.rts_api_map")

MUTATIONS = [
    ("a plant keeps its own height", DRAW, "return Vec3{breadth, height, breadth};",
     "return Vec3{breadth, breadth + (height * 0.0F), breadth};", PLANTS),
    ("a crown covers twice the ground", DRAW, "std::sqrt((other.x * other.z) /",
     "std::sqrt((2.0F * other.x * other.z) /", PLANTS),
    ("the cards are shown from overhead", DRAW, "return std::max(coverage, threshold *",
     "return std::min(coverage, threshold *", PLANTS),
    ("the tier's detail is ignored", DRAW, "coverage * detail.coverage_scale", "coverage", PLANTS),
    ("a caster is as fine as the picture", DRAW, "detail.shadow_coarser", "0U", PLANTS),
    ("the trees are not drawn as plants", RENDER, "report.grown += 1;", "report.grown += 0;", DRAWN),
]


def run(target):
    build, test = target
    made = subprocess.run(["cmake", "--build", "build/dev", "-j", "9", "--target", build, "cy_sample_rts-api"],
                          cwd=ROOT, capture_output=True, text=True)
    if made.returncode != 0:
        return "does not build"
    ran = subprocess.run(["ctest", "--test-dir", "build/dev", "-R", f"^{test}$"], cwd=ROOT, capture_output=True,
                         text=True)
    return "passes" if ran.returncode == 0 else "fails"


def main():
    lines, survived = [], 0
    for name, path, before, after, target in MUTATIONS:
        source = ROOT / path
        original = source.read_text()
        if original.count(before) != 1:
            sys.exit(f"{name}: the snippet is in {path} {original.count(before)} times")
        try:
            source.write_text(original.replace(before, after))
            result = run(target)
        finally:
            source.write_text(original)
        caught = result == "fails"
        survived += not caught
        lines.append(f"{'CAUGHT  ' if caught else 'SURVIVED'}  {name}: {target[1]} {result}")
        print(lines[-1], flush=True)
    lines += [f"{t[1]} unchanged: {run(t)}" for t in (PLANTS, DRAWN)]
    print("\n".join(lines[-2:]))
    (HERE / "falsification.txt").write_text("\n".join(lines) + "\n")
    sys.exit(1 if survived else 0)


if __name__ == "__main__":
    main()
