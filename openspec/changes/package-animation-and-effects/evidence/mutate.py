#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for animation and effects in packaged worlds.

Each mutation replaces one exact snippet, runs the named test, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/package-animation-and-effects/evidence/mutate.py
Needs a built `build/dev`, `just build-editor`, Swift and a Vulkan device.
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SAMPLE = "samples/17-authored-world/"
VIEWPORT = "samples/05b-editor-window/runtime/"

FRAME = "cy_test_smoke_editor_authored_frame_vulkan"
ANIMATED = "cy_test_integration_editor_window_play_animation"
BACKEND = "cy_test_integration_game_backend_animation"
VFX = "cy_test_integration_vfx"
BAKE = "cy_test_integration_render_lightmap_bake"
PRESENCE = SAMPLE + "cy_test_integration_packaged_presence"
PLAY = SAMPLE + "cy_test_integration_packaged_play"
PLAYED = ("tools/ship/test_playable_world.py", "--build-dir", "build/dev", "--profile", "dev")

MUTATIONS = [
    ("an animated node is drawn at rest", VIEWPORT + "authored_frame.cpp",
     "    instance.character = *character;\n", "", FRAME),
    ("a pose is drawn on any mesh", VIEWPORT + "authored_frame.cpp",
     "animated == nullptr || animated->mesh != mesh.reference", "animated == nullptr", FRAME),
    ("a character with a shaded graph is not reported", VIEWPORT + "authored_frame.cpp",
     "if (material && posed && variant_of(*material) != nullptr) {", "if (material && posed && false) {",
     FRAME),
    ("a character that starts to be posed keeps the old history", VIEWPORT + "authored_frame.cpp",
     "    sign_shading(placed.character.has_value());\n", "", FRAME),
    ("a character that plays drops the history", VIEWPORT + "authored_frame.cpp",
     "    sign_shading(placed.character.has_value());\n",
     "    if (animated != nullptr) {\n"
     "        sign_shading(animated->matrices.data(), animated->matrices.size() * sizeof(Mat4));\n    }\n", FRAME),
    ("only the last tick's events are kept", "src/game_backend/animation/src/animation_backend.cpp",
     "Status AnimationAdapter::end_tick() noexcept {\n",
     "Status AnimationAdapter::end_tick() noexcept {\n    coming_.clear();\n", ANIMATED),
    ("the pose digest does not follow the pose", "src/game_backend/animation/src/animation_backend.cpp",
     "system_->poses().current(system_->pose_of(from_abi(entity)));",
     "system_->poses().current(system_->pose_of(from_abi(entity))).first(0);", BACKEND),
    ("damaged stored effects are read", "src/vfx/src/stored.cpp",
     "recorded != hash_bytes(body.data(), body.size(), 0)", "recorded == ~u64{0}", VFX),
    ("a millimetre triangle stops the light tracer", "src/rendering/lightmap_bake/src/scene.cpp",
     "face * (1.0F / std::sqrt(squared))", "normalize(face)", BAKE),
    ("the cook leaves the rig's clips out", SAMPLE + "presence_cook.cpp",
     "out.files.push_back(folder + std::string(clip.path.text()));", "(void)clip;", PRESENCE),
    ("the cook takes a rig that does not load", SAMPLE + "presence_cook.cpp",
     "if (!animation.problems().empty()) {", "if (animation.problems().size() > 9) {", PRESENCE),
    ("the cook takes a shaded graph on a character", SAMPLE + "presence_cook.cpp",
     "return surface && !surface->flat;", "return surface && surface->flat && !surface->flat;", PRESENCE),
    ("a refused effect does not name its object", SAMPLE + "presence_cook.cpp",
     "world.index_of(effects.refused())", "world.index_of(~cy::u64{0})", PRESENCE),
    ("the package does not animate", SAMPLE + "world_play.cpp",
     "return ticked ? presence_.animate(dt) : ticked;", "return ticked;", PLAYED),
    ("the package animates before its behaviours", SAMPLE + "world_play.cpp",
     "const Status ticked = game_.tick(dt);\n    return ticked ? presence_.animate(dt) : ticked;",
     "const Status ticked = presence_.animate(dt * 0.5F);\n    return ticked ? game_.tick(dt) : ticked;", PLAYED),
    ("the package does not draw its characters posed", SAMPLE + "world_view.cpp",
     "    frame_.set_animated_nodes(presence.posed());\n", "", PLAYED),
    ("the guard is drawn, and never told to play", SAMPLE + "playable/game/Guard.swift",
     "try animator?.play(jogs", "try Animator?.none?.play(jogs", PLAYED),
    ("the guard begins its jog again at each new path", SAMPLE + "playable/game/Guard.swift",
     "still == Guard.standing", "still == 1", PLAYED),
    ("the package does not draw its effects", SAMPLE + "world_view.cpp",
     "                         presence.effects());", "                         nullptr);", PLAYED),
    ("the package does not simulate its effects", SAMPLE + "world_play.cpp",
     "return ticked ? presence_.step_effects(static_cast<f32>(session_.clock().delta_seconds()))\n"
     "                  : ticked;", "return ticked;", PLAY),
    ("the package does not simulate its effects, as drawn", SAMPLE + "world_play.cpp",
     "return ticked ? presence_.step_effects(static_cast<f32>(session_.clock().delta_seconds()))\n"
     "                  : ticked;", "return ticked;", PLAYED),
    ("a behaviour does not reach the package's effects", SAMPLE + "world_presence.cpp",
     "    host.bind_vfx_effects(&parameters);\n", "", PLAY),
    ("the package does not deliver animation events", SAMPLE + "world_play.cpp",
     "const Status begun = presence_.begin_frame();", "const Status begun = cy::ok();", PLAY),
]


def run(command):
    child = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    return child.returncode, child.stdout + child.stderr


def failing_cases(text):
    """The cases with an error under them; one that only prints a message has a header too."""
    blocks = text.split("TEST CASE:")[1:]
    return {block.splitlines()[0].strip() for block in blocks if "ERROR:" in block}


def noticed(suite):
    script = isinstance(suite, tuple)
    targets = (["cy_sample_authored-world", "cy_world_cook", "cy_world_play_reference"] if script else
               [suite.rsplit("/", 1)[-1]])
    code, text = run(["cmake", "--build", "build/dev", "-j", "4", "--target", *targets])
    if code:
        return "BUILD FAILED\n" + text[-800:]
    if script:
        code, text = run([sys.executable, *suite])
        said = re.findall(r"^FAILED  (.*)", text, re.M)
        return (said or ["exit " + str(code)])[:1] if code else []
    code, text = run([f"build/dev/{suite}"])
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
