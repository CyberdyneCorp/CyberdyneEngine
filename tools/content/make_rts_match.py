#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""samples/12-rts's match, worlds/match.cyworld, made from the script of its map with two armies.

    python3 tools/content/make_rts_match.py            write match.cyscript
    python3 tools/content/make_rts_match.py --check    compare it with what is committed

`just author-rts` runs it. worlds/ridge.cyworld is the map with two hundred soldiers on it. The match is on the
same ground, with the same bases, walls, trees, gold and timber; but each side begins with a camp, a few
workers and a handful of soldiers. What differs is here, and the rest is taken from author.cyscript.

An entity's identity follows from its world's path and from how many were made before it, so everything is
numbered again. `match()` can also make the matches that only a test plays: tools/ship/test_rts_match.py. They
differ in who is there, which is made last, so the committed one's navigation is theirs too.
"""

from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from authored_identity import Numbering, identity, numbered  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
PROJECT = ROOT / "samples" / "12-rts" / "project"
RIDGE, MATCH = "worlds/ridge.cyworld", "worlds/match.cyworld"
EXTENT = 96.0
HEADER = """\
# worlds/match.cyworld: the game. The map of author.cyscript, on which each side begins with a camp, a few
# workers and a handful of soldiers, and the red one is an opponent's. Written by
# tools/content/make_rts_match.py from author.cyscript; change those.
"""
#: What a unit and a building look like is taken from the map: the identities of these in what was imported.
UNITS = {"Soldier": "swordsman", "Archer": "archer", "Worker": "worker"}
COLOURS = ("blue", "red")
#: What there is in the ground, for a match that goes on until both sides are large.
AMOUNTS = {"1500": "6000", "600": "4000", "60": "1200"}
#: And for one that is soon over because neither side has anything left.
BARREN = "20"


@dataclass(frozen=True)
class Player:
    """An opponent: how good, and what its chance follows from."""

    level: int = 1
    seed: int = 1


@dataclass(frozen=True)
class Setup:
    """A match. The defaults are the committed one."""

    #: Who plays the blue side beside whoever is at the keyboard, and who the red one.
    blue: Player | None = None
    red: Player | None = field(default_factory=Player)
    #: The workers each side begins with, and the soldiers of the blue one and of the red one: columns and
    #: rows, the first of which is the pattern and not there.
    workers: tuple[int, int] = (3, 3)
    soldiers: tuple[tuple[int, int], tuple[int, int]] = ((5, 1), (5, 1))
    #: The archers of either side, in the same way.
    archers: tuple[int, int] = (1, 1)
    #: How far from their places the blue ones and the red ones begin, in the blue side's directions.
    aside: tuple[tuple[float, float], tuple[float, float]] = ((0.0, 0.0), (0.0, 0.0))
    #: Whether there is next to nothing in the ground.
    barren: bool = False
    #: What stands in the place of the blue side's keep and of the red one's.
    keeps: tuple[str, str] = ("keep", "keep")
    #: What the easiest temper has other numbers in.
    easiest: tuple[tuple[str, int], ...] = ()
    #: Seconds from one autosave to the next, where they are not the menu's own.
    autosaves: int | None = None
    #: Whether there is a menu. An author's own map need not have one.
    menu: bool = True


# --- Its numbers --------------------------------------------------------------------------------------


IDENTITY = re.compile(r"\b[0-9a-f]{32}\b")


def symbolic(text: str) -> list[str]:
    """The map's script with `<n>` for the identity of the thing made nth there, and before each command that
    makes one, `<n>=`."""
    known = {identity(RIDGE, ordinal): ordinal for ordinal in range(1, 1200)}
    numbering = Numbering()
    lines = []
    for line in text.splitlines():
        line = IDENTITY.sub(lambda found: f"<{known[found[0]]}>" if found[0] in known else found[0], line)
        lines.append(numbered(line, numbering, lambda name: int(name.strip("<>"))))
    return lines


def resolved(lines: list[str]) -> str:
    """The lines with every name an identity of the match's: `<name>=` before a command names what it makes."""
    numbering = Numbering()
    made: dict[str, int] = {}
    out = []
    for line in lines:
        name, command = re.match(r"(?:(<[^>]+>)=)?(.*)", line).groups()
        before = numbering.next
        numbered(command, numbering, made.__getitem__)
        if name:
            made[name] = before
        out.append(re.sub(r"<[^>]+>", lambda found: identity(MATCH, made[found[0]]), command))
    return "\n".join(out) + "\n"


# --- What is made anew -------------------------------------------------------------------------------


def behaviour(node: str, name: str, **exports: object) -> list[str]:
    kinds = {bool: "bool", int: "i64", float: "f32", str: "string"}
    return [f"scene.add-component entity={node} component=ScriptBehaviour",
            f"scene.set-field entity={node} component=ScriptBehaviour field=class value={name}",
            *(f"script.set-export entity={node} export={export} kind={kinds[type(value)]} value={value}"
              for export, value in exports.items())]


