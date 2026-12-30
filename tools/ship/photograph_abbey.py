#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The pictures of README.md's "Volumetric fog" and of docs/guides/volumetric-fog.md.

    just photograph-abbey

Cooks samples/17-authored-world/project's committed abbey world as packaging does, draws it with the game at
1920x1080, and draws it again with the fog's `enabled` off and nothing else changed:

    docs/design/images/volumetric-fog-abbey.png          the frame, as the game wrote it
    docs/design/images/volumetric-fog-abbey-off-on.png   both, side by side at half the size

It needs Pillow, a Vulkan device, and a build with the shader compiler.
"""

from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))

import package  # noqa: E402
from test_packaged_materials import ABBEY, FOV, Shot, game, with_text  # noqa: E402

IMAGES = ROOT / "docs" / "design" / "images"
WIDTH, HEIGHT = 1920, 1080
#: Into the world, when the banks of the mist stand well and the fog's history has settled.
SECONDS = "4"


def without_fog(types: str, nodes: str) -> tuple[str, str]:
    """The world with its `VolumetricFog` turned off."""
    kind = re.search(r'^type (\d+) runtime "VolumetricFog"\n +field (\d+) bool "enabled"', types, re.M)
    off, count = re.subn(rf"(^  component {kind.group(1)}\n(?:    .*\n)*?    field {kind.group(2)}) true$",
                         r"\1 false", nodes, flags=re.M)
    if count != 1:
        raise SystemExit(f"photograph_abbey.py: the world has {count} fogs to turn off, and not one")
    return types, off


def draw(build: package.Build, world: package.AuthoredWorld, scratch: Path, name: str,
         shot: Shot = ABBEY) -> Path:
    package.cook_world(build, world, scratch / name, package.host_target())
    picture = scratch / f"{name}.png"
    drawn = game(build, scratch / name, "--picture", str(picture), "--size", f"{WIDTH}x{HEIGHT}",
                 "--at", shot.eye, "--look", shot.look, "--fov", FOV, "--seconds", SECONDS)
    if drawn.returncode != 0:
        raise SystemExit(f"photograph_abbey.py: {drawn.stdout}{drawn.stderr}")
    return picture


def side_by_side(left: Path, right: Path):
    """Two pictures of WIDTH x HEIGHT as one, each at half its size."""
    from PIL import Image
    pair = Image.new("RGB", (WIDTH, HEIGHT // 2))
    for at, picture in enumerate((left, right)):
        half = Image.open(picture).convert("RGB").resize((WIDTH // 2, HEIGHT // 2),
                                                         Image.Resampling.LANCZOS)
        pair.paste(half, (at * WIDTH // 2, 0))
    return pair


def main() -> int:
    from PIL import Image
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build" / "dev")
    parser.add_argument("--out", type=Path, default=IMAGES)
    arguments = parser.parse_args()
    build = package.Build.of(arguments.build_dir.resolve())
    export = ABBEY.project / "export" / "abbey.cyground"
    with tempfile.TemporaryDirectory(prefix="cy-photograph-") as scratch_name:
        scratch = Path(scratch_name)
        clear = with_text(export, scratch / "clear.cyground", without_fog)
        worlds = {"off": package.AuthoredWorld(ABBEY.project, clear.export),
                  "on": package.AuthoredWorld(ABBEY.project, export)}
        off, on = (draw(build, world, scratch, name) for name, world in worlds.items())
        Image.open(on).convert("RGB").save(arguments.out / "volumetric-fog-abbey.png", optimize=True)
        side_by_side(off, on).save(arguments.out / "volumetric-fog-abbey-off-on.png", optimize=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
