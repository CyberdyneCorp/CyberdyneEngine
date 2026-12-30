#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.gltf_editor — a textured glTF from the editor's import command to the packaged game.

  1. PLACED     `asset.import ... place=true` puts the wall of tools/content/make_textured_model.py in a world,
                and nothing else is done to it: no graph, and no hand on the nodes the editor writes.
  2. THE SAME   the packaged game, the viewport and Play draw one picture of it, to the bit.
  3. EXPECTED   and every cell of every swatch is what the wall made without a map there shows.

The editor has no window here, and Play is the session and the frame of the editor's own, without a window
either. smoke.gltf_textures does the rest: images in other places, sharing, and importing again.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from test_gltf_textures import HEIGHT, SAMPLE, act_expected, act_same, game_picture, package, wall
from artefact import Failed, Report, expect
from authored_level import importer
from test_packaged_world import built_editor

WORLD = "worlds/wood.cyworld"


def placed(build: package.Build, editor: Path, scratch: Path, name: str, models: list[str]) -> tuple[Path, Path]:
    """A project with `models` placed in the wood by the editor, and where its world was packaged."""
    project = scratch / name
    shutil.copytree(SAMPLE, project)
    wall.main([str(project / "models"), "--expected"])
    script = scratch / f"{name}.cyscript"
    script.write_text("".join(f'asset.import path=models/{model} place=true at="0 {HEIGHT:g} 0"\n'
                              for model in models) + "file.save\n")
    said = subprocess.run([editor, "--headless", "--project", project, "--open", WORLD, "--script", script],
                          cwd=scratch, capture_output=True, text=True, timeout=200,
                          env={**os.environ, "CY_IMPORT_CLI": str(importer(build.directory))})
    expect(said.returncode == 0, f"the editor did not import {models}:\n{said.stdout[-1500:]}{said.stderr[-1500:]}")
    text = (project / WORLD).read_text()
    expect(text.count("ImportedMaterialSlots") >= 1, f"the editor placed no model with materials of its own: {models}")
    world = package.export_world(editor, project, WORLD)
    cooked = scratch / f"{name}-package"
    package.cook_world(build, world, cooked, package.host_target())
    return project, cooked


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--profile", required=True)
    arguments = parser.parse_args(argv)
    report = Report()
    try:
        build = package.Build.of(Path(arguments.build_dir).resolve())
        with tempfile.TemporaryDirectory(prefix="cy-gltf-editor-") as scratch:
            act(build, built_editor(arguments.profile), Path(scratch).resolve(), report)
    except (Failed, package.PackageError, subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


def act(build: package.Build, editor: Path, scratch: Path, report: Report) -> None:
    project, cooked = placed(build, editor, scratch, "textured", ["wall.gltf"])
    report.did("the editor's import command places the textured wall, and it packages")
    said = "the wall in the game, in the viewport, in Play and as expected"
    try:
        import PIL  # noqa: F401
    except ImportError:
        report.not_evaluated(said, "Pillow is not installed")
        return
    ours = game_picture(build, cooked, scratch / "game.png")
    if ours is None:
        report.not_evaluated(said, "no Vulkan device")
        return
    act_same(build, project, cooked, ours, scratch / "viewport.png", report)
    act_same(build, project, cooked, ours, scratch / "play.png", report, play=True)
    models = sorted(path.name for path in (project / "models").glob("expected-*.glb"))
    _, plain = placed(build, editor, scratch, "expected", models)
    act_expected(ours, game_picture(build, plain, scratch / "expected.png"), report)


if __name__ == "__main__":
    raise SystemExit(main())
