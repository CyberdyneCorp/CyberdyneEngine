#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.rts_match — samples/12-rts's match, worlds/match.cyworld, against its opponent and to its end.

  1. AUTHORED    the match is made from the map's one script, and what is committed is what that gives, the
                 baked navigation too.
  2. LOST        packaged and played by a hand that only picks how good the opponent is. The opponent gathers,
                 builds, trains, scouts, comes and razes the base: the screen says so, and Play again begins the
                 match again, which goes as the first did. Quit ends the package.
  3. COUNTED     everything the opponent has was dug by its workers, at the player's prices.
  4. AS PLAY     the editor's Play mode gives the same world at every tick, over the restart. Quit does not end it.
  5. BY THE FOG  nothing is built out of sight, and who is sent at somebody goes no further than where they were
                 last seen.

`smoke.rts_duel` (`--duel`): opponent against opponent, for several seeds and tempers, each to an end within a set
number of ticks, and won on the screen where the blue side, the player's, is the better one. An unoptimised build
plays two that are soon over, and only an optimised one those between equals.

`smoke.rts_fair_play` (`--fair`): the opponent decides the same, order for order, wherever the player's units
stand and however many they are, until it sees one of them; and it is quite another match after that. They stand: all
who walk share the steps' time for finding ways, so one who sets off can have another do so a step later, whoever it is.
"""

from __future__ import annotations

import argparse
import math
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))
sys.path.insert(0, str(ROOT / "tools" / "content"))

import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from authored_level import (  # noqa: E402
    act_author, act_current, act_package, packageable, play_reference, played, tool)
from make_rts_match import Player, Setup, match  # noqa: E402
from test_packaged_world import built_editor, run  # noqa: E402
from test_rts_game import MATCH, Game, place, together  # noqa: E402

EASY, NORMAL, HARD = range(3)
#: `Match.winner`, and what `Match.shown` calls it for the player of the blue side.
BLUE, RED = 1, 2
VICTORY, DEFEAT, DRAW = 1, 2, 3
#: A few soldiers and a crowd of them, as columns and rows of which the first is only a pattern.
FEW, MANY = (5, 1), (8, 5)

#: Where the buttons are in the picture.
LEVEL_HARD, AGAIN, QUIT, MIDDLE = (1192, 40), (522, 473), (758, 473), (640, 360)
#: How far the match after the restart is played, and about how many ticks of that go by before it begins.
AFTER, LAG = 900, range(3, 9)
#: Frames from one click to the next where there are two.
REFUSED = 20
#: Ticks into a match at which the opponent has a barracks and a few more workers.
COUNTED = 1000


@dataclass(frozen=True)
class Course:
    """A match that the player loses, and by when. It ends well before the hand clicks."""

    setup: Setup
    click: int


#: An unoptimised build plays the short one, in which the opponent begins with a crowd.
SHORT = Course(Setup(red=Player(NORMAL, 1), soldiers=(FEW, MANY)), 4800)
WHOLE = Course(Setup(), 17_000)


@dataclass
class Moment:
    """One moment of a match, read from its state."""

    state: str

    def every(self, export: str) -> list[int]:
        return [int(value) for value in re.findall(rf"^export {re.escape(export)} (-?\d+)$", self.state,
                                                   re.MULTILINE)]

    def one(self, export: str) -> int:
        values = self.every(export)
        expect(len(values) == 1, f"{len(values)} exports are called {export}")
        return values[0]

    def named(self, kind: str) -> list[str]:
        """Those of `kind` that were made since the match began."""
        return re.findall(rf"^node ({kind}_\d+) (?:[0-9a-f]{{8}} ?)+$", self.state, re.MULTILINE)

    @property
    def tick(self) -> int:
        return int(re.match(r"ticks (\d+) digest", self.state).group(1))

    @property
    def world(self) -> list[str]:
        """Everything but the digest, which holds how it came to this too."""
        return self.state.splitlines()[1:]

    def result(self) -> tuple[int, int, int]:
        return self.one("Match.winner"), self.one("Match.ended"), self.one("Match.shown")


class Matches:
    """Matches that only a test plays, in the editor's Play mode without the editor."""

    def __init__(self, editor: Path, build: package.Build, scratch: Path, report: Report) -> None:
        self.editor, self.build, self.scratch, self.report = editor, build, scratch, report
        self.module: Path | None = None

    def compile(self, world: package.AuthoredWorld) -> None:
        """The project's module, as packaging compiles it and to the same place."""
        work = self.build.directory / "world-module"
        made = run([sys.executable, ROOT / "bindings" / "swift" / "tools" / "cy_swift_module.py", "--work", work,
                    "--out", work / "out", "--generation", f"0={world.project / 'game'}", "--configuration",
                    "release", "--static-stdlib"], self.scratch)
        expect(made.returncode == 0, f"the game does not compile:\n{made.stdout[-1500:]}{made.stderr[-1500:]}")

    def world(self, name: str, setup: Setup) -> package.AuthoredWorld:
        apart = self.scratch / name
        apart.mkdir()
        record = (MATCH.sample / "match-navigation.cyscript").read_text()
        return act_author(MATCH, self.editor, self.build.directory, apart, Report(), match(setup) + record)

    def play(self, name: str, world: package.AuthoredWorld, frames: int, hand: list[str] | None = None,
             at: tuple[int, ...] = ()) -> list[Moment]:
        """The moments `at`, and the last one."""
        script = None
        if hand is not None:
            script = self.scratch / f"{name}.input"
            script.write_text("\n".join(hand) + "\n")
        looks = ["--state-at", ",".join(map(str, at))] if at else []
        module = self.build.directory / "world-module" / "out" / package.MODULE
        end, _ = played([play_reference(self.build), "--source", world.export, "--project", world.project,
                         "--module", module, *looks], self.scratch, name, script, frames=frames)
        return [Moment((self.scratch / f"{name}.state.{tick}").read_text()) for tick in at] + [Moment(end)]


