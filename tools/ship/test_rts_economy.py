#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.rts_game_economy — samples/12-rts played for its economy, by a recorded hand, as it ships.

  1. PACKAGED    the committed world, which smoke.rts_game holds to its script.
  2. GATHERED    workers are sent to gold and to a pile of timber too small for them. They bring what they
                 dig to the keep, and when the pile is gone they go on to the next.
  3. BUILT       a building where units stand is refused, and Escape lets go of it. A storehouse and a
                 barracks are paid for and built, and one there is no wood for is refused.
  4. TRAINED     the barracks makes two soldiers while the game runs, asked for with the key, and an archer,
                 asked for with the button. They come out to where they are sent, and a box and a right click send
                 them on like any other.
  5. KEPT        at every moment looked at, the stock is what there was at first, and what has gone from the
                 sources less what is on somebody's back and what was paid; and nobody is in a building.
  6. HEARD       digging, felling, hammering, a building finished, a unit trained and an order, each at least once.
  7. AS PLAY     the editor's Play mode gives the same digest of every tick, and so does the package a second
                 time, as far as the barracks.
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

import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from authored_level import act_package, floats, packageable, whole  # noqa: E402
from test_rts_game import ARMY, LEVEL, SAMPLE, Game, in_play_mode, place, together  # noqa: E402

HAND = SAMPLE / "play" / "found-a-barracks.input"
#: The frames looked at. In the last one everybody is where they were sent.
REFUSED, UNPAID, BUILT, TRAINED, END = 110, 600, 1320, 2450, 2900
#: How far the package plays it a second time. Play mode plays it a second time to the end.
AGAIN = 1500
FRAMES = (REFUSED, 118, UNPAID, 800, 1000, BUILT, AGAIN, 1800, 2100, TRAINED, END)
#: What the hand asks for, and what the game asks for it: gold, wood. samples/12-rts/project/game/Building.swift.
AT_FIRST = (300, 300)
PRICES = {"Barracks": (100, 150), "Storehouse": (0, 100)}
#: The two soldiers and the archer that the hand trains, in that order.
TRAINED_FOR = ((60, 20), (60, 20), (40, 50))
LABOUR = {"Barracks": 2400, "Storehouse": 1500}
#: What each source of the map holds at first.
SOURCES = {**{f"Gold {number}": 1500 for number in range(1, 5)},
           **{f"Timber {number}": 60 if number in (1, 4) else 600 for number in range(1, 7)}}
#: Half the width and the depth of each building.
HALVES = {"BlueKeep": (4.0, 3.5), "BlueTowerA": (1.3, 1.3), "BlueTowerB": (1.3, 1.3),
          "Barracks_2": (4.2, 3.4), "Storehouse_2": (3.2, 2.7)}
WORKERS = 40
RECRUITS = {"Soldier": 2, "Archer": 1}
#: What a building can take, and how much of that it has when it is founded.
HEALTH, LEAST = 600, 0.1
#: Where the barracks sends them, behind the army.
RALLY = (44.0, 60.0)


