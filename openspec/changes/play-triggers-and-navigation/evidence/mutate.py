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
AUTHOR = "samples/05b-editor-window/runtime/nav_author.cpp"
QUERY = "src/navigation/src/query.cpp"
BUILD = "src/navigation/src/build.cpp"
PILLARS = "src/navigation/src/pillars.h"
COOK = "samples/17-authored-world/world_navigation.cpp"

TRIGGERS = "cy_test_integration_physics_triggers"
PLAYED = "cy_test_integration_authored_play"
WALKED = "cy_test_integration_play_navigation"
EDITED = "cy_test_integration_editor_window_navigation"
QUERIES = "cy_test_unit_navigation"
ADAPTED = "cy_test_integration_game_backend_navigation"
COOKED = "cy_test_integration_authored_world"
BAKED = "cy_test_integration_navigation_bake"
SCULPTED = "cy_test_integration_editor_backend_terrain"
GROVE = "cy_test_integration_authored_trunks"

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
     "if (!overlaps_including(out.surfaces.span(), bounds)) {\n        return ok();\n    }\n    return append_triangles(\n        surface",
     "if (out.surfaces.size() < 1000) {\n        return ok();\n    }\n    return append_triangles(\n        surface", EDITED),
    ("the trunks are not in a bake", SOURCES,
     "if (ground.trunks != nullptr) {", "if (ground.trunks != nullptr && out.surfaces.size() > 1000) {", EDITED),
    ("a tree outside every surface is in a bake", SOURCES,
     "if (!overlaps_including(out.surfaces.span(), bounds)) {\n            continue;",
     "if (bounds.is_empty()) {\n            continue;", EDITED),
    ("a world is baked before its plants have grown", SOURCES,
     "ground.trunks == nullptr && game_backend::paints_plants(world)",
     "surface == nullptr && game_backend::paints_plants(world)", EDITED),
    ("an update after a tree rebuilds only its box", "samples/05b-editor-window/runtime/nav_runtime.cpp",
     "(foliage == nullptr ? 0 : foliage->painted().revision())", "u64{foliage == nullptr ? 0U : 1U}", EDITED),
    ("the engine's back end ignores the pillars", BUILD,
     "keep_off(field, geometry.pillars, params, bounds, report);", "keep_off(field, {}, params, bounds, report);", BAKED),
    ("Recast ignores the pillars", BUILD.replace("build.cpp", "build_recast.cpp"),
     "keep_off(*build.compact, geometry.pillars, params);", "keep_off(*build.compact, {}, params);", BAKED),
    ("a pillar overhead is in the way", PILLARS,
     "to = std::fmin(to, std::fmax(low / along.y, high / along.y));", "", BAKED),
    ("a pillar takes out its own cell and no more", PILLARS,
     "metres_(pillar.radius + params.agent_radius +", "metres_(pillar.radius + (0.0F * params.agent_radius) +", BAKED),
    ("a tile keeps a cell that does not divide it", "src/navigation/src/bake.cpp",
     "return settings.tile_size / std::ceil(asked);", "return settings.cell_size;", BAKED),
    ("tiles are joined within a centimetre of height", "src/navigation/src/navmesh.cpp",
     "std::fmax(climb, kEdgeEpsilon)", "std::fmin(climb, kEdgeEpsilon)", BAKED),
    ("tiles are joined across any drop", "src/navigation/src/navmesh.cpp",
     "std::fabs(a.y - b.y) <= std::fmax(climb, kEdgeEpsilon)", "climb >= 0.0F", BAKED),
    ("the pillars are not in the fingerprint", "src/navigation/src/tile_identity.cpp",
     "source_pillars(digest, source.geometry.pillars);", "source_pillars(digest, {});", BAKED),
    ("no pillars is a change of the fingerprint", "src/navigation/src/tile_identity.cpp",
     "if (pillars.empty()) {", "if (pillars.size() > 1000000) {", BAKED),
    ("an agent is led through the trees", "src/navigation/src/build.cpp",
     "keep_off(field, geometry.pillars, params, bounds, report);", "keep_off(field, {}, params, bounds, report);", GROVE),
    ("the cook forgets the trunks", COOK, "{&terrain, &foliage, &trunks}", "{&terrain, (void(foliage), nullptr), &trunks}",
     COOKED),
    ("a bake does not wait for the terrain", "samples/05b-editor-window/runtime/nav_runtime.cpp",
     '(code == "navigation.source.failed" && current_.kind == JobKind::Restore)', "false", EDITED),
    ("an update after a stroke rebuilds only its box", "src/editor_backend/src/navigation_service.cpp",
     "context.revision != revision ||", "", EDITED),
    ("a crate is ground", SOURCES,
     "|| is_moved_by_the_solver(authored, node)",
     "|| (false && is_moved_by_the_solver(authored, node))", EDITED),
    ("a bake is known by its computed points", "src/navigation/src/tile_identity.cpp",
     "if (source.authored != 0) {", "if (source.authored != 0 && false) {", BAKED),
    ("where a node's parent stands is no part of a bake", AUTHOR,
     "authored.u64_value(parent != nullptr ? parent->authored : 0);", "authored.u64_value(0);", EDITED),
    ("a record holds a computed place", AUTHOR,
     "digest_.u64_value(mesh.digest);",
     "digest_.u64_value(mesh.digest);\n    digest_.f64_value(placed(at, mesh.box).low[0]);", EDITED),
    ("a mesh out of reach is part of a bake", AUTHOR,
     "if (!within_reach(placed(at, mesh.box), false)) {", "if (row > 1000000) {", EDITED),
    ("trees out of reach are part of a bake", AUTHOR,
     "if (within_reach(round, true)) {", "if (within_reach(round, true) || radius > 0.0) {", EDITED),
    ("an imported mesh is known by what it cooked to", SOURCES,
     "if (record.empty()) {", "if (record.empty() || !record.empty()) {", EDITED),
    ("a changed import is not noticed", SOURCES, "        digest.text(record);\n", "", EDITED),
    ("a sculpted stroke is no part of a bake", "src/editor_backend/src/terrain_service.cpp",
     "        author_modifier(decoded, index, authored);\n",
     "        if (index > 1000000) {\n            author_modifier(decoded, index, authored);\n        }\n", SCULPTED),
    ("paint is part of the ground", "src/editor_backend/src/terrain_service.cpp",
     "if (!modifier.enabled || (brush && modifier.brush == BrushOp::Paint)) {",
     "if (!modifier.enabled) {", SCULPTED),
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
