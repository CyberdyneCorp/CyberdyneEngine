#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the navigation and physics requirement sweep.

Every `test:` entry the sweep keeps for `navigation` and `physics` in
tools/roadmap/requirements-coverage.toml names ONE case. A mapping is not done when it is written; it
is done when the behaviour the requirement names has been deleted and that case went red. Each
mutation below deletes or inverts one behaviour (replacing one exact snippet, which must occur once,
and keeping the file compiling under -Werror), rebuilds the one test target in `build/dev`, runs the
NAMED case alone, restores the file and verifies its md5. A mutation whose case still passes is
written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt beside this file.

Run from anywhere, after `just build-engine --profile dev` (or after building the targets named
below): python3 openspec/changes/sweep-navigation-physics/evidence/mutate.py [name...]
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
TIMEOUT_S = 300

NAV = "src/navigation/src"
NAV_H = "src/navigation/include/cy/navigation"
PHYS = "src/servers/physics/src"
JOLT = "src/backends/physics-jolt/src"

NAV_UNIT = "cy_test_unit_navigation"
NAV_BUILD = "cy_test_integration_navigation_build"
NAV_CROWD = "cy_test_integration_navigation_crowd"
NAV_FIELDS = "cy_test_integration_navigation_fields"
PHYS_UNIT = "cy_test_unit_physics_server"
PHYS_BEHAVIOUR = "cy_test_integration_physics_behaviour"
PHYS_JOLT = "cy_test_integration_physics_jolt"
PHYS_BRIDGE = "cy_test_integration_physics_bridge"
PHYS_RAGDOLL = "cy_test_integration_physics_ragdoll"
PHYS_BUOYANCY = "cy_test_integration_physics_buoyancy"

