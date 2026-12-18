#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for closing `input-and-actions`, `camera-system` and `physics` at M11.e.

Each `test:` entry this change adds to tools/roadmap/requirements-coverage.toml names ONE case, and
each mutation below deletes or inverts the behaviour that case's requirement names (replacing one
exact snippet, which must occur once), rebuilds the case's test target in `build/dev`, runs the
NAMED case alone, restores the file and verifies its md5. A mutation whose case still passes is
written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt beside this file.

Run after building the targets named below:
    python3 openspec/changes/close-m11e-input-camera-physics/evidence/mutate.py [name...]
Targets are paths under build/dev, because some suites build into a subdirectory.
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

SDL3_INPUT = "cy_test_integration_sdl3_input"
PLAY_TEXT = "samples/play/cy_test_integration_play_host_without_vulkan"
INPUT_UNIT = "cy_test_unit_input_actions"
INPUT_SCALE = "cy_test_integration_input_scale"
IMPORT_INPUT = "cy_test_integration_import_input"
CAMERA_UNIT = "cy_test_unit_camera_system"
CAMERA_INPUT = "tests/integration/cy_test_integration_camera_input"
CAMERA_SCALE = "tests/integration/cy_test_integration_camera_scale"
CAMERA_REPLAY = "tests/integration/cy_test_integration_camera_replay"
NET_SESSION = "src/networking/cy_test_integration_networking_session"
PHYSICS_BRIDGE = "cy_test_integration_physics_bridge"
COLLISIONS = "cy_test_integration_game_backend_collisions"

CAMERA = "src/servers/camera/src"

