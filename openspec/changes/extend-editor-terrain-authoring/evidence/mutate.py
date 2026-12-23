#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for terrain size, generators and heightmaps.

Each mutation replaces one exact snippet (which must occur once), rebuilds and runs the named tests,
records which failed, restores the file and verifies its md5. Rust mutations run `cargo test` through
the tree's job pool and target directory, as `just build-editor-check` does. C++ mutations rebuild the
named CTest suite's target in build/dev and run it. A mutation none of its tests notices is written
as SURVIVED and makes the driver exit non-zero. Output: falsification.txt beside this file.

Run: python3 openspec/changes/extend-editor-terrain-authoring/evidence/mutate.py [name-prefix ...]
Needs a configured `build/dev` (just build-engine). Honour the machine's job pool: check
`pgrep -f "[r]oadmap.py milestone"` first.
"""
import hashlib
import os
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
OUT = HERE / "falsification.txt"
BUILD = ROOT / "build/dev"
# A test that hangs under a mutation has not noticed it: it is recorded as SURVIVED.
TIMEOUT = 900

FORMS = "editor/crates/cy-editor-shell/src/panels/terrain_author.rs"
COMMANDS = "editor/crates/cy-editor-services/src/terrain.rs"
GENERATORS = "editor/crates/cy-editor-services/src/terrain_generators.rs"
HEIGHTMAP = "editor/crates/cy-editor-services/src/terrain_heightmap.rs"
ENGINE_VIEW = "editor/crates/cy-editor-services/src/terrain_engine.rs"
STACK = "src/terrain/src/stack.cpp"
GRID = "src/terrain/src/heightmap.cpp"
SERVICE = "src/editor_backend/src/terrain_service.cpp"

PANELS = ("rust", "cy-editor-shell", ["--test", "new_panels_are_accessible"])
SERVICES = ("rust", "cy-editor-services", ["--lib"])
MCP = ("rust", "cy-editor-mcp", ["--test", "a_session_over_the_wire"])
AUTHORING = ("cpp", "cy_test_integration_terrain_authoring", "integration.terrain_authoring")
BACKEND = ("cpp", "cy_test_integration_editor_backend_terrain",
           "integration.editor_backend_terrain")

# (name, file, before, after, suite, test filter for Rust). The f-mutations put back the engine
# faults this change fixes.
MUTATIONS = [
    ("f01_erosion_sweeps_in_place", STACK,
     "(row[i - 1] + row[i + 1] + above[i] +", "(grid.at(i - 1, j) + row[i + 1] + grid.at(i, j - 1) + (0.0F * above[i]) +",
     AUTHORING, None),
    ("f02_erosion_ignores_its_bounds", STACK,
     "return modifier_reach(modifier).contains(x, z) ? strength : 0.0F;",
     "return strength + (0.0F * static_cast<f32>(x + z));",
     AUTHORING, None),
    ("f03_halo_is_the_widest_modifier", STACK,
     "pad = std::min(pad + std::min(neighbourhood_passes(modifier), kTileQuads), kTileQuads);",
     "pad = std::max(pad, std::min(neighbourhood_passes(modifier), kTileQuads));",
     AUTHORING, None),
    ("f04_noise_key_forgets_its_place", STACK,
     "key = hash_combine(key, (modifier.seed == 0) ? index : 0U);", "",
     AUTHORING, None),
    ("f05_resize_clears_stale_navigation", SERVICE,
     "same_size ? mark_changes(current.span()) : mark_all()",
     "same_size ? mark_changes(current.span()) : (navigation_.clear_dirty(), ok())",
     BACKEND, None),
    ("c01_noise_ignores_its_seed", STACK,
     "    if (modifier.seed == 0) {\n", "    if (modifier.seed == 0 || index < 1000) {\n",
     AUTHORING, None),
    ("c02_heightmap_rows_and_columns_swapped", GRID,
     "const f64 x = std::clamp(u, 0.0, 1.0) * last;\n    const f64 z = std::clamp(v, 0.0, 1.0) * last;",
     "const f64 x = std::clamp(v, 0.0, 1.0) * last;\n    const f64 z = std::clamp(u, 0.0, 1.0) * last;",
     AUTHORING, None),
    ("c03_heightmap_need_not_be_square", GRID,
     "if (out.edge != rows) {", "if (out.edge != rows && rows == 0) {",
     AUTHORING, None),
    ("c04_road_ignores_its_stated_height", SERVICE,
     "if (!within(modifier.period, 0.1F, 1000.0F) || has_height > 1 ||",
     "has_height = 0;\n    if (!within(modifier.period, 0.1F, 1000.0F) || has_height > 1 ||",
     BACKEND, None),
    ("c05_unknown_heightmap_evaluated_without_it", SERVICE,
     'return refuse("terrain.evaluate: the session does not hold the heightmap the stack names");',
     "return ok();",
     BACKEND, None),
    ("r01_size_not_sent", ENGINE_VIEW,
     "writer.f32(stack.size.extent);", "writer.f32(128.0);",
     SERVICES, "terrain_generators"),
    ("r02_old_document_has_no_size", COMMANDS,
     "            extent: 128.0,\n            tiles: 2,\n", "            extent: 256.0,\n            tiles: 2,\n",
     SERVICES, "terrain_generators"),
    ("r03_noise_fields_swapped_on_the_wire", ENGINE_VIEW,
     "            writer.f32(numbers.amplitude);\n            writer.f32(numbers.size);\n            writer.u32(iterations);\n            1",
     "            writer.f32(numbers.size);\n            writer.f32(numbers.amplitude);\n            writer.u32(iterations);\n            1",
     SERVICES, "the_wire_records_are_the_ones_the_engine_reads"),
    ("r04_ranges_unchecked", GENERATORS,
     "    if within {\n", "    if within || true {\n",
     SERVICES, "a_value_the_engine_would_refuse"),
    ("r05_seed_left_at_zero", GENERATORS,
     "if seeded && numbers.seed == 0 {", "if false && seeded && numbers.seed == 0 {",
     SERVICES, "an_unchosen_seed_is_picked_once_and_kept"),
    ("r06_import_on_top_of_the_stack", HEIGHTMAP,
     "        0,\n        NewModifier {", "        modifiers.len() + 1,\n        NewModifier {",
     SERVICES, "terrain_heightmap"),
    ("r07_import_leaves_the_size", HEIGHTMAP,
     "        size.record(document, terrain)?;\n", "",
     SERVICES, "terrain_heightmap"),
    ("r08_changed_cooked_file_sent", ENGINE_VIEW,
     "if CookedHeightmap::read(&bytes)?.content != wanted.content {", "if false {",
     SERVICES, "a_missing_or_changed_cooked_file"),
    ("r09_stack_sent_before_its_heightmap", "editor/crates/cy-editor-services/src/editor.rs",
     "let wanted = ready.then(|| self.edited_terrain_request()).flatten();",
     "let wanted = self.edited_terrain_request().filter(|_| ready || true);",
     SERVICES, "a_missing_or_changed_cooked_file"),
    ("r10_new_connection_assumed_to_hold_the_grid", ENGINE_VIEW,
     "            self.held.clear();\n", "",
     SERVICES, "the_engine_is_given_the_grid_once"),
    ("r11_refused_grid_sent_every_frame", ENGINE_VIEW,
     "                self.unsupplied = supplied;\n", "                let _ = supplied;\n",
     SERVICES, "a_grid_the_engine_refuses"),
    ("r12_drag_sends_every_frame", FORMS,
     "let ended = response.drag_stopped() || response.lost_focus();", "let ended = true;",
     PANELS, "dragging_a_modifiers_parameter"),
    ("r13_placing_gesture_is_a_stroke", "editor/crates/cy-editor-shell/src/panels/terrain.rs",
     "Ok(stroke) if inputs.terrain_author.placing => {",
     "Ok(stroke) if inputs.terrain_author.placing && false => {",
     PANELS, "every_generator_is_added_from_the_panels_form"),
    ("r14_edit_is_not_recorded", GENERATORS,
     "for (field, value) in changes {", "for (field, value) in changes.into_iter().take(0) {",
     MCP, "terrain_size_and_generators"),
]


def md5(path):
    return hashlib.md5(path.read_bytes()).hexdigest()


def cargo_env():
    env = dict(os.environ)
    target = subprocess.run(["just", "_editor-target-dir"], cwd=ROOT, capture_output=True,
                            text=True, check=True).stdout.strip()
    env["CARGO_TARGET_DIR"] = target
    pool = subprocess.run(["just", "_cargo-pool"], cwd=ROOT, capture_output=True, text=True,
                          check=True).stdout
    for name, value in re.findall(r"(\w+)='?([^'\s]*)'?", pool.replace("export ", "")):
        env[name] = value
    return env


def run_rust(env, crate, target, pattern):
    jobs = env.get("CY_JOBS", "4")
    command = ["cargo", "test", "--manifest-path", str(ROOT / "editor/Cargo.toml"), "--jobs", jobs,
               "-p", crate, *target, pattern]
    try:
        result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, env=env,
                                timeout=TIMEOUT)
    except subprocess.TimeoutExpired:
        return 0, [], f"TIMED OUT after {TIMEOUT} s", True, ""
    text = result.stdout + result.stderr
    failed = sorted(set(re.findall(r"^test (\S+) \.\.\. FAILED$", text, re.MULTILINE)))
    summary = re.findall(r"^test result: .*$", text, re.MULTILINE)
    compiled = "could not compile" not in text
    return result.returncode, failed, summary[-1] if summary else "", compiled, text


def run_cpp(env, target, suite):
    jobs = env.get("CY_JOBS", "4")
    built = subprocess.run(["cmake", "--build", str(BUILD), "--parallel", jobs, "--target", target],
                           cwd=ROOT, capture_output=True, text=True)
    if built.returncode != 0:
        return built.returncode, [], "", False, built.stdout + built.stderr
    command = ["ctest", "--test-dir", str(BUILD), "-R", f"^{re.escape(suite)}$",
               "--output-on-failure"]
    try:
        result = subprocess.run(command, cwd=BUILD, capture_output=True, text=True,
                                timeout=TIMEOUT)
    except subprocess.TimeoutExpired:
        return 0, [], f"TIMED OUT after {TIMEOUT} s", True, ""
    text = result.stdout + result.stderr
    # doctest names a case that only printed a message too; only one with an ERROR failed.
    blocks = re.split(r"^TEST CASE:\s+", text, flags=re.MULTILINE)[1:]
    failed = sorted({block.splitlines()[0] for block in blocks if "ERROR:" in block})
    if result.returncode != 0 and not failed:
        failed = [suite]
    summary = re.findall(r"^\[doctest\] test cases:.*$", text, re.MULTILINE)
    return result.returncode, failed, summary[-1] if summary else "", True, text


def main(prefixes):
    env = cargo_env()
    chosen = [m for m in MUTATIONS if not prefixes or m[0].startswith(tuple(prefixes))]
    lines = [
        "Mutations that turn the terrain authoring tests red. Rust in the development",
        "profile, C++ in build/dev. Each mutation was applied, its tests rebuilt and run, the file",
        "restored and md5-verified. Listed under each: the tests or test cases that failed.",
        "",
    ]
    survived = []
    for name, relative, before, after, suite, pattern in chosen:
        path = ROOT / relative
        source = path.read_text(encoding="utf-8")
        if source.count(before) != 1:
            raise SystemExit(f"{name}: expected one occurrence of the snippet in {relative}, "
                             f"found {source.count(before)}")
        digest = md5(path)
        path.write_text(source.replace(before, after), encoding="utf-8")
        try:
            if suite[0] == "rust":
                code, failed, summary, compiled, text = run_rust(env, suite[1], suite[2], pattern)
            else:
                code, failed, summary, compiled, text = run_cpp(env, *suite[1:])
        finally:
            path.write_text(source, encoding="utf-8")
        restored = md5(path) == digest
        lines.append(f"== {name}: {relative}")
        for line in before.splitlines():
            lines.append(f"<   {line.strip()}")
        for line in after.splitlines():
            lines.append(f">   {line.strip()}")
        if not compiled:
            lines.append("DID NOT COMPILE")
            sys.stderr.write(text[-4000:])
            survived.append(name)
        elif code == 0 or not failed:
            lines.append(f"SURVIVED  {summary}")
            survived.append(name)
        else:
            for test in failed:
                lines.append(f"FAILED  {test}")
            if summary:
                lines.append(summary)
        lines.append("RESTORED md5 ok" if restored else "RESTORE FAILED")
        lines.append("")
        print(f"{name}: {'survived' if name in survived else 'killed'}", flush=True)
        if not restored:
            raise SystemExit(f"{name}: {relative} was not restored")
    lines.append(f"{len(chosen) - len(survived)} of {len(chosen)} mutations killed.")
    OUT.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return 1 if survived else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
