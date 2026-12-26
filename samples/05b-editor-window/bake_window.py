#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""samples/05b-editor-window — a world's navigation, baked in the editor, through MCP only.

`cyberdyne-editor --headless` has no engine, so a world made by a script has no baked mesh. This opens
the project in the editor's window, bakes every navigation world, and writes what each bake recorded
as the commands that record it again. The meshes are left in `<project>/navigation`; the world's file is
not saved.

Needs a display and a Vulkan device. `just author-playable-world` runs it.
"""

from __future__ import annotations

import os
import re
import sys
from pathlib import Path

SAMPLE = Path(__file__).resolve().parent
sys.path.insert(0, str(SAMPLE.parents[1] / "samples" / "harness"))
sys.path.insert(0, str(SAMPLE))
from artefact import Failed, expect  # noqa: E402
from mcp_window import Session, settle  # noqa: E402
from window import binaries  # noqa: E402

#: The fields of `NavigationWorld` a bake records: the first two are printed in hexadecimal and held as
#: a signed integer of the same bits.
RECORDED = ("bake_identity", "source_fingerprint", "tile_count", "sidecar")


def settings(session: Session, world: int) -> dict[str, str]:
    text = session.mcp.tool("navigation.settings.get", {"world": world})
    found = {name: re.search(rf"\b{name} = (\S+)", text) for name in ("node", *RECORDED)}
    return {name: match.group(1) if match else "" for name, match in found.items()}


def baked(session: Session, world: int) -> dict[str, str]:
    """What a bake recorded, asking again while the terrain is still being built."""
    def attempt() -> dict[str, str]:
        now = settings(session, world)
        if int(now["bake_identity"], 16) != 0:
            return now
        try:
            session.mcp.tool("navigation.bake", {"world": world})
        except Failed:
            pass  # The last one is still running.
        return settle(lambda: settings(session, world),
                      lambda read: int(read["bake_identity"], 16) != 0, 3.0)

    done = settle(attempt, lambda read: int(read["bake_identity"], 16) != 0, 90.0)
    expect(int(done["bake_identity"], 16) != 0,
           f"navigation world {world} was not baked: "
           + session.mcp.tool("navigation.bake.status", {"world": world}))
    return done


def as_commands(record: dict[str, str]) -> list[str]:
    def spelled(name: str) -> str:
        if not record[name].startswith("0x"):
            return record[name]
        value = int(record[name], 16)
        return str(value - (1 << 64) if value >> 63 else value)

    return [f"scene.set-field entity={record['node']} component=NavigationWorld field={name} "
            f"value={spelled(name)}" for name in RECORDED]


def bake(project: Path, world: str, work: Path, profile: str, runtime: str, worlds: int = 1) -> str:
    """The commands that record the bakes of `project`'s navigation worlds 1 to `worlds`."""
    display = os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY") or ""
    expect(bool(display) or sys.platform == "darwin", "baking needs a display, and there is none")
    editor, engine = binaries(profile, False, runtime)
    session = Session(editor, engine, project, work, world, display)
    try:
        lines = [line for each in range(1, worlds + 1)
                 for line in as_commands(baked(session, each))]
    finally:
        session.close()
    return "\n".join(lines) + "\n"
