#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.rts_game — samples/12-rts, a game that is only a project of the editor, played as it ships.

  1. AUTHORED    the editor makes the map from nothing, by its script, and the committed world and
                 export are what that gives.
  2. PACKAGED    its Swift is compiled into the artefact, which holds no source and no compiler. A build
                 with no shader compiler refuses the map, and packages a copy in one colour.
  3. PLAYED      unpacked outside the checkout, with a recorded hand: a box round the army selects all two
                 hundred, a right click sends them through the pass, and every one arrives. Nobody is
                 inside a wall on the way, and at the end no two stand in one place. A second time, through
                 the pass, with the same digest of every tick. The cursor is never taken.
  4. AS PLAY     the editor's Play mode over the same export, module and hand gives the same digest.

`smoke.rts_game_controls` (`--controls`) does the first two as well, and then

  3. PICKED      a click selects the one soldier under it and only that one goes where it is sent; Shift
                 adds another and lets it go; F selects everyone; a click on the ground selects nobody.
  4. FLOWN       the keys and the picture's edges pan the camera, no further than the map; Q and E turn
                 it and the wheel zooms it. An order given through the picture shows where it looks.
  5. SURROUNDED  from every corner of the map, as far away as it goes and turned all the way round, no
                 corner of the picture shows the end of the ground, in a window of another shape either. An order given
                 on the hills round the map goes to the nearest place on it.

`just author-rts` runs the first act for the project's two worlds and keeps what it made. See tools/ship/authored_level.py.
"""

from __future__ import annotations

import argparse
import math
import os
import re
import subprocess
import sys
import tempfile
from collections.abc import Callable
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))

import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from authored_level import (  # noqa: E402
    Level, act_author, act_current, act_package, floats, keep, packageable, play_reference, played, rebake,
    whole)
from test_packaged_world import GAME, built_editor, run  # noqa: E402
from test_ship_games import clean_environment, executable_of  # noqa: E402

SAMPLE = ROOT / "samples" / "12-rts"
LEVEL = Level(SAMPLE / "project", "worlds/ridge.cyworld", "author-rts")
MATCH = Level(SAMPLE / "project", "worlds/match.cyworld", "author-rts", ("match", "match-navigation"))
RIDGE = package.carrying(GAME, LEVEL.sample)
MARCH = SAMPLE / "play" / "take-the-pass.input"
SOLDIERS = {"Soldier": 140, "Archer": 60}
ARMY = sum(SOLDIERS.values())
#: Frames of the march by which everyone is there, and the most it may play on for the last of them, who
#: depends on how the machine rounds: the worst of 2,000 marches moved by centimetres ends at 2,733.
THERE, LONGEST = 2800, 3600
#: Frames on the way at which nobody may be in a wall.
ON_THE_WAY = (450, 600, 750, 900)
#: The walls by the pass: the middle and half the size of each, across and along the map.
WALLS = (((40, 47), (0.45, 2.5)), ((41.6, 43.2), (1.8, 0.45)),
         ((56, 50), (0.45, 2.5)), ((54.4, 53.6), (1.8, 0.45)))
#: How near two soldiers may stand: places are 1.3 m apart, and each stops within 0.3 m of its own.
APART = 0.7
#: The middle of the picture, and a place to its right.
MIDDLE, ASIDE = (640, 360), (900, 360)
#: The map's edge, how near it the camera looks, and where it starts.
EXTENT, MARGIN, START = 96.0, 6.0, (30.0, 64.0)
#: The windows it looks round in: the usual shape, and one so wide that the camera has to stay nearer.
WINDOWS = ("1280x720", "2560x1080")
#: The widest there is, for which an unoptimised build has no time. One narrower than the usual sees less.
WIDEST = "3840x1080"
#: Where in the picture two soldiers stand before anyone moves, and a place with nothing but grass.
FIRST, SECOND, GRASS = (417, 446), (836, 450), (300, 330)


#: The game begins with its menu, and with this in a match. A map without a menu always does.
AT_ONCE_IN_A_MATCH = {"CY_RTS_START": "match"}
#: How many games are played at once. An unoptimised one keeps about one core busy, and its waiting workers
#: some of another: on four cores three at once are done sooner than four.
AT_ONCE = min(3, os.cpu_count() or 1)


def together(*plays: Callable) -> list:
    """What each of `plays` gives, in their order. They are games of their own, so they need not wait
    for each other: one after another they take an unoptimised build past a test's time."""
    with ThreadPoolExecutor(AT_ONCE) as pool:
        return [running.result() for running in [pool.submit(play) for play in plays]]