@dataclass
class Economy:
    """One moment of the game, read from its state."""

    state: str

    def every(self, export: str) -> list[int]:
        return [int(value) for value in re.findall(rf"^export {re.escape(export)} (-?\d+)$", self.state,
                                                   re.MULTILINE)]

    def one(self, export: str) -> int:
        return whole(self.state, f"export Commander.{export}")

    def healths(self) -> list[int]:
        """Of everybody who is armed, in the order that they were."""
        return self.every_line(r"^combat \d+ side \d+ health (\d+)")

    def every_line(self, pattern: str) -> list[int]:
        return [int(value) for value in re.findall(pattern, self.state, re.MULTILINE)]

    def has(self, node: str) -> bool:
        return re.search(rf"^node {re.escape(node)} [0-9a-f]{{8}} ", self.state, re.MULTILINE) is not None

    def named(self, kind: str) -> dict[str, tuple[float, float]]:
        """Where each of `kind` is, those of the map and those made since."""
        names = re.findall(rf"^node ({kind}(?: \d{{1,3}})?(?:_\d+)?) (?:[0-9a-f]{{8}} ?)+$", self.state,
                           re.MULTILINE)
        return {name: place(self.state, name) for name in names}

    def left(self) -> dict[str, int]:
        """What each source still holds; one that is gone holds nothing."""
        here = [name for name in SOURCES if self.has(name)]
        return {**dict.fromkeys(SOURCES, 0), **dict(zip(here, self.every("Source.amount"), strict=True))}

    def paid(self) -> tuple[int, int]:
        asked = sum(self.every("Building.queued")) + sum(self.every("Building.trained"))
        spent = [*TRAINED_FOR[:asked]] + [PRICES[name] for name in PRICES if self.has(f"{name}_2")]
        return sum(price[0] for price in spent), sum(price[1] for price in spent)

    def balances(self) -> None:
        """Every piece is in the ground, on a back, in the stock or spent. Not one more or less."""
        left, paid = self.left(), self.paid()
        for index, (goods, source) in enumerate((("gold", "Gold"), ("wood", "Timber"))):
            dug = sum(SOURCES[name] - left[name] for name in SOURCES if name.startswith(source))
            carried = sum(self.every(f"Worker.{goods}"))
            due = AT_FIRST[index] + dug - carried - paid[index]
            expect(self.one(goods) == due,
                   f"{self.one(goods)} {goods} in stock, not {due}: {dug} dug, {carried} carried, "
                   f"{paid[index]} paid")

    def nobody_in_a_building(self) -> None:
        buildings = {name: (place(self.state, name), half) for name, half in HALVES.items() if self.has(name)}
        for unit, at in {**self.named("Soldier"), **self.named("Archer"), **self.named("Worker")}.items():
            within = [name for name, (middle, half) in buildings.items()
                      if abs(at[0] - middle[0]) < half[0] and abs(at[1] - middle[1]) < half[1]]
            expect(not within, f"{unit} is in {within}")


def act_gathered(seen: dict[int, Economy], report: Report) -> None:
    end = seen[END]
    left = end.left()
    expect(left["Gold 1"] < SOURCES["Gold 1"], "nobody dug the gold")
    expect(not end.has("Timber 1") and left["Timber 2"] < SOURCES["Timber 2"],
           f"the small pile was not worked out, or nobody went on to the next: {left}")
    banked = sum(end.every("Worker.banked"))
    expect(banked > sum(seen[UNPAID].every("Worker.banked")) > 0, "nobody banked anything")
    report.did("gold and timber are dug and banked, and when a pile is gone the next is dug",
               f"{banked} banked by frame {END}")


def act_built(seen: dict[int, Economy], report: Report) -> None:
    refused, let_go, unpaid, built, end = (seen[frame] for frame in (REFUSED, 118, UNPAID, BUILT, END))
    expect((refused.one("told"), refused.one("site"), refused.one("buildings")) == (1, 1, 3),
           "a barracks where the workers stand was not refused in words and in red")
    expect(let_go.one("site") == 0 and let_go.state.startswith("ticks 118 "),
           "Escape did not let go of the building, or paused the game")
    expect((unpaid.one("told"), unpaid.one("buildings")) == (2, 5),
           "the third building was not refused for its price")
    # Those of the map come first, then the storehouse, which was placed first. Its builders were called to
    # the barracks before it was done.
    labour = [state.every("Building.built")[-2:] for state in (unpaid, built, end)]
    done = [[now == LABOUR[name] for now, name in zip(both, ("Storehouse", "Barracks"), strict=True)]
            for both in labour]
    expect(done == [[False, False], [False, True], [True, True]],
           f"the labour in the storehouse and the barracks went {labour}")
    for frame in (UNPAID, 800, 1000, BUILT):
        # Armed after everybody of the map, and before the recruits.
        both = seen[frame].healths()[-2:]
        due = [int(HEALTH * (LEAST + (1 - LEAST) * now / LABOUR[name]))
               for now, name in zip(seen[frame].every("Building.built")[-2:], ("Storehouse", "Barracks"), strict=True)]
        expect(all(abs(has - should) <= 1 for has, should in zip(both, due, strict=True)),
               f"at frame {frame} the two buildings have {both} health, not {due}")
    report.did("a building is refused where units stand and where it cannot be paid for, and built elsewhere")