# (name, requirement, file, before, after, target, case)
MUTATIONS = [
    # --- navigation ------------------------------------------------------------------------------
    ("n01_no_erosion", "Navigation mesh", f"{NAV}/build.cpp",
     "if (field.walkable[cell] != 0 && field.distance[cell] < radius_in_cells) {",
     "if (field.walkable[cell] != 0 && field.distance[cell] < radius_in_cells && false) {",
     NAV_BUILD, "the agent radius erodes the walkable surface away from a hole, on either back end"),
    ("n02_obstacle_marks_nothing", "Runtime mesh updates (obstacle half)", f"{NAV}/navmesh.cpp",
     "                tile->obstacle_area[poly_index] = entry.shape.area;",
     "                tile->obstacle_area[poly_index] = static_cast<u8>(kAreaCount);",
     NAV_UNIT, "an obstacle marks a footprint without a rebuild"),
    ("n03_volume_cannot_climb", "Navigation volumes", f"{NAV}/volume.cpp",
     "{0, 0, 1},  {0, 1, 0},  {1, 0, 0}};", "{0, 0, 1},  {0, 0, 1},  {1, 0, 0}};",
     NAV_UNIT, "a flying path climbs over a blocked canyon cell"),
    ("n04_unresident_region_called_complete", "Navigation streaming (abstract half)",
     f"{NAV}/hierarchy.cpp",
     "            path.complete = false;\n            path.first_unresident = static_cast<u32>(index);",
     "            path.complete = true;\n            path.first_unresident = static_cast<u32>(index);",
     NAV_UNIT, "a path into unloaded content is abstract now and refined when it arrives"),
    ("n05_area_cost_ignored", "Pathfinding", f"{NAV}/query.cpp",
     "const f32 multiplier = filter.costs.of(area) * target->cost;",
     "const f32 multiplier = target->cost;",
     NAV_UNIT, "an area mask excludes a type entirely and a cost multiplier only prefers against it"),
    ("n06_area_mask_ignored", "Pathfinding", f"{NAV}/query.cpp",
     "        if ((area_bit(area) & filter.areas) == 0) {",
     "        if ((area_bit(area) & filter.areas) == 0 && false) {",
     NAV_UNIT, "an area mask excludes a type entirely and a cost multiplier only prefers against it"),
    ("n07_one_region_per_polygon", "Hierarchical pathfinding", f"{NAV}/hierarchy.cpp",
     "            if (!neighbour.valid() || neighbour.tile() != slot ||",
     "            if (true || !neighbour.valid() || neighbour.tile() != slot ||",
     NAV_UNIT, "a cross-map plan runs over the region graph rather than the polygon graph"),
    # The funnel replaced by the path it exists to avoid: every portal's midpoint, unpulled. (A
    # mutation inside the funnel's own loop makes it restart from the same portal for ever.)
    ("n08_portal_midpoints_instead_of_the_funnel", "Path smoothing", f"{NAV}/query.cpp",
     "    for (usize index = 1; index < left_side.size(); ++index) {\n"
     "        const Vec3 candidate_left = left_side[index];",
     "    for (usize index = 1; index + 1 < left_side.size(); ++index) {\n"
     "        PathPoint midpoint;\n"
     "        midpoint.position = (left_side[index] + right_side[index]) * 0.5f;\n"
     "        midpoint.poly = owner[index];\n"
     "        if (Status pushed = out.push_back(midpoint); !pushed) {\n"
     "            return pushed;\n"
     "        }\n"
     "    }\n"
     "    for (usize index = left_side.size(); index < left_side.size(); ++index) {\n"
     "        const Vec3 candidate_left = left_side[index];",
     NAV_UNIT, "A* crosses a tile boundary and the funnel pulls the path straight"),
    ("n09_field_followers_query", "Flow fields", f"{NAV}/components.cpp",
     "    // A field follower issues no query at all; that is the whole saving of the tier.\n"
     "    if (agent.status == NavPathStatus::Computing || agent.status == NavPathStatus::Following ||\n"
     "        agent.follows_field) {",
     "    // A field follower issues no query at all; that is the whole saving of the tier.\n"
     "    if (agent.status == NavPathStatus::Computing || agent.status == NavPathStatus::Following ||\n"
     "        false) {",
     NAV_FIELDS, "twenty thousand agents ordered to one destination are guided by one field"),
    ("n10_shared_field_not_counted", "Flow fields", f"{NAV}/flow_field.cpp",
     "            entry->field.acquire();\n            return &entry->field;\n        }\n    }",
     "            return &entry->field;\n        }\n    }",
     NAV_FIELDS, "twenty thousand agents ordered to one destination are guided by one field"),
    ("n11_field_axes_swapped", "Flow fields", f"{NAV}/flow_field.cpp",
     "Vec2{static_cast<f32>(best_dx) / magnitude, static_cast<f32>(best_dz) / magnitude};",
     "Vec2{static_cast<f32>(best_dz) / magnitude, static_cast<f32>(best_dx) / magnitude};",
     NAV_FIELDS, "twenty thousand agents ordered to one destination are guided by one field"),
    ("n12_capability_not_gated", "Off-mesh links", f"{NAV}/query.cpp",
     "if ((link->requires_capabilities & filter.capabilities) != link->requires_capabilities) {",
     "if ((link->requires_capabilities & filter.capabilities) != link->requires_capabilities && false) {",
     NAV_UNIT, "a link an agent lacks the capability for is not expanded"),
    ("n13_no_avoidance", "Local avoidance (exempt: the parallel half)", f"{NAV_H}/crowd_solver_impl.h",
     "    if (rings == 0 || spokes == 0 || neighbours_.empty()) {",
     "    if (true || rings == 0 || spokes == 0 || neighbours_.empty()) {",
     NAV_CROWD, "two agents approaching head-on steer around each other and do not interpenetrate"),
    ("n14_corridor_never_stale", "Navigation components", f"{NAV}/components.cpp",
     "    const bool mesh_moved = agent.corridor_version != mesh.version();",
     "    const bool mesh_moved = agent.corridor_version != mesh.version() && false;",
     NAV_UNIT, "a following agent repaths when the mesh version it was built against moves on"),
    ("n15_world_id_ignored", "Multiple navigation worlds", f"{NAV}/components.cpp",
     "            if (agents[row].world != navigation_world ||\n"
     "                agents[row].representation != NavigationRepresentation::Surface) {",
     "            if ((agents[row].world != navigation_world && false) ||\n"
     "                agents[row].representation != NavigationRepresentation::Surface) {",
     NAV_UNIT, "overlapping navigation worlds route agents and obstacles only to their own mesh"),
    ("n16_tile_row_ignored", "2D navigation", f"{NAV}/navigation2d.cpp",
     "                                                static_cast<f32>(cell.y) * cell_size_};",
     "                                                0.0F * static_cast<f32>(cell.y)};",
     NAV_UNIT, "tilemap path detours around a blocked cell"),
    ("n17_adjacency_not_drawn", "Navigation debugging", f"{NAV}/debug.cpp",
     "        if (!adjacent.valid() || adjacent < ref) {",
     "        if (true || !adjacent.valid() || adjacent < ref) {",
     NAV_UNIT, "navigation debug exposes a disconnected gap behind a partial path"),
    # --- physics ---------------------------------------------------------------------------------
    ("p01_jolt_shape_cache_bypassed", "Jolt as the 3D backend", f"{JOLT}/jolt_server.cpp",
     "    if (const u32* existing = shape_cache_.find(key); existing != nullptr) {",
     "    if (const u32* existing = shape_cache_.find(key); existing != nullptr && false) {",
     PHYS_JOLT, "one thousand identical box colliders create one Jolt shape"),
    ("p02_jolt_dofs_unlocked", "2D physics", f"{JOLT}/jolt_server.cpp",
     "        settings.mAllowedDOFs = allowed_dofs(description.locked_axes);",
     "        settings.mAllowedDOFs = allowed_dofs(0);",
     PHYS_JOLT, "a 2D body cannot leave the plane, and Jolt is the one enforcing it"),
    ("p03_bridge_steps_in_frame", "Fixed-step integration", "src/physics/src/bridge.cpp",
     "    return schedule.add(ecs::Stage::Physics, desc);",
     "    return schedule.add(ecs::Stage::Frame, desc);",
     PHYS_BRIDGE, "the bridge steps in the Physics stage and in no other"),
    ("p04_one_way_filter", "Collision filtering",
     "src/servers/physics/include/cy/servers/physics/types.h",
     "    return (a.mask & b_bit) != 0U && (b.mask & a_bit) != 0U;",
     "    return (a.mask & b_bit) != 0U || (b.mask & a_bit) != 0U;",
     PHYS_UNIT, "a filter pair collides only when BOTH masks accept the other's layer"),
    ("p05_raycast_hits_self", "Queries", f"{JOLT}/jolt_server.cpp",
     "        if (filter_->ignores(BodyHandle::from_bits(body.GetUserData()))) {",
     "        if (filter_->ignores(BodyHandle::from_bits(body.GetUserData())) && false) {",
     PHYS_JOLT, "a raycast excludes its own body and reports the surface it hit"),
    ("p06_platform_not_carried", "Character controller", f"{PHYS}/character.cpp",
     "        state_.platform_velocity = moved / delta;",
     "        state_.platform_velocity = moved * 0.0f;",
     PHYS_BEHAVIOUR, "a character on a moving platform is carried by it"),
    ("p07_leaving_carries_nothing", "Character controller", f"{PHYS}/character.cpp",
     "            inherit_platform_velocity(state_.platform_velocity);",
     "            inherit_platform_velocity(Vec3{});",
     PHYS_BEHAVIOUR, "leaving a moving platform applies the configured inherited-velocity policy"),
    ("p08_hinge_torque_uncapped", "Constraints", f"{JOLT}/jolt_constraints.cpp",
     "        target.SetTorqueLimit(source.max_force);",
     "        target.SetTorqueLimit(source.max_force * 0.0f + 1.0e6F);",
     PHYS_JOLT, "a Jolt hinge motor respects its torque cap and angular limit"),
    ("p09_ragdoll_motor_unpowered", "Soft bodies and additional simulation",
     "src/physics/ragdoll/src/ragdoll.cpp",
     "    motor.max_torque = bone.motor_torque;", "    motor.max_torque = 0.0f * bone.motor_torque;",
     PHYS_RAGDOLL, "powered ragdoll motor tracks animation after an impulse and hit weight recovers"),
    ("p10_hidden_state_in_the_integrator", "Determinism",
     "src/servers/physics/reference/src/reference_server.cpp",
     "            body.linear_velocity += acceleration * delta;",
     "            static u32 drift = 0;\n"
     "            body.linear_velocity += acceleration * (delta + (static_cast<f32>(drift++) * 1e-9f));",
     PHYS_BEHAVIOUR, "two runs of the same scene on the same binary produce identical state hashes"),
    ("p11_narrow_phase_unreported", "Physics debugging", f"{JOLT}/jolt_server.cpp",
     "    found->statistics.narrow_phase_ns = phases.narrow_phase_ns;",
     "    found->statistics.narrow_phase_ns = 0;",
     PHYS_JOLT, "a dense contact scene exposes narrow-phase cost in step diagnostics"),
    ("p12_bulk_creation_partial", "Heightfield and terrain collision",
     "src/servers/physics/reference/src/reference_server.cpp",
     "                for (usize undo = 0; undo < index; ++undo) {",
     "                for (usize undo = 0; undo < index && false; ++undo) {",
     PHYS_UNIT, "bulk creation is all or nothing"),
    ("p13_buoyancy_torque_dropped", "Buoyancy and water interaction",
     "src/physics/buoyancy/src/driver.cpp",
     "    if (Status torque = physics_.add_torque(body, result->torque); !torque) {",
     "    if (Status torque = physics_.add_torque(body, result->torque * 0.0f); !torque) {",
     PHYS_BUOYANCY, "a floating physics body pitches under multi-point authoritative swell"),
]


