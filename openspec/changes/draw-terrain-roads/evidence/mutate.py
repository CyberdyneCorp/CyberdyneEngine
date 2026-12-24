#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the terrain's roads.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/draw-terrain-roads/evidence/mutate.py
Needs a configured `build/dev`. CARGO_TARGET_DIR is honoured.
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
ROAD = "src/terrain/src/road.cpp"
STACK = "src/terrain/src/stack.cpp"
SERVICE = "src/editor_backend/src/terrain_service.cpp"
LINE = "editor/crates/cy-editor-services/src/terrain_road.rs"
TOOL = "editor/crates/cy-editor-shell/src/panels/terrain_road.rs"

TERRAIN = "cy_test_integration_terrain_authoring"
BACKEND = "cy_test_integration_editor_backend_terrain"
SERVICES = ["-p", "cy-editor-services", "--lib", "terrain"]
WINDOW = ["-p", "cy-editor-shell", "--test", "the_terrain_is_sculpted_in_the_viewport"]

MUTATIONS = [
    ("the climb overshoots its points", ROAD, "(in * on > 0.0) ? (2.0 * in * on) / (in + on) : 0.0",
     "(in + on) * 0.5", TERRAIN),
    ("the curve is straight pieces", ROAD, "from.x * length, b.x, to.x * length", "b.x - a.x, b.x, b.x - a.x",
     TERRAIN),
    ("a road is level only on its line", STACK, "const auto beyond = static_cast<f32>(hit.distance - half_width);",
     "const auto beyond = static_cast<f32>(hit.distance);", TERRAIN),
    ("a road's edge is a clean cut", STACK, "return 1.0F - smooth(across + (wear * across * (1.0F - across)));",
     "return 1.0F - smooth(across + (0.0F * wear));", TERRAIN),
    ("a road's surface lies off its line", STACK,
     "is_roadbed(modifier) ? layout_.tile_size(coord.level) / (2.0 * kTileQuads) : 0.0;", "0.0;", TERRAIN),
    ("a road reaches only as far as its width", STACK,
     "return std::max(static_cast<f64>(modifier.radius), static_cast<f64>(modifier.period) * 0.5);",
     "return static_cast<f64>(modifier.period) * 0.5;", TERRAIN),
    ("a road being moved marks navigation stale", SERVICE, "if (same_terrain && moving_a_road) {",
     "if (same_terrain && moving_a_road && request.empty()) {", BACKEND),
    ("a road from an earlier document cannot be moved", SERVICE,
     "kind == static_cast<u8>(RecordKind::Road) ||\n", "false ||\n", BACKEND),
    ("every point stands on the ground under the first", SERVICE,
     "const f32 height = heights.empty() ? decoded.modifier.height : heights[at];",
     "const f32 height = heights.empty() ? decoded.modifier.height : heights[0];", BACKEND),
    ("the line is taken before its points", LINE, "&& distance <= POINT_REACH", "&& distance <= POINT_REACH * 0.0",
     SERVICES),
    ("a road may be left with one point", LINE, "if self.points.len() <= 2 ||", "if self.points.len() <= 1 ||", SERVICES),
    ("a moved road is not recorded", TOOL, "if !drag.changed || !drag.line.is_road() {", "if drag.changed {",
     WINDOW),
    ("the ground does not follow a dragged point", TOOL, "panels.editor.terrain.draw(live);", "drop(live);", WINDOW),
    ("a press on another road's line changes it", TOOL,
     "Some((id, _, Grip::Line(_))) if edited != Some(id) => {",
     "Some((id, _, Grip::Line(_))) if edited != Some(id) && edited == Some(terrain) => {", WINDOW),
    ("Escape records the drag it cancels", TOOL, "Outcome::BrushCancelled => abandon(panels),",
     "Outcome::BrushCancelled => finish(panels),", WINDOW),
    ("Delete does nothing over the viewport", TOOL, "if ui.input(|input| input.key_pressed(egui::Key::Delete)) {",
     "if ui.input(|input| input.key_pressed(egui::Key::F20)) {", WINDOW),
]


def judge(suite):
    """(did a test fail, which), or None when the mutant does not build."""
    if isinstance(suite, list):
        built = subprocess.run(["cargo", "test", "-q", "--no-run", *suite], cwd=ROOT / "editor",
                               capture_output=True, text=True)
        command = ["cargo", "test", *suite]
        where = ROOT / "editor"
    else:
        built = subprocess.run(["ninja", "-C", "build/dev", "-j", "6", suite], cwd=ROOT, capture_output=True, text=True)
        command = [str(ROOT / "build/dev" / suite)]
        where = ROOT
    if built.returncode != 0:
        return None, [(built.stdout + built.stderr)[-1500:]]
    done = subprocess.run(command, cwd=where, capture_output=True, text=True, timeout=600)
    text = done.stdout + done.stderr
    if isinstance(suite, list):
        return done.returncode != 0, sorted(set(re.findall(r"^test (\S+) \.\.\. FAILED", text, re.M)))
    parts = re.split(r"TEST CASE:\s+", text)[1:]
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