def act_trained(seen: dict[int, Economy], report: Report) -> None:
    before, trained, end = (seen[frame] for frame in (BUILT, TRAINED, END))
    expect((before.one("soldiers"), trained.one("soldiers")) == (ARMY, ARMY + sum(RECRUITS.values())),
           f"{trained.one('soldiers') - before.one('soldiers')} soldiers came out, not {RECRUITS}")
    old = {**before.named("Soldier"), **before.named("Archer")}
    everybody = {**end.named("Soldier"), **end.named("Archer")}
    recruits = {name: at for name, at in everybody.items() if name not in old}
    trades = {trade: sum(name.startswith(trade) for name in recruits) for trade in RECRUITS}
    counts = {name: end.one(name) for name in ("selected", "arrived", "workers")}
    expect(trades == RECRUITS
           and counts == {"selected": len(recruits), "arrived": len(recruits), "workers": WORKERS},
           f"the recruits {recruits}, and {counts}")
    gathered = {**trained.named("Soldier"), **trained.named("Archer")}
    adrift = {name: gathered[name] for name in recruits if math.dist(gathered[name], RALLY) > 5}
    expect(not adrift, f"recruits who did not get to {RALLY}: {adrift}")
    banner = place(end.state, "Banner")
    farthest = max(math.dist(at, banner) for at in recruits.values())
    expect(farthest < 4, f"a recruit stopped {farthest:.1f} m from where it was sent")
    height = floats(end.state, f"node {min(recruits)}")[1]
    report.did("the barracks trains two soldiers and an archer while the game runs, and they are selected and sent like the rest",
               f"{farthest:.1f} m from the banner at most, at height {height:.1f}")


def act_heard(end: Economy, report: Report) -> None:
    kinds = ("digs", "chops", "hammers", "finished", "trained", "orders")
    counts = {kind: whole(end.state, f"export Soundscape.{kind}") for kind in kinds}
    expect(all(counts.values()), f"of the work was heard: {counts}")
    report.did("the work is heard", ", ".join(f"{count} {kind}" for kind, count in counts.items()))


def act_kept(seen: dict[int, Economy], report: Report) -> None:
    for frame, economy in seen.items():
        try:
            economy.balances()
            economy.nobody_in_a_building()
        except Failed as failure:
            raise Failed(f"at frame {frame}: {failure}") from failure
    report.did("the stock is what was dug less what is carried and paid, and nobody is in a building",
               f"looked at frames {', '.join(map(str, seen))}")


def play_through(build: package.Build, scratch: Path, report: Report) -> None:
    world = packageable(build, package.AuthoredWorld(LEVEL.sample, LEVEL.export), scratch, report)
    game = Game(act_package(build, world, scratch, report), scratch)
    # Looked at in one play: an unoptimised build plays too slowly for one to each look.
    (_, _, states), (again, _), reference = together(
        lambda: game.watched("watched", HAND, END, FRAMES), lambda: game.play("again", HAND, AGAIN),
        lambda: in_play_mode(build, world, scratch, END, HAND))
    seen = {frame: Economy(state) for frame, state in zip(FRAMES, states)}
    act_gathered(seen, report)
    act_built(seen, report)
    act_trained(seen, report)
    act_kept(seen, report)
    act_heard(seen[END], report)
    expect(again == seen[AGAIN].state, "the same hand gave two different runs")
    expect(reference == seen[END].state, "the package and Play mode differ")
    report.did("the same hand gives the same digest twice, and in the editor's Play mode to the end",
               reference.splitlines()[0])


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", required=True)
    arguments = parser.parse_args(argv)
    report = Report()
    try:
        with tempfile.TemporaryDirectory(prefix="cy-rts-economy-") as scratch:
            play_through(package.Build.of(Path(arguments.build_dir).resolve()), Path(scratch).resolve(), report)
    except (Failed, package.PackageError, package.release.ReleaseError,
            subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