class Game:
    """The game as it is unpacked, played with a hand written for the purpose."""

    def __init__(self, root: Path, scratch: Path) -> None:
        self.command = [executable_of(root, RIDGE)]
        self.scratch = scratch

    def play(self, name: str, script: Path, frames: int, looks: list | None = None) -> tuple[str, str]:
        """The state at the end and what the game said."""
        environment = {**clean_environment(self.scratch / "users" / name, traced=False), **AT_ONCE_IN_A_MATCH}
        state, result = played([*self.command, *(looks or [])], self.scratch, name, script, None, environment,
                               frames=frames)
        return state, result.stdout

    def watched(self, name: str, script: Path, frames: int, at: tuple[int, ...]) -> tuple[str, str, list[str]]:
        """As `play`, and the state after each of the frames `at` on the way."""
        end, said = self.play(name, script, frames, ["--state-at", ",".join(map(str, at))])
        return end, said, [(self.scratch / f"{name}.state.{frame}").read_text() for frame in at]

    def hand(self, name: str, lines: list[str], frames: int) -> str:
        script = self.scratch / f"{name}.input"
        script.write_text("\n".join(lines) + "\n")
        return self.play(name, script, frames)[0]

    def looks_at(self, name: str, lines: list[str], frame: int, at: tuple[int, int] = MIDDLE) -> tuple:
        """The ground at `at` in the picture after `lines`: where an order given there points."""
        order = [f"{frame} mouse to {at[0]} {at[1]}", f"{frame} key f down", f"{frame + 1} key f up",
                 f"{frame + 2} mouse right down", f"{frame + 3} mouse right up"]
        state = self.hand(name, [*lines, *order], frame + 6)
        expect(whole(state, "export Commander.orders") == 1, f"{name}: the order was not given")
        return place(state, "Banner")


def place(state: str, node: str) -> tuple[float, float]:
    """Where a node is on the map, from above."""
    x, _, z = floats(state, f"node {node}")[:3]
    return x, z


def soldiers(state: str) -> list[tuple[float, float]]:
    names = [name for kind, many in SOLDIERS.items()
             for name in (kind, *(f"{kind} {number}" for number in range(2, many + 1)))]
    # A name's number is short; the bits of a place are eight digits, and may be digits only too.
    lines = dict(re.findall(r"^node ((?:Soldier|Archer)(?: \d{1,3})?) ((?:[0-9a-f]{8} ?)+)$", state, re.MULTILINE))
    expect(set(lines) == set(names), f"the state has {len(lines)} soldiers, not {ARMY}")
    return [place(f"node Soldier {lines[name]}", "Soldier") for name in names]


def inside_a_wall(at: tuple[float, float]) -> bool:
    return any(abs(at[0] - x) < across and abs(at[1] - z) < along
               for (x, z), (across, along) in WALLS)


def act_march(game: Game, as_play: Callable[[int], str], report: Report) -> None:
    """`as_play` is the same march in the editor's Play mode, for so many frames."""
    # An unoptimised build plays slowly: the second time is as far as the last look on the way, and Play
    # mode's is to the end.
    def marched(name: str, frames: int) -> list:
        return together(lambda: game.watched(name, MARCH, frames, ON_THE_WAY),
                        lambda: game.play(f"{name}-second", MARCH, ON_THE_WAY[-1]),
                        lambda: as_play(frames))

    (first, said, way), (second, _), reference = marched("first", THERE)
    if whole(first, "export Commander.arrived") < ARMY:
        (first, said, way), (second, _), reference = marched("longer", LONGEST)
    expect(way[-1] == second, "the same hand gave two different runs")
    counts = {name: whole(first, f"export Commander.{name}")
              for name in ("soldiers", "selected", "orders", "arrived")}
    expect(counts == {"soldiers": ARMY, "selected": ARMY, "orders": 1, "arrived": ARMY},
           f"at the end of the march: {counts}")
    expect(" relative_mouse=0 " in said, "the game took the cursor")
    target, stand = place(first, "Banner"), soldiers(first)
    farthest = max(math.dist(target, at) for at in stand)
    nearest = min(math.dist(one, other) for index, one in enumerate(stand) for other in stand[:index])
    expect(nearest > APART, f"two soldiers stand {nearest:.2f} m apart")
    # Two hundred spots 1.3 m apart fill a disc of some 10 m, more where a slope takes a side of it.
    expect(farthest < 18, f"a soldier stopped {farthest:.1f} m from where the army was sent")
    report.did("a box selects the army, and a right click sends it through the pass: all arrive",
               f"nearest two {nearest:.2f} m, farthest {farthest:.1f} m from the banner")
    report.did("the same hand gives the same digest twice, and the cursor is left free",
               first.splitlines()[0])
    for frame, state in zip(ON_THE_WAY, way):
        within = [at for at in soldiers(state) if inside_a_wall(at)]
        expect(not within, f"at frame {frame} soldiers are inside a wall: {within}")
    report.did("nobody goes through a wall on the way", f"looked at frames {ON_THE_WAY}")
    differs = next((pair for pair in zip(first.splitlines(), reference.splitlines())
                    if pair[0] != pair[1]), None)
    expect(first == reference, f"the package and Play mode differ, first at {differs}")
    report.did("the editor's Play mode gives the same world at every tick",
               f"{len(reference.splitlines()) - 1} values")


