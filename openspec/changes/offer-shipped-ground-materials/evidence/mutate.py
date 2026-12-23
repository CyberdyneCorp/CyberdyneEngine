#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for offering the shipped ground materials in the terrain editor.

Each mutation replaces one exact snippet, runs the named tests, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/offer-shipped-ground-materials/evidence/mutate.py
Needs a configured `build/dev` and a Vulkan device. CARGO_TARGET_DIR is honoured.
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
RUNTIME = "samples/05b-editor-window/runtime/"
FRAME = RUNTIME + "authored_frame.cpp"
GROUND = RUNTIME + "terrain_ground.cpp"
LIST = RUNTIME + "ground_materials.cpp"
SERVICES = "editor/crates/cy-editor-services/src/"
PANELS = "editor/crates/cy-editor-shell/src/panels/"

VIEWPORT = "cy_test_smoke_editor_terrain_layers"
COMMANDS = ["-p", "cy-editor-services", "--lib", "ground"]
IMAGES = SERVICES + "ground_images.rs"
PANEL = ["-p", "cy-editor-shell", "--lib", "panels::terrain"]
ACCESS = ["-p", "cy-editor-shell", "--test", "new_panels_are_accessible"]

MUTATIONS = [
    ("the photograph's own colour is drawn", FRAME,
     "look.colour_is_average = named != nullptr;", "look.colour_is_average = false;", VIEWPORT),
    ("the unpainted ground's material is ignored", FRAME,
     '"TerrainAuthoring", "ground")', '"TerrainAuthoring", "source")', VIEWPORT),
    ("a layer's textures are sent again for every stroke", GROUND,
     "return held.image == image;", "return held.image == image && image.empty();", VIEWPORT),
    ("content is looked for only where the search starts", LIST,
     "start.resize(parent == std::string::npos ? 0 : parent);", "start.resize(parent * 0);", VIEWPORT),
    ("furrows are varied like any ground", LIST,
     'pattern == "rows"', 'pattern == "row"', VIEWPORT),
    ("an unknown shipped ground is recorded", SERVICES + "ground_materials.rs",
     "if !is_shipped(reference) ||", "if reference.len() > 3 ||", COMMANDS),
    ("a missing companion image is not noticed", SERVICES + "ground_materials.rs",
     ".find(|path| !path.is_file())", ".find(|path| path.as_os_str().is_empty())", COMMANDS),
    ("setting the ground of an earlier terrain loses its size", SERVICES + "terrain.rs",
     ".filter(|(field, _)| wanted.iter().all(|(known, _)| known != *field))",
     ".filter(|(field, _)| wanted.iter().any(|(known, _)| known == *field))", COMMANDS),
    ("the panel draws the photograph's own colour", IMAGES,
     "        recolour(&mut decoded, wanted);\n", "        let _ = (&mut decoded, wanted);\n", COMMANDS),
    ("the average is of the stored bytes", IMAGES,
     ".map(|(value, count)| to_light(value) * count as f32)",
     ".map(|(value, count)| f32::from(value) / 255.0 * count as f32)", COMMANDS),
    ("a missing image is not reported", PANELS + "terrain_ground.rs",
     'self.problems.push(format!("{user}: {problem}"));', "let _ = (user, problem);", ACCESS),
    ("a ground without its normals is drawn as if it had no image", IMAGES,
     "                picture: Some(picture),\n",
     "                picture: Some(picture).filter(|_| shipped.is_none_or(|g| materials.missing_image(g).is_none())),\n",
     COMMANDS),
    ("an image that changed is not read again", IMAGES,
     ".filter(|(known, _)| *known == stamp)", ".filter(|_| stamp.length > 0)", COMMANDS),
    ("a command does not have the images checked again", SERVICES + "editor.rs",
     "        self.ground_images.recheck();\n", "", COMMANDS),
    ("an image on its way is reported as missing", PANELS + "terrain_ground.rs",
     "        let Some(look) = images.look(material) else {\n",
     "        let Some(look) = images.look(material) else {\n"
     '            self.problems.push(format!("{user}: is missing"));\n', PANEL),
    ("the placeholder is kept once the image has arrived", PANELS + "terrain_ground.rs",
     ".filter(|(shown, _)| *shown == version)", ".filter(|(shown, _)| *shown == version || shown.is_none())",
     PANEL),
    ("the panel keeps the picture when a ground changes colour", PANELS + "terrain.rs",
     " && kept.palette == palette", "", PANEL),
    ("the unpainted ground stays grey in the panel", PANELS + "terrain.rs",
     "palette.base.map_or([grey; 3], lit)", "None.map_or([grey; 3], lit)", PANEL),
    ("a new layer is not the one painted with", PANELS + "terrain_ground.rs",
     "self.wanted_layer = Some(reference);", "drop(reference);", ACCESS),
]


def run(command, cwd):
    done = subprocess.run(command, cwd=cwd, capture_output=True, text=True, timeout=900)
    return done.returncode, done.stdout + done.stderr


def judge(tests):
    """(did a test fail, which), or None when the mutant does not build."""
    if isinstance(tests, str):
        code, out = run(["ninja", "-C", "build/dev", "-j", "4", tests], ROOT)
        if code != 0:
            return None, [out[-1500:]]
        code, out = run([str(ROOT / "build/dev" / tests)], ROOT)
        failed = re.findall(r"TEST CASE:\s+(.*)", out)
    else:
        code, out = run(["cargo", "test", "--profile", "development", "-j", "4", *tests], ROOT / "editor")
        failed = re.findall(r"^test (\S+) \.\.\. FAILED", out, re.M)
        if code != 0 and not failed:
            return None, [out[-1500:]]
    return code != 0, sorted(set(failed))


def main():
    lines, bad = [], 0
    for name, path, old, new, tests in MUTATIONS:
        file = ROOT / path
        original = file.read_text()
        if original.count(old) != 1:
            sys.exit(f"{name}: the snippet is in {path} {original.count(old)} times")
        try:
            file.write_text(original.replace(old, new))
            noticed, failed = judge(tests)
        finally:
            file.write_text(original)
        word = {True: "noticed", False: "SURVIVED", None: "DID NOT BUILD"}[noticed]
        bad += noticed is not True
        lines.append(f"{word:<9} {name}\n" + "".join(f"            {test}\n" for test in failed))
        print(lines[-1], flush=True)
    (HERE / "falsification.txt").write_text("\n".join(lines))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