def md5(path):
    return hashlib.md5(path.read_bytes()).hexdigest()


def build(target, env):
    result = subprocess.run(["cmake", "--build", str(BUILD), "--target", target, "-j",
                             env.get("CY_JOBS", "4")], cwd=ROOT, capture_output=True, text=True,
                            env=env)
    return result.returncode == 0, result.stdout + result.stderr


def run_case(target, case):
    # doctest splits a filter on commas; a comma inside a case name is escaped.
    pattern = case.replace(",", "\\,")
    try:
        result = subprocess.run([str(BUILD / target), f"--test-case={pattern}"], cwd=ROOT,
                                capture_output=True, text=True, timeout=TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return 1, f"(timed out after {TIMEOUT_S} s — a hang, which ctest's timeout also fails)", []
    text = result.stdout + result.stderr
    summary = re.findall(r"^\[doctest\] test cases:.*$", text, re.MULTILINE)
    failed = re.findall(r"^\S+:\d+: (?:ERROR|FATAL ERROR): .*$", text, re.MULTILINE)
    return result.returncode, summary[-1] if summary else "(no summary)", failed


def run_one(env, mutation, out):
    name, requirement, relative, before, after, target, case = mutation
    path = ROOT / relative
    source = path.read_text(encoding="utf-8")
    if source.count(before) != 1:
        raise SystemExit(f"{name}: expected one occurrence of the snippet in {relative}, "
                         f"found {source.count(before)}")
    digest = md5(path)
    path.write_text(source.replace(before, after), encoding="utf-8")
    try:
        built, log = build(target, env)
        if built:
            code, summary, failed = run_case(target, case)
    finally:
        path.write_text(source, encoding="utf-8")
    restored = md5(path) == digest
    out.write(f"== {name}: {relative}\n   requirement: {requirement}\n   case: {case}\n")
    for line in before.splitlines():
        out.write(f"<  {line}\n")
    for line in after.splitlines():
        out.write(f">  {line}\n")
    if not built:
        out.write("DID NOT BUILD — not a kill\n")
        sys.stderr.write(log[-3000:])
        verdict = "SURVIVED"
    elif code == 0:
        out.write(f"SURVIVED  {summary}\n")
        verdict = "SURVIVED"
    else:
        out.write(f"KILLED    {summary}\n")
        for line in failed[:3]:
            out.write(f"          {line}\n")
        verdict = "KILLED"
    out.write(f"RESTORED md5 {'ok' if restored else 'MISMATCH'}\n\n")
    out.flush()
    if not restored:
        raise SystemExit(f"{name}: {relative} did not restore")
    return verdict


def main(argv):
    env = dict(os.environ)
    env.setdefault("CY_JOBS", "4")
    chosen = [m for m in MUTATIONS if not argv or m[0] in argv]
    survived = []
    with OUT.open("w", encoding="utf-8") as out:
        out.write("Mutations that turn the navigation and physics mapped cases red, Development\n"
                  "profile, Linux. Each was applied, its test target rebuilt, the named case run\n"
                  "alone, the file restored and md5-verified.\n\n")
        for mutation in chosen:
            if run_one(env, mutation, out) != "KILLED":
                survived.append(mutation[0])
            print(f"{mutation[0]}: done", flush=True)
        out.write(f"{len(chosen) - len(survived)} of {len(chosen)} killed\n")
    targets = sorted({m[5] for m in chosen})
    for target in targets:
        build(target, env)
    if survived:
        print("SURVIVED: " + ", ".join(survived))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
