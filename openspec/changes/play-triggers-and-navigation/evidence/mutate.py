#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for triggers and navigation in a played world.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/play-triggers-and-navigation/evidence/mutate.py
Needs a configured `build/dev`.
"""
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
JOLT = "src/backends/physics-jolt/src/jolt_server.cpp"
BRIDGE = "src/physics/src/"
PLAY = "src/game_backend/play/src/"
SESSION = "src/gameplay/play/src/session.cpp"
SOURCES = "samples/05b-editor-window/runtime/nav_sources.cpp"
QUERY = "src/navigation/src/query.cpp"
COOK = "samples/17-authored-world/world_navigation.cpp"

TRIGGERS = "cy_test_integration_physics_triggers"
PLAYED = "cy_test_integration_authored_play"
WALKED = "cy_test_integration_play_navigation"
EDITED = "cy_test_integration_editor_window_navigation"
QUERIES = "cy_test_unit_navigation"
ADAPTED = "cy_test_integration_game_backend_navigation"
COOKED = "cy_test_integration_authored_world"

MUTATIONS = [
    ("an overlap whose body is gone is not ended", JOLT,
     "    while (before < world.overlaps.size()) {\n        report(world.overlaps[before++], ContactPhase::Exit);\n    }\n",
     "", TRIGGERS),
    ("a static trigger stays a static sensor", JOLT,
     "record.watches = watches(description, record);", "record.watches = watches(description, record) && false;", TRIGGERS),
    ("the impulse threshold is asked of a trigger", JOLT,
     "if (!contact.trigger && threshold > 0.0f", "if (threshold > 0.0f", TRIGGERS),
    ("a changed filter leaves the contacts cached", JOLT,
     "interface.InvalidateContactCache(found->id);", "", PLAYED),
    ("two still triggers are told of each other", JOLT,
     "if (a->motion == MotionType::Static && b->motion == MotionType::Static) {",
     "if (a == nullptr && b == nullptr) {", TRIGGERS),
    ("a disabled node keeps its body", BRIDGE + "bridge.cpp",
     "if (still_authored && enabled) {", "if (still_authored || (still_authored && enabled)) {", TRIGGERS),
    ("stays are sent before ends", BRIDGE + "bridge_characters.cpp",
     "for (const bool staying : {false, true}) {", "for (const bool staying : {true, false}) {", TRIGGERS),
    ("an authored trigger is a solid collider", SESSION,
     "*component, kFieldTrigger),", "*component, kFieldHeight),", PLAYED),
    ("a trigger without a body gets none", SESSION,
     "return attach_body(node, entity, true);", "return attach_body(node, entity, false);", PLAYED),
    ("a destroyed character's capsule stays", PLAY + "play_presence.cpp",
     "(void)characters.destroy(entity);", "", PLAYED),
    ("a disabled character's capsule stays", PLAY + "play_presence.cpp",
     "characters.set_present(entity, present)", "characters.set_present(entity, true)", PLAYED),
    ("a placed node leaves its body behind", PLAY + "play_presence.cpp",
     "if (placed == known.placed) {", "if (true || placed == known.placed) {", PLAYED),
    ("only a node with a body is followed", PLAY + "play_presence.cpp",
     "if (placed == known.placed) {", "if (placed == known.placed || known.body.is_null()) {", PLAYED),
    ("the agents are never moved", PLAY + "authored_play.cpp",
     "running_->navigation.update(dt)", "Status(ok())", WALKED),
    ("the obstacles are not placed", PLAY + "play_navigation.cpp",
     "ready ? place_obstacles(authored, record.world, *allocator_, level->mesh) : ready",
     "!ready ? place_obstacles(authored, record.world, *allocator_, level->mesh) : ready", WALKED),
    ("the area costs are not given", PLAY + "play_navigation.cpp",
     "ready ? worlds_.set_costs(record.world, nav::area_costs(areas.span())) : ready", "ready", WALKED),
    ("world 0 is no world of the author's", PLAY + "play_navigation.cpp",
     "config.default_world = first;", "config.default_world = 0;", WALKED),
    ("a bare node keeps its height", PLAY + "play_navigation.cpp",
     "to.y += height_under(node, to, from.y) - height_under(node, from, from.y);", "", WALKED),
    ("a step searches for every path asked for", PLAY + "play_navigation.cpp",
     "queue.set_update_budget(kSearchPerStep);", "queue.set_update_budget(0);", WALKED),
    ("an update searches past its budget", QUERY,
     "last_charge_ >= update_budget_", "last_charge_ > update_budget_ + kSearchCharge", QUERIES),
    ("an update may search for nothing", QUERY,
     "last_charge_ >= update_budget_", "last_charge_ + kSearchCharge >= update_budget_", QUERIES),
    ("an order while waiting loses its turn", "src/game_backend/src/navigation_backend.cpp",
     "queue->replace(waiting,", "queue->replace(navigation::kInvalidQuery,", ADAPTED),
    ("the terrain is not in a bake", SOURCES,
     ": append_terrain(authored, node, *ground, out);",
     ": true ? ok() : append_terrain(authored, node, *ground, out);", EDITED),
    ("a bake does not wait for the terrain", "samples/05b-editor-window/runtime/nav_runtime.cpp",
     '(code == "navigation.source.failed" && current_.kind == JobKind::Restore)', "false", EDITED),
    ("an update after a stroke rebuilds only its box", "src/editor_backend/src/navigation_service.cpp",
     "context.revision != revision ||", "", EDITED),
    ("a crate is ground", SOURCES,
     "|| is_moved_by_the_solver(authored, node)",
     "|| (false && is_moved_by_the_solver(authored, node))", EDITED),
    ("a stale mesh is packaged", COOK,
     "!=\n            record.source_fingerprint", "== 0 && 0 !=\n            record.source_fingerprint", COOKED),
]


def run(command):
    child = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    return child.returncode, child.stdout + child.stderr


def failing_cases(text):
    """The cases with an error under them; one that only prints a message has a header too."""
    blocks = text.split("TEST CASE:")[1:]
    return {block.splitlines()[0].strip() for block in blocks if "ERROR:" in block}


def noticed(suite):
    code, text = run(["cmake", "--build", "build/dev", "-j", "4", "--target", suite])
    if code:
        return "BUILD FAILED\n" + text[-800:]
    code, text = run([str(next((ROOT / "build/dev").rglob(suite)))])
    return sorted(failing_cases(text)) if code else []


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