def click(frame: int, at: tuple[int, int], button: str = "left") -> list[str]:
    return [f"{frame} mouse to {at[0]} {at[1]}", f"{frame + 1} mouse {button} down", f"{frame + 3} mouse {button} up"]


# --- smoke.rts_match ---------------------------------------------------------------------------------


def act_made(editor: Path, build: package.Build, scratch: Path, report: Report) -> package.AuthoredWorld:
    made = run([sys.executable, ROOT / "tools" / "content" / "make_rts_match.py", "--check"], scratch)
    expect(made.returncode == 0, made.stderr)
    world = act_author(MATCH, editor, build.directory, scratch, report)
    act_current(MATCH, world, report)
    project = scratch / "baked"
    (project / "navigation").mkdir(parents=True)
    baked = run([tool(build.directory, "cy_world_cook"), "--bake-navigation", world.export, world.project], scratch)
    expect(baked.returncode == 0, f"the match was not baked: {baked.stderr}")
    record = (MATCH.sample / "match-navigation.cyscript").read_text()
    fingerprint = re.search(r"source_fingerprint=(-?\d+)", baked.stdout).group(1)
    expect(f"field=source_fingerprint value={fingerprint}\n" in record,
           "the match's navigation is not its script's; run `just author-rts`")
    report.did("the match's navigation is baked from its script")
    return world


def hand_of(frame: int, *buttons: tuple[int, int]) -> list[str]:
    """Picks the hardest opponent, and from `frame` on clicks each of `buttons`, REFUSED frames apart."""
    clicks = [line for number, at in enumerate(buttons) for line in click(frame + number * REFUSED, at)]
    away = frame + (len(buttons) - 1) * REFUSED + 5
    return [*click(5, LEVEL_HARD), f"12 mouse to {MIDDLE[0]} {MIDDLE[1]}", *clicks,
            f"{away} mouse to {MIDDLE[0]} {MIDDLE[1]}"]