def entity(node: str, name: str, at: str, parent: str | None = None) -> list[str]:
    return [f"{node}=scene.create-entity" + (f" parent={parent}" if parent else ""),
            f'scene.rename-entity entity={node} name="{name}"',
            f'scene.set-field entity={node} component=Transform field=translation value="{at}"']


def model(node: str, name: str, file: str, parent: str) -> list[str]:
    return [f'{node}=asset.import path=models/{file}.glb place=true at="0 0 0" parent={parent}',
            f'scene.rename-entity entity={node} name="{name}"']


def flags(node: str, visible: bool, enabled: bool) -> list[str]:
    return [f"scene.add-component entity={node} component=NodeFlags",
            f"scene.set-field entity={node} component=NodeFlags field=visible value={str(visible).lower()}",
            f"scene.set-field entity={node} component=NodeFlags field=enabled value={str(enabled).lower()}"]


def imported(file: str) -> dict[str, str]:
    """The identities of what is in a model, by kind and name."""
    return dict(re.findall(r'^sub_asset\."([^"]+)" = "(\w+)"$', (PROJECT / f"{file}.glb.import").read_text(),
                           re.MULTILINE))


def looks(node: str, thing: str, side: int) -> list[str]:
    ids = imported(f"characters/{UNITS[thing]}")
    return [f"scene.add-component entity={node} component=MeshRenderer",
            f"scene.set-field entity={node} component=MeshRenderer field=mesh value={ids[f'mesh/{UNITS[thing]}']}",
            f"scene.set-field entity={node} component=MeshRenderer field=material "
            f"value={ids[f'material/{COLOURS[side]}']}"]


def place(side: int, x: float, z: float) -> str:
    """The red side's is the blue one's, through the middle of the map."""
    x, z = (x, z) if side == 0 else (EXTENT - x, EXTENT - z)
    return f"{x:g} 1 {z:g}"


def name_of(side: int, thing: str) -> str:
    return thing if side == 0 else f"Red {thing}"


def crowd(node: str, side: int, grid: tuple[int, int]) -> list[str]:
    """The others of it, and then it is only there to be copied."""
    step = "1.1 0 1.1" if side == 0 else "-1.1 0 -1.1"
    others = [f'scene.duplicate-entity entity={node} columns={grid[0]} rows={grid[1]} step="{step}"']
    return (others if grid[0] * grid[1] > 1 else []) + flags(node, False, False)


def units(side: int, setup: Setup) -> list[str]:
    colour = COLOURS[side]
    dx, dz = setup.aside[side]
    soldier, archer, worker = (f"<{colour}-{thing}>" for thing in ("soldier", "archer", "worker"))
    lines = [f"# The {colour} side's: a soldier, an archer and a worker who are only there to be copied, and those"
             " it begins with."]
    lines += entity(soldier, name_of(side, "Soldier"), place(side, 21 + dx, 74 + dz))
    lines += behaviour(soldier, "Soldier", side=side) + looks(soldier, "Soldier", side)
    lines += crowd(soldier, side, setup.soldiers[side])
    lines += entity(archer, name_of(side, "Archer"), place(side, 27 + dx, 74 + dz))
    lines += behaviour(archer, "Soldier", side=side, health=40, armour=0, damage=8, cooldown=1.5, range=9.0,
                       sight=11.0, arrowSpeed=14.0, arrowArc=0.6) + looks(archer, "Archer", side)
    lines += crowd(archer, side, setup.archers)
    lines += entity(worker, name_of(side, "Worker"), place(side, 21 + dx, 85.5 + dz))
    lines += behaviour(worker, "Worker", side=side) + looks(worker, "Worker", side)
    for load in ("Gold", "Wood"):
        lines += model(f"<{colour}-{load}>", load, f"load-{load.lower()}", worker)
        lines += flags(f"<{colour}-{load}>", False, True)
    return lines + crowd(worker, side, setup.workers) + fallen(side)


def fallen(side: int) -> list[str]:
    """What is left of who falls, for a while: one of each kind, there only to be copied."""
    lines = []
    for thing, unit in UNITS.items():
        node = f"<{COLOURS[side]}-fallen-{thing}>"
        lines += entity(node, name_of(side, f"Fallen {thing}"), "48 1 48")
        lines += behaviour(node, "Fallen", unit=unit, side=side) + looks(node, thing, side)
        lines += flags(node, False, False)
    return lines


