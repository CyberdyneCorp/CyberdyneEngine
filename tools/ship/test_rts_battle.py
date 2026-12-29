#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.rts_game_battle — samples/12-rts played for its battle, by a recorded hand, as it ships.

  1. PACKAGED    the committed world, which smoke.rts_game holds to its script.
  2. FOUGHT      the whole army is sent to attack the red base. Its soldiers, archers and towers defend it,
                 and some of the army fall. Whoever is dead is gone from the world. Arrows are in the air.
  3. RAZED       everybody is sent at the keep. It falls, and those who felled it go on by themselves to the
                 towers beside it, which fall too, and what is built on them with them.
  4. OPENED      the army is sent on, and walks through where the keep stood. Hold, and everybody
                 stands, with an enemy in sight.
  5. AS PLAY     the editor's Play mode gives the same digest of every tick, and so does the package a second
                 time, as far as the middle of the fight.
"""

from __future__ import annotations

import argparse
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
from authored_level import act_package, packageable, whole  # noqa: E402
from test_rts_game import ARMY, LEVEL, SAMPLE, Game, in_play_mode, place, together  # noqa: E402

HAND = SAMPLE / "play" / "storm-the-keep.input"
#: The frames looked at: in the middle of the fight, before the keep falls, with it won, and twice after everybody was
#: told to hold.
START, FIGHT, SENT, WON, STOPPED, END = 60, 1500, 2800, 3510, 3720, 3780
#: And again and again while buildings fall, and while the army is on its way over the ruin. When that is differs from
#: one kind of processor to the next: the first tower falls some 100 frames after the keep, at 3040 to 3310.
FALLING, WALKING = range(2900, 3200, 20), range(3560, 3700, 40)
FRAMES = (START, FIGHT, FIGHT + 1, SENT, *FALLING, WON, WON + 1, *WALKING, STOPPED, END - 1, END)
#: Who guards the red base, and what stands in it.
GARRISON = {"Red Soldier": 48, "Red Archer": 24}
RED_BUILDINGS = {"RedKeep": "RedRoof", "RedTowerA": "RedCapA", "RedTowerB": "RedCapB"}
#: What nobody was sent at, a barracks and a storehouse: it may stand or have fallen.
SPARED = 2
#: The least and the most of the army that may fall: a fight, and one it wins.
LOSSES = range(1, 60)
#: The keep that falls, a little within its walls.
KEEP, HALF = (81.0, 15.0), (3.5, 3.0)


@dataclass
class Battle:
    """One moment of the game, read from its state."""

    state: str

    def named(self, *kinds: str) -> dict[str, tuple[float, float]]:
        names = re.findall(rf"^node ((?:{'|'.join(kinds)})(?: \d{{1,3}})?) (?:[0-9a-f]{{8}} ?)+$", self.state,
                           re.MULTILINE)
        return {name: place(self.state, name) for name in names}

    def army(self) -> dict[str, tuple[float, float]]:
        return self.named("Soldier", "Archer")

    def garrison(self) -> dict[str, tuple[float, float]]:
        return self.named(*GARRISON)

    def standing(self) -> set[str]:
        """Red's buildings, and what is built on them."""
        return {name for pair in RED_BUILDINGS.items() for name in pair
                if re.search(rf"^node {name} [0-9a-f]{{8}} ", self.state, re.MULTILINE)}

    def health(self, side: int) -> list[int]:
        """Of everyone who fights on `side`, and of its buildings."""
        return [int(value) for value in re.findall(rf"^combat \d+ side {side} health (\d+)", self.state,
                                                   re.MULTILINE)]

    def dead(self) -> set[str]:
        return set(re.findall(r"^combat (\d+) side \d+ health 0\b", self.state, re.MULTILINE))

    def arrows(self) -> int:
        return int(re.search(r"^shots (\d+) [0-9a-f]{16}$", self.state, re.MULTILINE).group(1))

    def one(self, export: str) -> int:
        return whole(self.state, f"export Commander.{export}")


