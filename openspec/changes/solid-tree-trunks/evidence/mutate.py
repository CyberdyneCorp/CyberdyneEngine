#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for solid tree trunks.

Each mutation replaces one exact snippet, runs a suite, and restores the file. One that no test notices is
written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/solid-tree-trunks/evidence/mutate.py
Needs a built `build/dev`.
"""
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
COLLIDERS = "src/game_backend/play/src/trunk_colliders.cpp"
PLAY = "src/game_backend/play/src/authored_play.cpp"
TRUNKS = "samples/plants/plant_trunks.cpp"
LOOK = "samples/plants/plant_look.h"
WORLD = "samples/17-authored-world/world_play.cpp"

PLANTS = "samples/plants/cy_test_integration_plant_trunks"
PLAYED = "cy_test_integration_authored_play"
AUTHORED = "cy_test_integration_authored_trunks"

MUTATIONS = [
    ("a trunk is declared where the model has none", LOOK,
     "{{0.17F, 1.5F, 0.25F}, 0.070F}", "{{0.17F, 1.5F, 0.05F}, 0.070F}", PLANTS),
    ("a trunk is declared twice as thick", LOOK,
     "{{0.05F, 2.0F, -0.045F}, 0.031F}", "{{0.05F, 2.0F, -0.045F}, 0.062F}", PLANTS),
    ("a plant's lean is dropped", TRUNKS,
     "each.position, each.tilt_x, each.tilt_z", "each.position, 0.0F, 0.0F", PLANTS),
    ("a plant's turn is dropped", TRUNKS, "each.yaw, each.scale);", "0.0F, each.scale);", PLANTS),
    ("a plant's scale does not thicken its trunk", TRUNKS,
     "line[at].radius * scale", "line[at].radius * (scale / scale)", PLANTS),
    ("a cell's trunks are not turned along the trunk", COLLIDERS,
     "Quat::from_to(Vec3{0.0F, 1.0F, 0.0F}, along / metres)", "Quat::identity()", PLANTS),
    ("every kind of tree has the first one's owner", COLLIDERS,
     "owners[cell.species])", "owners[0])", PLANTS),
    ("the bodies are left when play stops", COLLIDERS,
     "(void)server_->destroy_body(body);", "(void)body;", PLANTS),
    ("a bush has a trunk", "samples/plants/plant_look.cpp",
     'plant == "broadleaf" ?', 'plant == "broadleaf" || plant == "shrub" ?', PLANTS),
    ("a refused stand leaves the cells before it", COLLIDERS,
     "        if (!added) {\n            stop();", "        if (!added) {", PLANTS),
    ("a packaged world's trees are not solid", WORLD, "what.trunks = &trunks;", "(void)trunks;",
     AUTHORED),
    ("the trunks do not stand where the terrain does", PLAY,
     "stand,\n                                  placed.translation,", "stand,\n"
     "                                  Vec3{},", AUTHORED),
    ("play starts before the painted plants have grown", PLAY,
     "what.trunks == nullptr && paints_plants(*running_->authored)", "false && paints_plants(*running_->authored)",
     PLAYED),
    ("an erased or disabled stroke is waited for", "src/game_backend/play/src/painted_strokes.cpp",
     'bytes.size()) == "paint"', 'bytes.size()) != ""', PLAYED),
    ("a kind of tree's node has another name", PLAY,
     "Name::intern(stand.species[cell.species])", 'Name::intern("tree")', AUTHORED),
]


def run(command):
    child = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    return child.returncode, child.stdout + child.stderr


def noticed(suite):
    """The failing cases, or what kept the suite from being built."""
    code, text = run(["cmake", "--build", "build/dev", "-j", "4", "--target",
                      suite.rsplit("/", 1)[-1]])
    if code:
        return "BUILD FAILED\n" + text[-1500:]
    code, text = run([f"build/dev/{suite}"])
    blocks = text.split("TEST CASE:")[1:]
    failing = {block.splitlines()[0].strip() for block in blocks if "ERROR:" in block}
    return sorted(failing) if code else []


def main():
    lines, bad = [], False
    for name, file, before, after, suite in MUTATIONS:
        path = ROOT / file
        original = path.read_text()
        assert original.count(before) == 1, (name, original.count(before))
        try:
            path.write_text(original.replace(before, after))
            found = noticed(suite)
        finally:
            path.write_text(original)
        if isinstance(found, str) or not found:
            bad = True
            lines.append(f"{'SURVIVED' if not found else found}  {name}")
        else:
            lines.append(f"noticed   {name}\n" + "".join(f"            {test}\n" for test in found))
        print(lines[-1], flush=True)
    (HERE / "falsification.txt").write_text("\n".join(lines) + "\n")
    return bad


if __name__ == "__main__":
    sys.exit(main())
