#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The picture of the bloom section of docs/guides/volumetric-fog.md.

    just photograph-bloom

Cooks samples/17-authored-world/project's committed abbey world as packaging does, draws a lantern of it with
the game at 1920x1080, and draws it again with a `Bloom` in it as `scene.create-bloom` makes one, and nothing
else changed. The committed world has none.

    docs/design/images/bloom-authored-off-on.png   both, side by side at half the size

It needs Pillow, a Vulkan device, and a build with the shader compiler.
"""

from __future__ import annotations

import argparse
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))

import package  # noqa: E402
from photograph_abbey import IMAGES, side_by_side, draw  # noqa: E402
from test_packaged_materials import ABBEY, Shot, following, with_text  # noqa: E402

#: Up at the lantern left of the path, from between it and the mourner.
LANTERN = Shot(ABBEY.project, "30.3,1.7,42.4", "-0.4,0.1,-1")


def with_bloom(types: str, nodes: str) -> tuple[str, str]:
    """The world with a `Bloom` whose fields are the engine's defaults."""
    kind, field = following("type", types), following("field", types)
    return (types + f'type {kind} runtime "Bloom"\n  field {field} bool "enabled" ""\n',
            nodes + f'node {following("node", nodes)} - "test" "Bloom"\n  component {kind}\n'
                    f"    field {field} true\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build" / "dev")
    parser.add_argument("--out", type=Path, default=IMAGES)
    arguments = parser.parse_args()
    build = package.Build.of(arguments.build_dir.resolve())
    export = LANTERN.project / "export" / "abbey.cyground"
    with tempfile.TemporaryDirectory(prefix="cy-photograph-") as scratch_name:
        scratch = Path(scratch_name)
        glowing = with_text(export, scratch / "glowing.cyground", with_bloom).export
        shots = [draw(build, package.AuthoredWorld(LANTERN.project, world), scratch, name, LANTERN)
                 for name, world in (("off", export), ("on", glowing))]
        side_by_side(*shots).save(arguments.out / "bloom-authored-off-on.png", optimize=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
