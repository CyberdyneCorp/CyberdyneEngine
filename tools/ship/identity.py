#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""What a project calls its game: the name, version and icon a packaged world carries.

It also declares whether the game may keep its main thread on a hybrid processor's fast cores:
`"fast_cores": false` turns that off (cy/platform/thread_placement.h).

A project declares them in `project.json`, beside its other facts and in either shape that file has:

    {"name": "Yard", "version": "1.2.0", "icon": "icon.png", ...}               the editor's
    {"schema_version": 1, "project": {"name": ..., "version": ..., "icon": ...}, ...}

The editor's Settings panel edits them (cy-editor-services, project_identity.rs). It refuses what this
refuses: both are held to identity_cases.json. A project that declares none packages as before.
"""

from __future__ import annotations

import json
import re
import shutil
import sys
from dataclasses import dataclass
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "release"))

import release  # noqa: E402  — tools/release/release.py: what a version is

MANIFEST = "project.json"
#: Longer than any title, and short enough that a name, a version and a target fit a file name.
LONGEST = 64
#: What some system the project may be opened on cannot have in a file name.
FORBIDDEN = '/\\:*?"<>|'
#: Windows gives these names to devices, whatever follows the first dot.
DEVICES = re.compile(r"(con|prn|aux|nul|com[0-9]|lpt[0-9])(\..*)?", re.IGNORECASE)
#: The sizes desktops look an icon up by.
ICON_SIZES = (64, 128, 256, 512)
PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"


class IdentityError(RuntimeError):
    """A project declares a name, a version or an icon a game cannot carry, and why."""


@dataclass(frozen=True)
class Identity:
    """What the project declares; None for what it does not."""

    name: str | None = None
    version: str | None = None
    icon: Path | None = None
    fast_cores: bool = True


def name_problem(name: str) -> str | None:
    """Why a game cannot be called `name`, which is also its folder and its files' name; or None."""
    if any(0xD800 <= ord(character) <= 0xDFFF for character in name):
        return "it holds half of a character"
    if len(name.encode()) > LONGEST:
        return f"it is longer than {LONGEST} bytes"
    held = next((character for character in name if character in FORBIDDEN), None)
    if held is not None:
        return f"a file name cannot hold '{held}'"
    if any(ord(character) < 0x20 or 0x7F <= ord(character) <= 0x9F for character in name):
        return "a file name cannot hold a line break or another control character"
    if name[0] in " .-" or name[-1] in " .":
        return "a file name cannot start with a space, a dot or a dash, or end with a space or a dot"
    if DEVICES.fullmatch(name):
        return "Windows keeps that name for a device"
    if not program_name(name):
        return "it has no letter or digit to name the program by"
    return None


def program_name(name: str) -> str:
    """The executable's name, which a person types: `My Game!` is `my-game`."""
    kept = "".join(character for character in name.lower()
                   if character.isalnum() or character in " ._-")
    return re.sub(r"\s+", "-", kept.strip(" ._-"))


def version_problem(version: str) -> str | None:
    if len(version) > LONGEST or release.SEMVER.fullmatch(version) is None:
        return "a version is three numbers, such as 1.2.0, with an optional -suffix"
    return None


def icon_problem(project: Path, icon: str) -> str | None:
    """Why `icon` cannot be the game's, by its path and its header; cy_world_cook decodes it."""
    path = PurePosixPath(icon)
    if path.is_absolute() or ".." in path.parts or any(held in icon for held in "\\:"):
        return "an icon is a file of the project, named from the project's folder"
    if not (project / path).is_file():
        return "the project has no such file"
    with (project / path).open("rb") as source:
        header = source.read(24)
    if len(header) < 24 or not header.startswith(PNG_SIGNATURE):
        return "it is not a PNG image"
    width, height = (int.from_bytes(header[at:at + 4], "big") for at in (16, 20))
    if width != height or width not in ICON_SIZES:
        sizes = ", ".join(str(size) for size in ICON_SIZES)
        return f"it is {width}x{height}, and an icon is square, {sizes} pixels across"
    return None


def icon_size(icon: Path) -> int:
    return int.from_bytes(icon.read_bytes()[16:20], "big")


def section(project: Path) -> dict[str, object]:
    """The project's own facts, whichever shape its file has; empty when it has none."""
    manifest = project / MANIFEST
    if not manifest.is_file():
        return {}
    try:
        document = json.loads(manifest.read_text(encoding="utf-8"))
    except ValueError as error:
        raise IdentityError(f"{manifest} is not valid JSON: {error}") from error
    facts = document.get("project", document) if isinstance(document, dict) else None
    if not isinstance(facts, dict):
        raise IdentityError(f"{manifest} does not describe a project")
    return facts


def declared(project: Path, facts: dict[str, object]) -> dict[str, str]:
    """The three members as written, without the ones absent or empty."""
    found = {}
    for member in ("name", "version", "icon"):
        value = facts.get(member, "")
        if not isinstance(value, str):
            raise IdentityError(f"{project / MANIFEST}: the project's {member} is not text")
        if value:
            found[member] = value
    return found


def read(project: Path) -> Identity:
    """What `project` declares, or IdentityError naming the member that cannot be used."""
    facts = section(project)
    found = declared(project, facts)
    fast_cores = facts.get("fast_cores", True)
    if not isinstance(fast_cores, bool):
        raise IdentityError(f"{project / MANIFEST}: the project's fast_cores is not true or false")
    problems = {"name": name_problem, "version": version_problem,
                "icon": lambda icon: icon_problem(project, icon)}
    for member, value in found.items():
        why = problems[member](value)
        if why is not None:
            raise IdentityError(f"{project / MANIFEST}: the project's {member} cannot be "
                                f"{value!r}: {why}")
    return Identity(found.get("name"), found.get("version"),
                    project / found["icon"] if "icon" in found else None, fast_cores)


def desktop_entry(title: str, executable: str, summary: str, icon: Path | None) -> str:
    """The entry a desktop's menu reads. The program is found on PATH and the icon by its name, so
    the entry says nothing of where the game was unpacked. SDL names the window by the executable."""
    lines = ["[Desktop Entry]", "Type=Application", f"Name={title}", f"Comment={summary}",
             f"Exec={executable}", f"StartupWMClass={executable}", "Terminal=false",
             "Categories=Game;"]
    if icon is not None:
        lines.insert(5, f"Icon={executable}")
    return "\n".join(lines) + "\n"


def stage_desktop(root: Path, title: str, executable: str, summary: str, icon: Path | None) -> None:
    """`share/` as a Linux desktop has it, to be copied into ~/.local as it is."""
    entry = root / "share" / "applications" / f"{executable}.desktop"
    entry.parent.mkdir(parents=True)
    entry.write_text(desktop_entry(title, executable, summary, icon), encoding="utf-8")
    if icon is not None:
        size = icon_size(icon)
        shipped = (root / "share" / "icons" / "hicolor" / f"{size}x{size}" / "apps" /
                   f"{executable}.png")
        shipped.parent.mkdir(parents=True)
        shutil.copyfile(icon, shipped)