# (name, requirement, file, before, after, target, case)
MUTATIONS = [
    # --- input-and-actions -----------------------------------------------------------------------
    ("i01_text_input_ignored", "Text entry is separate",
     "platform/desktop-sdl3/src/sdl3_input_source.cpp",
     "            forward_text(event.text.text, false, timestamp);",
     "            (void)event.text.text;",
     SDL3_INPUT, "sdl3 input: a composed string arrives as one text event, never from the keys"),
    ("i02_text_never_reaches_the_toolkit", "Text entry is separate", "samples/play/hosted_game.h",
     "        (void)ui_->type(host_->input().text());",
     "        (void)ui_;",
     PLAY_TEXT, "play host: typed and composed text reaches the focused field, and keys do not"),
    ("i03_text_cut_mid_code_point", "Text entry is separate", "src/servers/input/src/frame.cpp",
     "    while (cut > 0 && (static_cast<u8>(utf8[cut]) & 0xC0U) == 0x80U) {",
     "    while (false && cut > 0 && (static_cast<u8>(utf8[cut]) & 0xC0U) == 0x80U) {",
     INPUT_UNIT, "input: composed text is cut only at code point boundaries"),
    ("i04_stable_id_from_declaration_order", "Input assets and cooking",
     "tools/import/src/input_map.cpp",
     "    action.stable_id = input::ActionStableId{id};",
     "    action.stable_id = input::ActionStableId{static_cast<u32>(state.action_names.size() + 1)};",
     IMPORT_INPUT, "input map: a renamed action keeps its identity, and a saved rebinding still applies"),
    ("i05_idle_bindings_evaluated_every_tick", "Input performance",
     "src/servers/input/src/user.cpp",
     "        if (!force_full_pass_ && runtime.phase == TriggerPhase::Idle && runtime.actuation == 0.0F &&",
     "        if (false && runtime.phase == TriggerPhase::Idle && runtime.actuation == 0.0F &&",
     INPUT_SCALE, "input scale: a tick in which nothing changed evaluates nothing"),
    # --- camera-system ---------------------------------------------------------------------------
    ("c01_reduce_motion_leaves_acceleration", "Camera settings and accessibility",
     f"{CAMERA}/server.cpp",
     "    input.smoothing_scale = smoothing_scale_for(settings_);",
     "    input.smoothing_scale = 1.0F;",
     CAMERA_UNIT, "camera settings: motion reduction moves shake, head motion and acceleration at once"),
    ("c02_reduce_motion_leaves_head_motion", "Camera settings and accessibility",
     f"{CAMERA}/first_person.cpp",
     "math::clamp(settings_.motion_scale, 0.0F, 1.0F) * player_motion_scale_;",
     "math::clamp(settings_.motion_scale, 0.0F, 1.0F);",
     CAMERA_UNIT, "camera settings: motion reduction moves shake, head motion and acceleration at once"),
    ("c03_auto_centre_ignored", "Camera settings and accessibility", f"{CAMERA}/server.cpp",
     "    input.auto_centre = settings_.auto_centre;",
     "    input.auto_centre = false;",
     CAMERA_UNIT, "camera settings: auto-centre brings an orbit back behind its target"),
    ("c04_camera_applies_sensitivity_again", "Camera settings and accessibility",
     f"{CAMERA}/server.cpp",
     "    input.intent = rig.intent;",
     "    input.intent = rig.intent;\n"
     "    input.intent.look = input.intent.look * settings_.look_sensitivity;",
     CAMERA_INPUT, "camera input: look sensitivity applies once, in the input pipeline"),
    ("c05_directed_playback_ignored", "Networking and replay", "src/replay/src/playback.cpp",
     "        if (track->sample_at(tick, out)) {\n            return true;",
     "        if (track->sample_at(tick, out)) {\n            return false;",
     CAMERA_REPLAY, "camera replay: the camera is rebuilt from recorded state and mode events alone, "
                    "and an authored track directs it"),
    # --- physics ---------------------------------------------------------------------------------
    ("ph01_characters_never_moved", "Physics components", "src/physics/src/bridge.cpp",
     "    move_characters(clock.delta_seconds());\n",
     "",
     PHYSICS_BRIDGE, "physics bridge: a CharacterBody entity walks up a step from its CharacterMotion"),
    ("ph02_placement_not_published", "Physics components", "src/physics/src/bridge_characters.cpp",
     "        write_placement(character.entity, state.transform);",
     "        (void)state.transform;",
     PHYSICS_BRIDGE, "physics bridge: a CharacterBody entity walks up a step from its CharacterMotion"),
    ("ph03_motion_ignored", "Physics components", "src/physics/src/bridge_characters.cpp",
     "            input.desired_velocity = motion->desired_velocity;",
     "            (void)motion->desired_velocity;",
     PHYSICS_BRIDGE, "physics bridge: a CharacterBody entity walks up a step from its CharacterMotion"),
    ("ph04_contacts_not_sent", "Collision events", "src/physics/src/bridge_characters.cpp",
     "        if (channel->send(tick, event)) {",
     "        if (false && channel->send(tick, event)) {",
     COLLISIONS, "collision events: a system and a behaviour see one contact identically, in the same tick"),
    ("ph05_behaviours_read_another_tick", "Collision events",
     "src/game_backend/src/collision_dispatch.cpp",
     "                                                    dispatch->clock_->tick(), *dispatch->runtime_);",
     "                                                    dispatch->clock_->tick() + 1, *dispatch->runtime_);",
     COLLISIONS, "collision events: a system and a behaviour see one contact identically, in the same tick"),
    ("ph06_normal_not_flipped_for_a", "Collision events",
     "src/game_backend/src/collision_dispatch.cpp",
     "        const f32 sign = as_a ? -1.0f : 1.0f;",
     "        const f32 sign = 1.0f;",
     COLLISIONS, "collision events: a system and a behaviour see one contact identically, in the same tick"),
]

def md5(path):
    return hashlib.md5(path.read_bytes()).hexdigest()


def build(target, env):
    result = subprocess.run(["cmake", "--build", str(BUILD), "--target",
                             pathlib.PurePosixPath(target).name, "-j",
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
        out.write("Mutations that turn the input, camera and physics mapped cases red, Development\n"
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