def act_lost(game: Game, course: Course, as_play, report: Report) -> list[Moment]:
    """`as_play` is the editor's Play mode, for a hand, so many frames and the moments to look at. Gives the
    match early and when it is over."""
    again, leave = game.scratch / "again.input", game.scratch / "leave.input"
    again.write_text("\n".join(hand_of(course.click, AGAIN)) + "\n")
    leave.write_text("\n".join(hand_of(course.click, QUIT)) + "\n")
    end = course.click + AFTER
    early = tuple(AFTER - lag for lag in LAG)
    looks = (*sorted(early), COUNTED, course.click)
    # In Play it clicks Quit first, which says why not and moves nothing, and so is REFUSED frames behind.
    (last, said, seen), (left, _, (twice,)), (played_once, played_on) = together(
        lambda: game.watched("again", again, end, looks), lambda: game.watched("leave", leave, end, (course.click,)),
        lambda: as_play(hand_of(course.click, QUIT, AGAIN), end + REFUSED, (course.click,)))
    moments = {tick: Moment(state) for tick, state in zip(looks, seen)}
    lost, second = moments[course.click], Moment(last)
    winner, ended, shown = lost.result()
    expect((winner, shown) == (RED, DEFEAT), f"at tick {course.click} the match is {lost.result()}")
    expect(COUNTED < ended < course.click, f"the match ended at tick {ended}")
    expect(" relative_mouse=0 " in said, "the game took the cursor")
    report.did("the opponent wins against a player who does nothing, and the screen says so", f"at tick {ended}")

    expect(second.tick in early, f"{second.tick} ticks after the restart, not one of {early}")
    first = moments[second.tick]
    expect(second.result() == (0, 0, 0) and second.one("Opponent.level") == HARD,
           "the match after the restart does not go on, or against another opponent")
    differs = next((pair for pair in zip(first.world, second.world) if pair[0] != pair[1]), None)
    expect(first.world == second.world, f"the second match is not the first: {differs}")
    report.did("Play again begins the match again, and it goes as the first did",
               f"{len(first.world)} values the same at tick {second.tick}")

    gone = Moment(left)
    expect(course.click < gone.tick < course.click + 12, f"Quit ended the game at tick {gone.tick}")
    report.did("Quit ends the package")
    expect(twice == lost.state, "the package played the same match twice, and not the same way")
    for name, ours, theirs in (("in the first match", lost.state, played_once.state),
                               ("after the restart", last, played_on.state)):
        differs = next((pair for pair in zip(ours.splitlines(), theirs.splitlines()) if pair[0] != pair[1]), None)
        expect(ours == theirs, f"the package and Play mode differ {name}, first at {differs}")
    report.did("the same hand gives the same digest twice, and in the editor's Play mode, which Quit does not end",
               f"{lost.state.splitlines()[0]}, then {last.splitlines()[0]}")
    return [moments[COUNTED], lost]


#: What a unit and a building cost, in gold and wood: samples/12-rts/project/game/Building.swift.
WORKER, SOLDIER, ARCHER = (50, 0), (60, 20), (40, 50)
BARRACKS, STOREHOUSE = (100, 150), (0, 100)
AT_FIRST = (300, 300)
SOURCES = {"gold": 4 * 6000, "wood": 2 * 1200 + 4 * 4000}


def act_counted(moments: list[Moment], report: Report) -> None:
    """The blue side does nothing, so all that is gone from the ground was dug by the red one."""
    for now in moments:
        left = dict.fromkeys(SOURCES, 0)
        for goods, amount in zip(["gold"] * 4 + ["wood"] * 6, now.every("Source.amount"), strict=True):
            left[goods] += amount
        ordered = [trained + queued for side, trained, queued
                   in zip(now.every("Building.side"), now.every("Building.trained"), now.every("Building.queued"))
                   if side == 1]
        bought = [(WORKER, ordered[0]), (BARRACKS, len(now.named("Red Barracks"))),
                  (STOREHOUSE, len(now.named("Red Storehouse")))]
        due = [AT_FIRST[index] + SOURCES[goods] - left[goods] - sum(now.every(f"Worker.{goods}"))
               - sum(price[index] * many for price, many in bought) for index, goods in enumerate(SOURCES)]
        has = [now.one("Opponent.gold"), now.one("Opponent.wood")]
        # Who of those that the barracks trained was a soldier and who an archer, the state does not say of the fallen.
        army = sum(ordered[1:])
        splits = [[due[goods] - (army - archers) * SOLDIER[goods] - archers * ARCHER[goods] for goods in range(2)]
                  for archers in range(army + 1)]
        expect(has in splits, f"at tick {now.tick} the opponent has {has}, and by what was dug and bought it should be "
               f"one of {splits}")
    expect(ordered[0] > 0 and army > 0, "the opponent trained nobody")
    report.did("everything the opponent has was dug by its workers and paid for at the player's prices",
               f"{ordered[0]} workers and {army} soldiers by tick {now.tick}, {has[0]} gold and {has[1]} wood left")