def act_picked(game: Game, report: Report) -> None:
    def click(frame: int, at: tuple[int, int], button: str = "left") -> list[str]:
        return [f"{frame} mouse to {at[0]} {at[1]}", f"{frame + 1} mouse {button} down",
                f"{frame + 3} mouse {button} up"]

    def selected(name: str, lines: list[str], frames: int) -> int:
        return whole(game.hand(name, lines, frames), "export Commander.selected")

    shift = [*click(30, FIRST), "38 key leftShift down", *click(40, SECOND)]
    before, state, *counts = together(
        lambda: soldiers(game.hand("before", ["1 mouse to 640 360"], 30)),
        lambda: game.hand("one", [*click(30, FIRST), *click(40, GRASS, "right")], 300),
        lambda: selected("two", shift, 50),
        lambda: selected("let-go", [*shift, *click(50, SECOND)], 60),
        lambda: selected("everyone", [*shift, "50 key f down", "52 key f up"], 60),
        lambda: selected("nobody", [*click(30, FIRST), *click(40, GRASS)], 50))
    expect(whole(state, "export Commander.selected") == 1, "a click did not select one soldier")
    moved = [index for index, (then, now) in enumerate(zip(before, soldiers(state)))
             if math.dist(then, now) > 1.5]
    expect(len(moved) == 1, f"one soldier was sent and {len(moved)} went")
    expect(counts == [2, 1, ARMY, 0], f"Shift, Shift again, F and the ground selected {counts}")
    report.did("a click selects one soldier, Shift adds and lets go, F takes all, the ground none")


def act_flown(game: Game, report: Report) -> None:
    def near(one: tuple, other: tuple, within: float = 0.6) -> bool:
        return math.dist(one, other) < within

    start, corner, edge, aside, closer, turned = together(
        lambda: game.looks_at("start", [], 10),
        lambda: game.looks_at("corner", ["10 key w down", "10 key d down", "600 key w up", "600 key d up"],
                              610),
        lambda: game.looks_at("edge", ["10 mouse to 1 360"], 60),
        lambda: game.looks_at("aside", [], 10, ASIDE),
        lambda: game.looks_at("closer", ["5 mouse to 640 360",
                                         *[f"{10 + n} mouse wheel 1" for n in range(4)]], 20, ASIDE),
        lambda: game.looks_at("turned", ["10 key q down", "69 key q up"], 75, ASIDE))
    expect(near(start, START), f"the camera starts over {start}, not {START}")
    expect(near(corner, (EXTENT - MARGIN, MARGIN), 1.5), f"held forward and right it looks at {corner}")
    expect(edge[0] < start[0] - 3 and abs(edge[1] - start[1]) < 0.6,
           f"the pointer at the left edge took the camera from {start} to {edge}")
    report.did("the keys and the picture's edges pan the camera, no further than the map",
               f"stopped at {corner[0]:.1f}, {corner[1]:.1f}")
    ratio = (closer[0] - start[0]) / (aside[0] - start[0])
    expect(abs(ratio - 0.88 ** 4) < 0.05, f"four notches of the wheel left {ratio:.2f} of the distance")
    reach, swung = math.dist(start, aside), math.dist(start, turned)
    angle = math.degrees(math.atan2(-(turned[1] - start[1]), turned[0] - start[0]))
    expect(abs(swung - reach) < 1.5 and 85 < abs(angle) < 100,
           f"Q for a second turned the camera {angle:.0f} degrees")
    report.did("the wheel zooms it and Q turns it", f"{ratio:.2f} of the way, {angle:.0f} degrees")


def round_the_map(across: int) -> tuple[list[str], tuple[int, ...]]:
    """A hand that goes as far away as it can, and to every corner of the map in turn, `across` frames from one to
    the next, and there turns all the way round. And the frames at which it stands in one."""
    lines = ["1 mouse to 640 360", *[f"{2 + n} mouse wheel -1" for n in range(12)]]
    stands, frame = [], 20
    for keys in ("wd", "wa", "sa", "sd"):
        lines += [f"{frame} key {key} down" for key in keys]
        frame += across
        lines += [f"{frame} key {key} up" for key in keys]
        stands.append(frame + 2)
        # 1.6 radians a second.
        lines += [f"{frame + 4} key q down", f"{frame + 240} key q up"]
        frame += 245
    return lines, (*stands, frame)


