#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for updating only the terrain tiles an edit changed.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/update-changed-terrain-tiles/evidence/mutate.py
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
STACK = "src/terrain/src/stack.cpp"
REGION = "src/terrain/src/region.cpp"
BACKEND = "src/editor_backend/src/terrain_service.cpp"
FRAME = "samples/05b-editor-window/runtime/authored_frame.cpp"
EVALUATION = "editor/crates/cy-editor-services/src/terrain_evaluation.rs"
ENGINE = "editor/crates/cy-editor-services/src/terrain_engine.rs"
PANEL = "editor/crates/cy-editor-shell/src/panels/terrain.rs"

TERRAIN = "cy_test_integration_terrain_authoring"
SERVICE = "cy_test_integration_editor_backend_terrain"
VIEWPORT = "cy_test_smoke_editor_authored_frame_vulkan"
LAYERS = "cy_test_smoke_editor_terrain_layers"
SERVICES = ["-p", "cy-editor-services", "--lib", "terrain_e"]
SHELL = ["-p", "cy-editor-shell", "--lib", "panels::terrain"]

# A suite that hangs under a mutation has failed: on the unmutated code each takes seconds.
TIMEOUT = 300

# Not here: leaving the halo's width out of the key. Every halo is wide enough for the passes that
# read it, so two widths give a tile the same bytes and no test could tell. It is in the key as a
# precaution.
MUTATIONS = [
    ("a tile does not see a change in its halo", STACK,
     "    const Expected<Reaching, Error> found = reaching(allocator, read_area(coord, pad));\n"
     "    if (!found) {\n        return make_unexpected(found.error());\n    }\n    u64 key",
     "    const Expected<Reaching, Error> found = reaching(allocator, tile_bounds(layout_, coord));\n"
     "    if (!found) {\n        return make_unexpected(found.error());\n    }\n    u64 key", TERRAIN),
    ("a brush ignores the dabs that only reach a tile by their radius", STACK,
     "area.expanded(static_cast<f64>(modifier.radius))", "area.expanded(0.0)", TERRAIN),
    ("noise keyed by its place in the stack does not notice moving", STACK,
     "(modifier.seed == 0) ? index : 0U", "(modifier.seed == 0) ? index * 0U : 0U", TERRAIN),
    ("a dab's pressure is not part of the key", STACK,
     "        key = hash_f32(key, at.pressure);\n", "", TERRAIN),
    ("the layer painted is not part of the key", STACK,
     "return hash_combine(key, modifier.layer);", "return key;", TERRAIN),
    ("a corridor's material is lost past its declared radius", STACK,
     "std::max(static_cast<f64>(modifier.radius), half_width)", "std::max(static_cast<f64>(modifier.radius), half_width * 0.0)", TERRAIN),
    ("a filled hole keeps the triangles it had", REGION,
     "if (std::ranges::all_of(remade, same)) {", "if (std::ranges::all_of(remade, same) || snapshot.revision != 0) {", TERRAIN),
    ("the tiles after a changed one keep their old first triangle", REGION,
     "        tile.first_index = indices;\n",
     "        tile.first_index = (out.revision > 1) ? tile.first_index : indices;\n", TERRAIN),
    ("every tile is evaluated every time", REGION,
     "if (was.revision != 0 && was.key == key.value()) {",
     "if (was.revision > snapshot.revision && was.key == key.value()) {", TERRAIN),
    ("a caller that missed a reply is sent the last change only", BACKEND,
     "        if (snapshot.tiles[slot].revision <= held) {",
     "        if (snapshot.tiles[slot].revision < snapshot.revision) {", SERVICE),
    ("a generation from another session is believed", BACKEND,
     "held == 0 || held >= snapshot.revision ||", "held == 0 ||", SERVICE),
    ("a flatten keeps the height it first levelled to", BACKEND,
     "if (held.key == ground.key && held.i", "if (held.i", SERVICE),
    ("the viewport keeps the old triangles when a hole moves", FRAME,
     "if (snapshot.index_revision > terrain_generation_) {",
     "if (snapshot.index_revision > terrain_generation_ && mesh.index_count == 0) {", VIEWPORT),
    ("the viewport keeps the old normals", FRAME,
     "            normals[vertex] = packed_normal(mesh.data, vertex);\n",
     "            (void)normals;\n", VIEWPORT),
    ("the viewport keeps the old bounds", FRAME,
     "Vec3{opposite.x, high, opposite.z}", "Vec3{opposite.x, mesh.bounds.max.y, opposite.z}", VIEWPORT),
    ("the viewport keeps the old paint", FRAME,
     "if (snapshot.texel_revision > terrain_generation_ || !terrain_ground_->covers(metres)) {",
     "if (!terrain_ground_->covers(metres)) {", LAYERS),
    ("a painted tile does not say its texels changed", REGION,
     "if (repainted || tile.revision == 0) {", "if ((repainted && false) || tile.revision == 0) {", TERRAIN),
    ("raising the ground sends its layer map again", REGION,
     "if (repainted || tile.revision == 0) {", "if (repainted || true) {", TERRAIN),
    ("a change to some other generation is applied", EVALUATION,
     "let same = base == self.generation\n            &&", "let same = base <= u64::MAX\n            &&",
     SERVICES),
    ("a changed tile lands a row out", EVALUATION,
     "let start = (z + row) * edge + x;", "let start = (z + row) * edge + x / 2;", SERVICES),
    ("a refused reply leaves its generation to be changed", ENGINE,
     "        self.held_generation = None;\n        let revision", "        let revision", SERVICES),
    ("a new session is asked to change the last one's evaluation", ENGINE,
     "            self.held_generation = None;\n            self.supplying = None;",
     "            self.supplying = None;", SERVICES),
    ("the panel leaves the line before a changed tile as it was", PANEL,
     "[x.saturating_sub(1), z.saturating_sub(1)]", "[x, z]", SHELL),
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
    if isinstance(suite, str):
        code, text = run(["cmake", "--build", "build/dev", "-j", "7", "--target", suite])
        if code:
            return "BUILD FAILED\n" + text[-800:]
        arguments = ["-tc=*terrain*"] if suite == VIEWPORT else []
        code, text = run([f"build/dev/{suite}", *arguments])
        return sorted(set(re.findall(r"TEST CASE: +(.*)\n", text))) or [text[-200:]] if code else []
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