def act_by_the_fog(matches: Matches, world: package.AuthoredWorld, report: Report) -> None:
    # On both, a barracks could stand. On one of them the player sees the ground.
    dark, seen = (1000, 330), (702, 262)
    site = ["5 mouse to 560 500", "6 mouse left down", "9 mouse to 645 595", "11 mouse left up",
            f"14 mouse to {dark[0]} {dark[1]}", "15 key b down", "16 key b up", *click(20, dark), *click(30, seen)]
    refused, built = matches.play("site", world, 50, site, (28,))
    expect((refused.one("Commander.site"), refused.one("Commander.told"), refused.one("Commander.buildings"))
           == (1, 1, 3), "a barracks was allowed where nobody sees the ground")
    expect((built.one("Commander.buildings"), built.one("Commander.gold")) == (4, 200),
           "a barracks was not allowed on open ground in sight")
    report.did("a building is refused where its side sees nothing, and paid for where it does")

    # Red workers stand in sight of the blue towers and go home, faster than the soldiers sent at one of them.
    chase = matches.world("chase", Setup(soldiers=(FEW, (1, 1)), aside=((0, 0), (37, -59.5))))
    hand = ["1 mouse to 846 290", "2 key f down", "3 key f up", "6 mouse right down", "8 mouse right up"]
    *way, end = matches.play("chased", chase, 1800, hand, (900, 1200))
    expect(all(re.search(rf"^node Soldier {number} ", end.state, re.MULTILINE) for number in range(2, 6)),
           "those who lost sight of the worker followed it to where they fell")
    where = [[place(moment.state, f"Soldier {number}") for number in range(2, 6)] for moment in (*way, end)]
    expect(min(math.dist((24, 74), at) for at in where[0]) > 10, f"nobody went after the worker: {where[0]}")
    expect(max(math.dist(before, after) for before, after in zip(where[1], where[2])) < 1,
           f"those who lost sight of the worker still follow it: {where}")
    home = min(math.dist((81, 15), at) for at in where[2])
    expect(home > 25, f"those who lost sight of the worker followed it home, to {home:.0f} m from the keep")
    report.did("who is sent at somebody stops where they were last seen", f"{home:.0f} m from the red keep")


def play_match(matches: Matches, report: Report) -> None:
    build, scratch = matches.build, matches.scratch
    committed = act_made(matches.editor, build, scratch, report)
    course = SHORT if build.profile == "debug" else WHOLE
    world = committed if course is WHOLE else matches.world("short", course.setup)
    world = packageable(build, world, scratch, report)
    game = Game(act_package(build, world, scratch, report), scratch)
    act_counted(act_lost(game, course, lambda hand, frames, at: matches.play("as-play", world, frames, hand, at),
                         report), report)
    act_by_the_fog(matches, committed, report)


# --- smoke.rts_duel ----------------------------------------------------------------------------------

#: Matches in which one side begins with a crowd and plays well: who wins is known, and soon.
UNEVEN = {
    "blue-over-easy": Setup(Player(HARD, 1), Player(EASY, 5), soldiers=(MANY, FEW)),
    "blue-over-normal": Setup(Player(HARD, 2), Player(NORMAL, 6), soldiers=(MANY, FEW)),
    "red-over-easy": Setup(Player(EASY, 5), Player(HARD, 1), soldiers=(FEW, MANY)),
    "red-over-normal": Setup(Player(NORMAL, 6), Player(HARD, 2), soldiers=(FEW, MANY)),
}
#: Matches between equals from the committed start: anybody's, and long.
EVEN = {f"even-{blue}-{red}": Setup(Player(NORMAL, blue), Player(NORMAL, red))
        for blue, red in ((4, 5), (7, 1), (5, 3))}
#: Next to nothing in the ground: once they have spent what they began with, nobody can win any more.
BARREN = "barren"
#: The ticks each must end within. Of 61 between equals that somebody won, the longest took 39,109:
#: the change's evidence/fairness.txt.
UNEVEN_WITHIN, BARREN_WITHIN, EVEN_WITHIN = 7000, 20_000, 45_000
#: Those that an unoptimised build plays.
SOON = ("blue-over-easy", "red-over-normal")


