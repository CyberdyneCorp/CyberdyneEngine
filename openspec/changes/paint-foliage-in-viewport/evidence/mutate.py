#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for painted foliage.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/paint-foliage-in-viewport/evidence/mutate.py
Needs a configured `build/dev`, and a Vulkan device for the viewport's.
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
PAINTING = "src/foliage/src/painting.cpp"
BACKEND = "src/editor_backend/src/material_service.cpp"
DRAWN = "samples/05b-editor-window/runtime/painted_plants.cpp"
SERVICES = "editor/crates/cy-editor-services/src/"
PANELS = "editor/crates/cy-editor-shell/src/panels/"

PLACE = "cy_test_integration_foliage_painting"
SERVICE = "cy_test_integration_editor_backend_foliage"
VIEWPORT = "cy_test_smoke_editor_foliage"
DOCUMENT = ["-p", "cy-editor-services", "--lib", "foliage"]
WINDOW = ["-p", "cy-editor-shell", "--test", "the_terrain_is_sculpted_in_the_viewport"]
PANEL = ["-p", "cy-editor-shell", "--lib", "terrain_foliage"]

MUTATIONS = [
    ("painting twice is denser than painting once", PAINTING,
     "out.density = math::max(out.density, amount);", "out.density += amount;", PLACE),
    ("an erase of one species takes them all", PAINTING,
     "const bool applies = stroke.species == species || stroke.species == kEveryPaintSpecies;",
     "const bool applies = stroke.op == PaintOp::Erase || stroke.species == species;", PLACE),
    ("a height limit is not tested", PAINTING,
     "ground.height < limits.min_height ||", "false ||", PLACE),
    ("a stroke's density is not part of a cluster's key", PAINTING,
     "    key = mix(key, stroke.density);\n", "", PLACE),
    ("a sculpt does not move the plants", BACKEND,
     "session.foliage_preview.follow(session.terrain_preview);", "", SERVICE),
    ("the farthest plants are drawn and the nearest left out", DRAWN,
     "std::ranges::nth_element(placed_, placed_.begin() + kCapacity, {}, away);",
     "std::ranges::nth_element(placed_, placed_.begin() + kCapacity, std::ranges::greater{}, away);",
     VIEWPORT),
    ("a stroke is not marked as in progress", SERVICES + "foliage_engine.rs",
     "const IN_PROGRESS: u8 = 2;", "const IN_PROGRESS: u8 = 1;", DOCUMENT),
    ("a sculpt does not ask for new counts", SERVICES + "foliage_engine.rs",
     "*ground == wanted.ground && *sent == payload", "*sent == payload", DOCUMENT),
    ("undoing the last stroke leaves its plants", SERVICES + "foliage_engine.rs",
     "self.sent.is_none() && wanted.bare", "wanted.bare", DOCUMENT),
    ("a stroke takes the place of a deleted one", SERVICES + "foliage.rs",
     "last.map_or(0, |last| last.saturating_add(1))",
     "last.map_or(0, |_| read_strokes(document, terrain).len() as i64)", DOCUMENT),
    ("an unknown species is recorded", SERVICES + "foliage.rs",
     "return plants.check(&self.plant);", "return Ok(());", DOCUMENT),
    ("the falloff and the density change places on the wire", SERVICES + "foliage_engine.rs",
     "        brush.falloff,\n        brush.strength,", "        brush.strength,\n        brush.falloff,",
     DOCUMENT),
    ("the panel's density does not reach the stroke", PANELS + "terrain.rs",
     "stroke.brush.strength = *density;", "let _ = density;", WINDOW),
    ("a cancelled stroke stays in the picture", PANELS + "terrain_viewport.rs",
     "    panels.editor.foliage.draw(None);\n", "", WINDOW),
    ("the engine is not shown the stroke", PANELS + "terrain_viewport.rs",
     "panels.editor.foliage.draw(Some(LiveFoliage {", "drop(Some(LiveFoliage {", WINDOW),
    ("an erase keeps the paint's limits", PANELS + "terrain_foliage.rs",
     "limits: if erase {", "limits: if erase && self.slope.is_none() {", PANEL),
]


def run(command):
    child = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    return child.returncode, child.stdout + child.stderr


def noticed(suite):
    if isinstance(suite, str):
        code, text = run(["cmake", "--build", "build/dev", "-j", "8", "--target", suite])
        if code:
            return "BUILD FAILED\n" + text[-800:]
        code, text = run([f"build/dev/{suite}"])
        return sorted(set(re.findall(r"TEST CASE: +(.*)", text))) if code else []
    code, text = run(["cargo", "test", "-j", "8", "--manifest-path", "editor/Cargo.toml", *suite])
    if "could not compile" in text:
        return "BUILD FAILED\n" + text[-800:]
    return re.findall(r"^test (\S+) \.\.\. FAILED", text, re.M) if code else []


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