def red_buildings(blue: list[str]) -> list[str]:
    """What the red side may put up: the blue side's patterns, in its colours."""
    lines = ["# And what the red side may put up, which looks the other way."]
    ids = imported("models/buildings")
    dyed = {ids[f"material/{part}-blue"]: ids[f"material/{part}-red"] for part in ("roof", "flag")}
    for line in blue:
        line = re.sub(r"<(\d+)>", r"<red-\1>", line)
        line = IDENTITY.sub(lambda found: dyed.get(found[0], found[0]), line)
        line = re.sub(r'name="(Barracks|Storehouse)"', r'name="Red \1"', line)
        lines.append(line)
        if shell := re.match(r'scene\.rename-entity entity=(\S+) name="Shell"', line):
            lines.append(f'scene.set-field entity={shell[1]} component=Transform field=rotation value="0 1 0 0"')
        if side := re.match(r"script\.set-export entity=(\S+) export=kind", line):
            lines.append(f"script.set-export entity={side[1]} export=side kind=i64 value=1")
    return lines


#: From the easiest to the hardest: the names are for who reads the map, and the game counts them.
TEMPERS = {
    "Easy": {"pause": 150, "workers": 12, "builders": 2, "barracks": 1, "queue": 1, "archers": 0.2, "army": 14,
             "patience": 9000, "nerve": 3.5, "scouting": 4200},
    "Normal": {"pause": 60, "workers": 20, "builders": 3, "barracks": 2, "queue": 2, "archers": 0.35, "army": 22,
               "patience": 6000, "nerve": 2.0, "scouting": 2400},
    "Hard": {"pause": 24, "workers": 24, "builders": 4, "barracks": 4, "queue": 3, "archers": 0.4, "army": 28,
             "patience": 4200, "nerve": 1.5, "scouting": 1500},
}


def game(setup: Setup) -> list[str]:
    lines = ["# The match, how good an opponent may be, and who plays."]
    lines += entity("<match>", "Match", "48 0 48") + behaviour("<match>", "Match")
    for name, exports in TEMPERS.items():
        own = dict(setup.easiest) if name == "Easy" else {}
        lines += entity(f"<{name}>", name, "48 0 48") + behaviour(f"<{name}>", "Temper", **exports | own)
    for side, player in ((0, setup.blue), (1, setup.red)):
        if player is not None:
            node = f"<player-{side}>"
            lines += entity(node, name_of(side, "Opponent"), "48 0 48")
            lines += behaviour(node, "Opponent", side=side, level=player.level, seed=player.seed)
    lines += ["# What the player hears of it."]
    lines += entity("<sound>", "Soundscape", "48 0 48") + behaviour("<sound>", "Soundscape")
    if not setup.menu:
        return lines
    # The last, so that everybody else is ready when it is.
    lines += ["# The way into a match and out of it."]
    often = {} if setup.autosaves is None else {"autosaves": setup.autosaves}
    return lines + entity("<menu>", "Menu", "48 0 48") + behaviour("<menu>", "Menu", **often)


# --- The match ---------------------------------------------------------------------------------------


def between(lines: list[str], first: str, last: str | None) -> tuple[int, int]:
    """From the comment that begins with `first` to the one that begins with `last`."""
    start = next(index for index, line in enumerate(lines) if line.startswith(first))
    if last is None:
        return start, len(lines)
    return start, next(index for index in range(start, len(lines)) if lines[index].startswith(last))


def without_units(lines: list[str], barren: bool) -> tuple[list[str], list[str]]:
    """The map with nobody on it, and its patterns of what may be built."""
    army = between(lines, "# The army", "# Plants")
    sources = between(lines, "# Gold and felled timber", "# The keeps")
    patterns = between(lines, "# The buildings a player", "# Where a building would stand")
    workers = between(lines, "# The workers", "# A light haze")
    guards = between(lines, "# Who guards", "# And two buildings")
    standing = between(lines, "# And two buildings", "# Round the played ground")
    kept = []
    for index, line in enumerate(lines):
        if any(start <= index < end for start, end in (army, workers, guards, standing)):
            if "place=false" in line:
                kept.append(line)
            continue
        if sources[0] <= index < sources[1]:
            line = re.sub(r"(export=amount kind=i64 value=)(\d+)$",
                          lambda found: found[1] + (BARREN if barren else AMOUNTS[found[2]]), line)
        kept.append(line)
    return kept, lines[patterns[0] + 1:patterns[1]]


def match(setup: Setup = Setup()) -> str:
    """The script of worlds/match.cyworld."""
    lines, patterns = without_units(symbolic((PROJECT / "author.cyscript").read_text()), setup.barren)
    while lines[0].startswith("#"):
        lines.pop(0)
    # The player begins over the camp, and not over an army.
    lines = [line.replace('value="30 0 64"', 'value="24 0 76"') for line in lines]
    kinds = iter(setup.keeps)
    lines = [re.sub(r"(export=kind kind=string value=)keep$", lambda found: found[1] + next(kinds), line)
             for line in lines]
    lines += units(0, setup) + units(1, setup) + red_buildings(patterns) + game(setup)
    return HEADER + resolved(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true")
    check = parser.parse_args().check
    path, text = PROJECT / "match.cyscript", match()
    if not check:
        path.write_text(text)
    elif not path.is_file() or path.read_text() != text:
        print(f"{path.name} is not what tools/content/make_rts_match.py writes; run it", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