def play_duels(matches: Matches, report: Report) -> None:
    if matches.build.profile == "debug":
        duels = {name: (UNEVEN[name], UNEVEN_WITHIN) for name in SOON}
    else:
        duels = {name: (setup, UNEVEN_WITHIN) for name, setup in UNEVEN.items()}
        duels |= {name: (setup, EVEN_WITHIN) for name, setup in EVEN.items()}
    duels[BARREN] = (Setup(Player(NORMAL, 2), Player(NORMAL, 6), barren=True), BARREN_WITHIN)
    worlds = {name: matches.world(name, setup) for name, (setup, _) in duels.items()}
    matches.compile(next(iter(worlds.values())))
    ends = together(*(lambda name=name, within=within: matches.play(f"{name}-played", worlds[name], within)[-1]
                      for name, (_, within) in duels.items()))
    *ends, spent = ends
    winner, ended, shown = spent.result()
    expect((winner, shown) == (DRAW, DRAW), f"nobody can win, and the match says {winner} and the screen {shown}")
    for keep in ("BlueKeep", "RedKeep"):
        expect(re.search(rf"^node {keep} ", spent.state, re.MULTILINE), f"{keep} fell: that is no draw for want of gold")
    report.did("with nothing left to gather and nobody left to fight, it is a draw", f"tick {ended} of {BARREN_WITHIN}")
    del duels[BARREN]
    for (name, (_, within)), end in zip(duels.items(), ends):
        winner, ended, shown = end.result()
        expect(winner in (BLUE, RED), f"{name}: no end within {within} ticks")
        if name in UNEVEN:
            expect(winner == (BLUE if name.startswith("blue") else RED), f"{name}: the weaker side won")
        expect(shown == {BLUE: VICTORY, RED: DEFEAT}[winner], f"{name}: the screen shows {shown}")
        loser = "RedKeep" if winner == BLUE else "BlueKeep"
        expect(not re.search(rf"^node {loser} ", end.state, re.MULTILINE), f"{name}: the loser's keep stands")
        report.did(f"{name} comes to an end", f"{('blue', 'red')[winner - 1]} at tick {ended} of {within}")
    left = max(end.one("Match.left") for end in ends)
    expect(left > 0, "every loser had lost all it had: whether a storehouse or a tower counts is not to be seen")
    report.did("a side is out without a keep and a barracks, whatever else it has", f"one had {left} buildings left")


# --- smoke.rts_fair_play -----------------------------------------------------------------------------

#: Where the player's units stand and how many there are, none of which the opponent can know.
ELSEWHERE = {
    "as they are": Setup(),
    "nearer": Setup(aside=((9, -9), (0, 0))),
    "further": Setup(aside=((-8, 2), (0, 0))),
    "a crowd": Setup(soldiers=(MANY, FEW)),
}
LOOKS = tuple(range(20, 1201, 20))
#: When what they have seen of each other has long made a difference.
LATER = 3000
#: How long nobody has met in each, at least. The opponent has given orders by then.
APART, GIVEN = 400, 12


def decisions(moment: Moment, side: int) -> tuple[int, ...]:
    """Everything the opponent of `side` decided and what follows from its own side."""
    here = moment.every("Opponent.side").index(side)
    return tuple(moment.every(f"Opponent.{name}")[here]
                 for name in ("thoughts", "orders", "trace", "posture", "workers", "soldiers"))


def play_fair(matches: Matches, report: Report) -> None:
    worlds = {name: matches.world(f"fair-{index}", setup)
              for index, (name, setup) in enumerate(ELSEWHERE.items())}
    matches.compile(next(iter(worlds.values())))
    runs = together(*(lambda index=index, world=world: matches.play(f"fair-run-{index}", world, LATER, None,
                                                                    LOOKS)
                      for index, world in enumerate(worlds.values())))
    met = [end.every("Opponent.met")[end.every("Opponent.side").index(1)] or LOOKS[-1] for *_, end in runs]
    apart = min(met)
    expect(apart >= APART, f"they met at {met}: too soon to say anything")
    blind = [index for index, tick in enumerate(LOOKS) if tick < apart]
    for name, moments in zip(ELSEWHERE, runs):
        for index in blind:
            expect(decisions(moments[index], 1) == decisions(runs[0][index], 1),
                   f"at tick {LOOKS[index]}, before it has seen anybody, the opponent decides otherwise with the "
                   f"player's units {name}: {decisions(moments[index], 1)}, not {decisions(runs[0][index], 1)}")
    given = decisions(runs[0][blind[-1]], 1)[1]
    expect(given >= GIVEN, f"the opponent gave only {given} orders before it saw anybody")
    report.did("the opponent decides the same wherever the player's units are and however many, until it sees one",
               f"{given} orders in the {LOOKS[blind[-1]]} ticks before that, {len(ELSEWHERE)} matches")
    last = {decisions(moments[-1], 1)[2] for moments in runs}
    expect(len(last) > 1, "what it sees makes no difference to it either")
    report.did("and otherwise from then on", f"{len(last)} different games of the opponent at tick {LATER}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--profile", required=True, help="the profile the editor was built in")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--duel", dest="play", action="store_const", const=play_duels, default=play_match)
    mode.add_argument("--fair", dest="play", action="store_const", const=play_fair)
    arguments = parser.parse_args(argv)
    report = Report()
    try:
        with tempfile.TemporaryDirectory(prefix="cy-rts-match-") as scratch_name:
            build = package.Build.of(Path(arguments.build_dir).resolve())
            arguments.play(Matches(built_editor(arguments.profile), build, Path(scratch_name).resolve(), report), report)
    except (Failed, package.PackageError, package.release.ReleaseError, subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