def act_fought(seen: dict[int, Battle], report: Report) -> None:
    start, fight, won = (seen[frame] for frame in (START, FIGHT, WON))
    expect(len(start.army()) == ARMY and len(start.garrison()) == sum(GARRISON.values()),
           f"{len(start.army())} against {len(start.garrison())} at first")
    expect(sum(fight.health(0)) < sum(start.health(0)) and sum(fight.health(1)) < sum(start.health(1)),
           "nobody was hurt in the middle of the fight")
    expect(not won.garrison() and len(won.health(1)) <= SPARED, f"still there: {sorted(won.garrison())}")
    expect(fight.arrows() > 0 and start.arrows() == 0, f"{fight.arrows()} arrows in the air in the fight")
    lost = ARMY - len(won.army())
    expect(lost in LOSSES, f"{lost} of the army fell")
    expect((won.one("lost"), won.one("soldiers")) == (lost, ARMY - lost),
           f"the screen says {won.one('lost')} fell of whom {lost} did")
    # Whoever falls in a step buries themselves in the next.
    for frame in (FIGHT, WON, END - 1):
        expect(not seen[frame].dead() & seen[frame + 1].dead(), f"somebody dead is still in the world at {frame + 1}")
    report.did("the army fights its way to the red base, and the garrison and its towers fight back",
               f"{sum(GARRISON.values())} of theirs and {lost} of ours fell")


def act_razed(seen: dict[int, Battle], report: Report) -> None:
    everything = {name for pair in RED_BUILDINGS.items() for name in pair}
    expect(seen[START].standing() == everything, f"at first there are {seen[START].standing()}")
    expect("RedKeep" in seen[SENT].standing(), "the keep fell before anybody was sent at it")
    towers = {name for name in everything if "Tower" in name or "Cap" in name}
    felled = next((frame for frame in FALLING if "RedKeep" not in seen[frame].standing()), None)
    expect(felled is not None, f"the keep stands at frame {FALLING[-1]}")
    expect(seen[felled].standing() == towers,
           f"with the keep just down, at frame {felled}, there stand {seen[felled].standing()}")
    expect(not seen[WON].standing(), f"still standing: {seen[WON].standing()}")
    heard = whole(seen[WON].state, "export Soundscape.razed")
    expect(0 < heard <= len(RED_BUILDINGS) + SPARED, f"{heard} buildings were heard to fall")
    report.did("the keep falls, and who felled it goes on to the towers, with what is built on them",
               f"the keep by frame {felled}")


def act_opened(seen: dict[int, Battle], report: Report) -> None:
    def in_the_ruin(battle: Battle) -> int:
        return sum(abs(x - KEEP[0]) < HALF[0] and abs(z - KEEP[1]) < HALF[1]
                   for x, z in battle.army().values())

    expect(in_the_ruin(seen[FIGHT]) == 0, "somebody was in the keep while it stood")
    through = max(in_the_ruin(seen[frame]) for frame in WALKING)
    expect(through > 5, f"{through} of the army were where the keep stood, and the way led there")
    report.did("the army walks through where the keep stood", f"{through} at once")
    expect(seen[STOPPED].army() == seen[END].army(), "somebody walked on after they were told to hold")
    expect(seen[WALKING[-1]].army() != seen[STOPPED].army(), "nobody was walking")
    report.did("told to hold, everybody stands")


def play_through(build: package.Build, scratch: Path, report: Report) -> None:
    world = packageable(build, package.AuthoredWorld(LEVEL.sample, LEVEL.export), scratch, report)
    game = Game(act_package(build, world, scratch, report), scratch)
    # Looked at in one play: an unoptimised build plays too slowly for one to each look.
    (_, _, states), (again, _), reference = together(
        lambda: game.watched("watched", HAND, END, FRAMES), lambda: game.play("again", HAND, FIGHT),
        lambda: in_play_mode(build, world, scratch, END, HAND))
    seen = {frame: Battle(state) for frame, state in zip(FRAMES, states)}
    act_fought(seen, report)
    act_razed(seen, report)
    act_opened(seen, report)
    expect(again == seen[FIGHT].state, "the same hand gave two different runs")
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
        with tempfile.TemporaryDirectory(prefix="cy-rts-battle-") as scratch:
            play_through(package.Build.of(Path(arguments.build_dir).resolve()), Path(scratch).resolve(), report)
    except (Failed, package.PackageError, package.release.ReleaseError,
            subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
