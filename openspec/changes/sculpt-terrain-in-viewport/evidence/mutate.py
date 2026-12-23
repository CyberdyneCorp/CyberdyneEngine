#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the viewport's terrain brush.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/sculpt-terrain-in-viewport/evidence/mutate.py
Needs a configured `build/dev`. CARGO_TARGET_DIR is honoured.
"""
import os
import pathlib
import re
import signal
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SERVICES = "editor/crates/cy-editor-services/src/"
SHELL = "editor/crates/cy-editor-shell/src/"
SURFACE = SERVICES + "terrain_surface.rs"
BRUSH = SHELL + "panels/terrain_viewport.rs"
INPUT = SHELL + "viewport_input.rs"
INTERACTION = "editor/crates/cy-editor-viewport/src/interaction.rs"
BACKEND = "src/editor_backend/src/terrain_service.cpp"

RAY = ["-p", "cy-editor-services", "--lib", "terrain_surface"]
GESTURE = ["-p", "cy-editor-viewport", "--lib", "interaction"]
WINDOW = ["-p", "cy-editor-shell", "--test", "the_terrain_is_sculpted_in_the_viewport"]
GLYPHS = ["-p", "cy-editor-shell", "--test", "every_glyph_is_drawn"]
ENGINE = None

# A suite that hangs under a mutation has failed: on the unmutated code each takes seconds.
TIMEOUT = 120

MUTATIONS = [
    ("the ray meets a flat plane, not the ground", SURFACE,
     "f64::from(self.evaluation.height(x, z)),", "f64::from(self.evaluation.height(x, z)) * 0.0,", RAY),
    ("a hole is solid", SURFACE, "if holes == Holes::Open &&", "if holes == Holes::Filled &&", RAY),
    ("a ray straight down never ends its walk", SURFACE,
     " || walk[axis].next.is_infinite()", "", RAY),
    ("ground behind a hill counts as seen", SURFACE,
     ".is_none_or(|hit| hit.distance >= distance - slack)", ".is_none_or(|_| slack > 0.0)", RAY),
    ("the brush takes a modified press", INTERACTION,
     "self.brush_armed && modifiers == Modifiers::NONE", "self.brush_armed", GESTURE),
    ("the brush never gets the press", INTERACTION,
     "button == Button::Left && self.brush_armed", "button == Button::Right && self.brush_armed", GESTURE),
    ("a hole breaks the stroke that crosses it", BRUSH,
     "aimed(panels.editor, x, y, Holes::Filled)", "aimed(panels.editor, x, y, Holes::Open)", WINDOW),
    ("a finished stroke is not recorded", BRUSH,
     "if let Ok(drawn) = panels.specialised.painting_mut().finish() {",
     "if let Ok(drawn) = panels.specialised.painting_mut().finish() && false {", WINDOW),
    ("the engine is not shown the stroke", BRUSH,
     "panels.editor.terrain.draw(live);", "drop(live);", WINDOW),
    ("losing the window leaves the drag open", INPUT,
     "events.push(Event::PressLost);", "", WINDOW),
    ("a press goes through a floating control", INPUT,
     "&& !covered(ui, response, rect)", "", WINDOW),
    ("the stack buttons use an arrow the fonts lack", SHELL + "panels/terrain.rs",
     'egui::Button::new("⬆")', 'egui::Button::new("↑")', GLYPHS),
    ("a stroke in progress is recorded and marks stale", BACKEND,
     "if (decoded.in_progress) {", "if (decoded.in_progress && index > 1000) {", ENGINE),
]


def run(command):
    child = subprocess.Popen(command, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             text=True, start_new_session=True)
    try:
        text, _ = child.communicate(timeout=TIMEOUT)
    except subprocess.TimeoutExpired:
        # The whole session: a test binary outlives the cargo that started it.
        os.killpg(child.pid, signal.SIGKILL)
        child.wait()
        return 1, "did not finish"
    return child.returncode, text


def noticed(suite):
    if suite is None:
        target = "cy_test_integration_editor_backend_terrain"
        code, text = run(["cmake", "--build", "build/dev", "-j", "6", "--target", target])
        if code:
            return "BUILD FAILED\n" + text[-800:]
        code, text = run([f"build/dev/{target}"])
        return sorted(set(re.findall(r"TEST CASE: +(.*)\n\s*\S+ ERROR", text))) if code else []
    code, text = run(["cargo", "test", "--manifest-path", "editor/Cargo.toml", *suite])
    if "could not compile" in text:
        return "BUILD FAILED\n" + text[-800:]
    if text == "did not finish":
        return [f"the suite did not finish within {TIMEOUT} s"]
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