def act_surrounded(game: Game, windows: tuple[str, ...], report: Report) -> None:
    """The corners of the map stand for all of it. The picture's corners reach a certain way from where it looks,
    farthest when it is farthest away, and the ground is a square: what the four corners do not reach past the
    end of, no place between them does."""

    def flown(window: str) -> list[str]:
        # The camera goes slower the nearer it is, and the widest window keeps it at little more than half the way.
        lines, at = round_the_map(240 if window == WIDEST else 150)
        name = f"round-{window}"
        script = game.scratch / f"{name}.input"
        script.write_text("\n".join(lines) + "\n")
        end, _ = game.play(name, script, at[-1] + 5, ["--window", window, "--state-at", ",".join(map(str, at))])
        return [(game.scratch / f"{name}.state.{frame}").read_text() for frame in at] + [end]

    near, far = MARGIN, EXTENT - MARGIN
    for window, states in zip(windows, together(*[lambda window=window: flown(window) for window in windows])):
        for state, corner in zip(states, ((far, near), (near, near), (near, far), (far, far))):
            x, _, z = floats(state, "export Commander.looksAt")[:3]
            expect(math.dist((x, z), corner) < 3, f"{window}: the camera looks at {x:.1f}, {z:.1f}, not {corner}")
        past = whole(states[-1], "export Commander.pastTheEnd")
        expect(past == 0, f"{window}: {past} times a corner of the picture saw past the end of the ground")
    report.did("from every corner of the map and all round, the picture ends on the ground",
               f"in windows of {', '.join(windows)}")
    sent = game.looks_at("outside", ["5 mouse to 640 360", *[f"{6 + n} mouse wheel -1" for n in range(12)],
                                     "20 key a down", "120 key a up"], 125, (200, 360))
    expect(0 <= sent[0] <= 3 and 0 < sent[1] < EXTENT, f"an order on the hills went to {sent}")
    report.did("an order given on the hills goes to the nearest place on the map", f"{sent[0]:.1f}, {sent[1]:.1f}")


def in_play_mode(build: package.Build, world: package.AuthoredWorld, scratch: Path, frames: int,
                 hand: Path = MARCH) -> str:
    """`hand` in the editor's Play mode, over the export and module the package was made of."""
    module = build.directory / "world-module" / "out" / package.MODULE
    return played([play_reference(build), "--source", world.export, "--project", world.project, "--module",
                   module], scratch, f"editor-play-{frames}", hand, frames=frames)[0]


def update(editor: Path, build_dir: Path, scratch: Path, report: Report) -> None:
    """Both worlds of the project: the match is made from the map's script."""
    made = run([sys.executable, ROOT / "tools" / "content" / "make_rts_match.py"], scratch)
    expect(made.returncode == 0, made.stderr)
    rebake(editor, build_dir, scratch, report, LEVEL, MATCH)
    worlds = []
    for level in (LEVEL, MATCH):
        apart = scratch / Path(level.world).stem
        apart.mkdir()
        worlds.append((level, act_author(level, editor, build_dir, apart, report)))
    keep(*worlds)


def play_through(editor: Path, build: package.Build, controls: bool, scratch: Path, report: Report) -> None:
    world = act_author(LEVEL, editor, build.directory, scratch, report)
    act_current(LEVEL, world, report)
    world = packageable(build, world, scratch, report)
    game = Game(act_package(build, world, scratch, report), scratch)
    if controls:
        act_picked(game, report)
        act_flown(game, report)
        act_surrounded(game, WINDOWS if build.profile == "debug" else (*WINDOWS, WIDEST), report)
    else:
        act_march(game, lambda frames: in_play_mode(build, world, scratch, frames), report)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir")
    parser.add_argument("--profile", required=True, help="the profile the editor was built in")
    parser.add_argument("--controls", action="store_true", help="the hand's selecting and flying alone")
    parser.add_argument("--update", action="store_true", help="rewrite the map and the match from their scripts")
    arguments = parser.parse_args(argv)
    report = Report()
    try:
        with tempfile.TemporaryDirectory(prefix="cy-rts-game-") as scratch_name:
            scratch = Path(scratch_name).resolve()
            editor = built_editor(arguments.profile)
            build_dir = Path(arguments.build_dir or ROOT / "build" / arguments.profile).resolve()
            if arguments.update:
                update(editor, build_dir, scratch, report)
                return 0
            play_through(editor, package.Build.of(build_dir), arguments.controls, scratch, report)
    except (Failed, package.PackageError, package.release.ReleaseError,
            subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
