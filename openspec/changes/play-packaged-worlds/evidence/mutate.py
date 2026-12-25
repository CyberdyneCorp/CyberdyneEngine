#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for playable packaged worlds.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/play-packaged-worlds/evidence/mutate.py
Needs a built `build/dev`, `just build-editor` and Swift.
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
PLAY = "src/game_backend/play/src/"
RUNTIME = PLAY + "authored_play.cpp"
SAMPLE = "samples/17-authored-world/"

PLAYED = "cy_test_integration_authored_play"
ANIMATED = "cy_test_integration_editor_window_play_animation"
AUTHORED = ["-p", "cy-editor-services", "--test", "a_game_author_builds_a_level"]
END_TO_END = ("tools/ship/test_playable_world.py", "--build-dir", "build/dev", "--profile", "dev")
FAULTS = (*END_TO_END, "--faults")

MUTATIONS = [
    ("the ground is not where its node stands", RUNTIME,
     "placed.translation, session.entity_for(node->identity)",
     "Vec3{}, session.entity_for(node->identity)", PLAYED),
    ("the ground is not solid", RUNTIME,
     "if (what.ground != nullptr) {", "if (what.ground != nullptr && width_ == 1) {", PLAYED),
    ("Play starts before the terrain is built", RUNTIME,
     "what.ground == nullptr) {", "what.ground == nullptr && width_ == 1) {", PLAYED),
    ("the ground and Play's animation each start a job system",
     "samples/05b-editor-window/runtime/shared_workers.h", "    running = made;\n", "", ANIMATED),
    ("a node keeps the name of its ordinal", "src/gameplay/play/src/session.cpp",
     "if (name.empty() || name.find", "if (!name.empty() || name.find", PLAYED),
    ("the scene tree is not pumped", RUNTIME,
     "Status pumped = session.tree()->pump(); !pumped", "Status pumped = ok(); !pumped", PLAYED),
    ("contacts are not delivered", RUNTIME,
     "collisions_ += dispatch_collisions(*session.world(), session.bridge()->collision_channel(),\n"
     "                                       session.clock().tick(), *runtime_);", "", PLAYED),
    ("a character's node stays where it was authored", RUNTIME,
     "placed.translation = centre;", "(void)centre;", PLAYED),
    ("a refused export is skipped", RUNTIME,
     "refused_override_ = name;\n            return set;", "refused_override_ = name;", PLAYED),
    ("a refusal does not name the node", RUNTIME,
     '"the behaviour " + each.type + " on " + shown_name(world, *each.node)',
     '"the behaviour " + each.type + " on "', PLAYED),
    ("a refused start leaves the module running", RUNTIME,
     "problem_ = started.error().message;\n        }\n        stop();",
     "problem_ = started.error().message;\n        }", PLAYED),
    ("the camera is a behaviour's before it asks", PLAY + "play_camera.cpp",
     "return asked ? evaluated : nullptr;", "return asked || evaluated != nullptr ? evaluated : nullptr;", PLAYED),
    ("the camera stands at its target", PLAY + "play_camera.cpp",
     "intent.zoom_set = true;", "intent.zoom_set = false;", PLAYED),
    ("forward is backward", PLAY + "gameplay_input.cpp",
     "keys(ids[0], Key::A, Key::D, Key::S, Key::W)",
     "keys(ids[0], Key::A, Key::D, Key::W, Key::S)", PLAYED),
    ("a new behaviour is given another's overrides",
     "editor/crates/cy-editor-services/src/components.rs",
     ".is_none_or(|(_, contract)| contract.iter().any(|(name, ..)| *name == field))",
     ".is_none_or(|(_, contract)| !contract.is_empty() || field.is_empty())", AUTHORED),
    ("Play mode's ground is not solid", SAMPLE + "tests/play_reference.cpp",
     "scripts_.start(session_, *world_, ground)", "scripts_.start(session_, *world_, ground == nullptr ? ground : nullptr)",
     END_TO_END),
    ("a module is shipped that lacks a class", "tools/ship/package.py",
     'print(run([build.directory / "samples" / "17-authored-world" / GAMES["world"].binary,',
     'print(run(["echo", build.directory / "samples" / "17-authored-world" / GAMES["world"].binary,', FAULTS),
]


def run(command):
    child = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    return child.returncode, child.stdout + child.stderr


def failing_cases(text):
    """The cases with an error under them; one that only prints a message has a header too."""
    blocks = text.split("TEST CASE:")[1:]
    return {block.splitlines()[0].strip() for block in blocks if "ERROR:" in block}


def noticed(suite):
    if isinstance(suite, tuple):
        code, text = run(["cmake", "--build", "build/dev", "-j", "8", "--target",
                          "cy_sample_authored-world", "cy_world_cook", "cy_world_play_reference"])
        if code:
            return "BUILD FAILED\n" + text[-800:]
        code, text = run([sys.executable, *suite])
        said = re.findall(r"^(?:FAILED  |AssertionError: )(.*)", text, re.M)
        return (said or ["exit " + str(code)])[:1] if code else []
    if isinstance(suite, str):
        code, text = run(["cmake", "--build", "build/dev", "-j", "8", "--target", suite.rsplit("/", 1)[-1]])
        if code:
            return "BUILD FAILED\n" + text[-800:]
        code, text = run([f"build/dev/{suite}"])
        return sorted(failing_cases(text)) if code else []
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
