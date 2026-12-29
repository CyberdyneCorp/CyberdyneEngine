#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.rts_sound — what samples/12-rts lets the player hear, as it ships.

  1. PACKAGED    the committed ridge, which smoke.rts_game holds to its script, with its sounds.
  2. HEARD       the recorded hands storm the red base and run the economy: every kind of noise is heard, and
                 never more voices at once than the kinds may have.
  3. THE SAME    the battle with a sound device is the battle without one, in every value.
  4. IN THE DARK the camera looks at the red base of the match, where red's workers dig and nobody of blue's
                 has been: that is noticed, and neither heard nor on the minimap. With its base out of the picture
                 the army's fight is a warning, and no more than that.
  5. TURNED DOWN the player's volumes: without effects there is music, without music there are effects, and
                 without either the device gets silence.
  6. PRESSED     a button clicks. An order that is given is confirmed, and one that is refused is not.
  7. CROWDED     a copy of the game in which a crowd makes every kind of noise in every step: each kind has as many
                 voices at once as it may and no more, and twenty hidden ones who are nearer keep nobody quiet.

`smoke.rts_minimap` (`--minimap`): the minimap and the control groups, by the match in the editor's Play mode.

  1. SHOWN       the camera goes where the left button is pressed on the minimap and where it is dragged, no
                 further than the map, and stays there when it is let go. Nothing is selected or let go of by it.
                 What it shows of the player's own, of the ground and of the camera's view is there.
  2. SENT        a right click there sends the selected to that place.
  3. NUMBERED    Control makes a group, its number selects it, Shift adds to it and twice goes there. The
                 opponent's level is F1's to F3's, and no number changes it.
  4. RESIZED     in a window of another shape than the picture's it takes the pointer where it is drawn.
"""

from __future__ import annotations

import argparse
import math
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))

import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from authored_level import act_package, floats, packageable, played, whole  # noqa: E402
from test_rts_game import ARMY, LEVEL, MATCH, SAMPLE, Game, place, together  # noqa: E402
from test_rts_match import HARD, LEVEL_HARD, NORMAL, Matches, click  # noqa: E402
from test_ship_games import clean_environment  # noqa: E402

STORM, FOUND = (SAMPLE / "play" / f"{name}.input" for name in ("storm-the-keep", "found-a-barracks"))
#: Frames of the storm by which the army fights, and of the other hand by which three units were trained.
FIGHT, TRAINED = 1500, 2300
#: Frames of the other hand by which somebody digs.
DUG = 500
#: The kinds a battle has and those that work has, by what the state calls them.
OF_WAR, OF_WORK = ("swords", "bows", "arrows", "falls"), ("digs", "chops", "hammers", "finished", "trained", "orders")
#: How many voices each kind on the map may have at once, as `Noise.manner` says, and how many a crowd gets it to:
#: some are over before the shortest gap allows as many.
VOICES = {"sword": 5, "bow": 2, "arrow": 3, "fall": 2, "dig": 2, "chop": 2, "hammer": 2, "raze": 2,
          "finished": 1, "trained": 1, "alarm": 1}
SOONER_OVER = ("bow", "arrow", "chop", "hammer")
#: The window at first, and one that is not of the picture's shape: there are bars over and under the picture.
WINDOW, NARROW = (1280, 720), (960, 720)
#: The minimap: how far its corner is from the window's, and pixels for a metre.
FROM_CORNER, SCALE = 212, 2
BLUE_CAMP, RED_CAMP, PASS = (24, 72), (76, 12), (48, 48)
#: A place near the blue camp, where nobody of red's is met on the way.
MEADOW = (38, 74)
#: The corner that is farthest from red.
CORNER_OF_BLUE = (8, 88)
#: Frames in which red's workers have dug for long, and nobody of theirs has set out.
IN_THE_DARK = 1200


def on_minimap(at: tuple[float, float], window: tuple[int, int] = WINDOW) -> str:
    return " ".join(str(round(edge - FROM_CORNER + SCALE * metres)) for edge, metres in zip(window, at))


def press(frame: int, at: tuple[float, float], button: str = "left", window: tuple[int, int] = WINDOW) -> list[str]:
    return [f"{frame} mouse to {on_minimap(at, window)}", f"{frame + 1} mouse {button} down",
            f"{frame + 3} mouse {button} up", f"{frame + 5} mouse to {window[0] // 2} {window[1] // 2}"]


def key(frame: int, name: str, held: str | None = None) -> list[str]:
    lines = [f"{frame} key {name} down", f"{frame + 1} key {name} up"]
    return lines if held is None else [f"{frame} key {held} down", *lines, f"{frame + 2} key {held} up"]


def heard(state: str, kind: str) -> int:
    return whole(state, f"export Soundscape.{kind}")


def commands(state: str, export: str) -> int:
    return whole(state, f"export Commander.{export}")


def looks_at(state: str) -> tuple[float, float]:
    x, _, z = floats(state, "export Commander.looksAt")[:3]
    return x, z


# --- smoke.rts_sound ---------------------------------------------------------------------------------


def act_heard(battle: str, work: str, report: Report) -> None:
    for kinds, state, what in ((OF_WAR, battle, "the battle"), (OF_WORK, work, "the economy")):
        counts = {kind: heard(state, kind) for kind in kinds}
        expect(all(counts.values()), f"of {what} was heard: {counts}")
        report.did(f"{what} is heard", ", ".join(f"{count} {kind}" for kind, count in counts.items()))
    most = heard(battle, "voices")
    expect(1 < most <= sum(VOICES.values()), f"{most} voices at once")
    expect(heard(battle, "tune") == 1, "there is no music")
    report.did("two hundred fight, and few voices sound at once", f"{most} at most")


def act_same(silent: str, sounding: str, report: Report) -> None:
    differs = next((pair for pair in zip(silent.splitlines(), sounding.splitlines()) if pair[0] != pair[1]), None)
    expect(silent == sounding, f"sound changes the battle, first {differs}")
    report.did("the battle is the same with a sound device and with none", silent.splitlines()[0])


def act_in_the_dark(state: str, away: str, report: Report) -> None:
    dug = [int(value) for value in re.findall(r"^export Worker\.banked (\d+)$", state, re.MULTILINE)]
    expect(sum(dug) > 0, "red's workers brought nothing home, so there was nothing to hear")
    expect(math.dist(looks_at(state), RED_CAMP) < 8, f"the camera looks at {looks_at(state)}")
    expect(heard(state, "hidden") > 0, "nobody made a noise under the fog where the camera looks")
    counts = {kind: heard(state, kind) for kind in (*OF_WAR, *OF_WORK, "razed")}
    expect(not any(counts.values()), f"heard under the fog: {counts}")
    expect(commands(state, "foes") == 0, f"{commands(state, 'foes')} of red's on the minimap, whom nobody has seen")
    report.did("what the fog hides is neither heard nor on the minimap",
               f"{heard(state, 'hidden')} noises kept back")
    expect(commands(away, "attacks") > 0 and heard(away, "alarms") > 0, "an attack out of sight gave no warning")
    expect(commands(away, "foes") > 0, "none of red's are on the minimap, and the army fights them")
    expect(not heard(away, "swords") and not heard(away, "falls"), "a battle at the other end of the map was heard")
    report.did("a fight out of sight is a warning, and is not heard itself", f"{heard(away, 'alarms')} warnings")


def peak(game: Game, name: str, sfx: int, music: int) -> float:
    """The loudest that a device was given while the first workers dig, at these volumes of the player's."""
    settings = game.scratch / f"{name}.settings"
    settings.write_text(f"cyplaysettings 1\naudio.master = 1\naudio.music = {music}\naudio.sfx = {sfx}\n")
    environment = clean_environment(game.scratch / "users" / name, traced=False)
    state, result = played([*game.command, "--settings", settings], game.scratch, name, FOUND, None, environment,
                           audio="simulated", frames=DUG)
    expect(heard(state, "digs") > 0, "nobody digs yet, so nothing on the map is heard")
    said = result.stdout
    found = re.search(r" backend=miniaudio-simulated .* peak=([\d.]+)", said)
    expect(found is not None, f"no word of the device: {said[-600:]}")
    return float(found.group(1))


def act_turned_down(game: Game, report: Report) -> None:
    neither, music, effects = together(lambda: peak(game, "neither", 0, 0), lambda: peak(game, "music", 0, 1),
                                       lambda: peak(game, "effects", 1, 0))
    expect(neither == 0, f"with both volumes at zero the device was given {neither}")
    expect(music > 0 and effects > 0, f"music alone is {music}, effects alone are {effects}")
    report.did("the player's volumes hold for effects and for music", f"{effects:.2f} and {music:.2f} at the loudest")


def act_pressed(matches: Matches, world: package.AuthoredWorld, report: Report) -> None:
    """A button, and a barracks that is refused where nobody sees the ground and founded where somebody does: the
    places are those of `smoke.rts_match`."""
    dark, seen = (1000, 330), (702, 262)
    hand = [*click(3, LEVEL_HARD), "12 mouse to 560 500", "13 mouse left down", "16 mouse to 645 595",
            "18 mouse left up", f"24 mouse to {dark[0]} {dark[1]}", "25 key b down", "26 key b up", *click(30, dark),
            *click(50, seen)]
    clicked, refused, given = matches.play("pressed-buttons", world, 70, hand, (9, 48))
    expect(clicked.one("Soundscape.clicks") == 1, "a button makes no sound")
    expect((refused.one("Commander.told"), refused.one("Soundscape.orders")) == (1, 0),
           f"{refused.one('Soundscape.orders')} orders were confirmed, and the one given was refused")
    expect((given.one("Commander.buildings"), given.one("Soundscape.orders")) == (4, 1),
           f"{given.one('Soundscape.orders')} orders were confirmed, and one was carried out")
    report.did("a button clicks, an order is confirmed, and one that is refused is not")


#: What a crowd does in the copy of the game. The camera looks at the pass, which nobody of blue's sees. In one step
#: twenty of red's dig there, and one of blue's behind them; and twenty of red's fell, and one more of them where blue
#: sees it. Later everybody of blue's makes every noise at once, step after step.
CROWD = """
extension Soundscape {
    fileprivate func rehearse() {
        steps += 1
        let (pass, camp) = (Vec3(x: 48, y: 0, z: 48), Vec3(x: 24, y: 0, z: 72))
        if steps == 60 {
            for _ in 0..<20 {
                Soundscape.hear(.dig, at: pass, of: 1)
                Soundscape.hear(.chop, at: pass, of: 1)
            }
            Soundscape.hear(.dig, at: camp, of: 0)
            Soundscape.hear(.chop, at: camp, of: 1)
        }
        guard steps > 120 else { return }
        for noise in Noise.allCases where !noise.isOnScreen { Soundscape.hear(noise, at: pass, of: 0) }
MOST
    }
}
"""
STEPS = "    @Export var tune: Int = 0\n"
STEP = "        func count(_ noise: Noise)"


def crowded(matches: Matches) -> Path:
    """The module of the game with that crowd in it, beside the game's own."""
    game = matches.scratch / "crowded"
    shutil.copytree(SAMPLE / "project" / "game", game)
    file = game / "Soundscape.swift"
    source = file.read_text()
    expect(source.count(STEPS) == source.count(STEP) == 1, "Soundscape.swift is not as this test knows it")
    exports = "".join(f"    @Export var {kind}Most: Int = 0\n" for kind in VOICES)
    most = "\n".join(f"        {kind}Most = max({kind}Most, chorus.sounding(.{kind}))" for kind in VOICES)
    source = source.replace(STEPS, f"{STEPS}    private var steps = 0\n{exports}")
    file.write_text(source.replace(STEP, f"        rehearse()\n{STEP}") + CROWD.replace("MOST", most))
    return matches.compiled(game, 1, matches.scratch / "crowded-module")


def act_crowded(matches: Matches, world: package.AuthoredWorld, report: Report) -> None:
    hand = ["2 mouse to 640 360", *press(10, PASS)]
    before, after, end = matches.play("crowded-played", world, 500, hand, (58, 66), module=crowded(matches))
    for kind, whose in (("digs", "one of blue's"), ("chops", "one of red's in sight")):
        count = after.one(f"Soundscape.{kind}") - before.one(f"Soundscape.{kind}")
        expect(count == 1, f"with twenty hidden and nearer, {whose} was heard {count} times")
    expect(after.one("Soundscape.hidden") - before.one("Soundscape.hidden") >= 40, "nobody was hidden")
    report.did("who is hidden keeps nobody else quiet")
    most = {kind: end.one(f"Soundscape.{kind}Most") for kind in VOICES}
    expect(all(0 < most[kind] <= voices for kind, voices in VOICES.items()), f"voices at once: {most}, not {VOICES}")
    reached = {kind for kind, voices in VOICES.items() if most[kind] == voices}
    expect(reached >= VOICES.keys() - set(SOONER_OVER), f"a crowd in every step had only {most} voices")
    report.did("in a crowd each kind has as many voices as it may and no more",
               ", ".join(f"{count} {kind}" for kind, count in most.items()))


def play_sound(build: package.Build, scratch: Path, report: Report) -> None:
    world = packageable(build, package.AuthoredWorld(LEVEL.sample, LEVEL.export), scratch, report)
    game = Game(act_package(build, world, scratch, report), scratch)
    # The army goes to fight, and the player looks at the corner behind the camp.
    storm = [line for line in STORM.read_text().splitlines() if re.match(r"\d", line) and int(line.split()[0]) < 200]
    matches = Matches(Path(), build, scratch, report)
    environment = clean_environment(scratch / "users" / "sounding", traced=False)
    (battle, _), (sounding, _), (work, _), away, (dark,) = together(
        lambda: game.play("silent", STORM, FIGHT),
        lambda: played(game.command, scratch, "sounding", STORM, None, environment, audio="simulated", frames=FIGHT),
        lambda: game.play("work", FOUND, TRAINED),
        lambda: game.hand("away", [*storm, *press(200, CORNER_OF_BLUE)], FIGHT),
        lambda: matches.play("dark", package.AuthoredWorld(MATCH.sample, MATCH.export), IN_THE_DARK,
                             ["2 mouse to 640 360", *press(10, RED_CAMP)]))
    act_heard(battle, work, report)
    act_same(battle, sounding, report)
    act_in_the_dark(dark.state, away, report)
    act_turned_down(game, report)
    match = package.AuthoredWorld(MATCH.sample, MATCH.export)
    act_pressed(matches, match, report)
    act_crowded(matches, match, report)


# --- smoke.rts_minimap -------------------------------------------------------------------------------


def act_shown(pressed: str, dragged: str, outside: str, report: Report) -> None:
    expect(math.dist(looks_at(pressed), PASS) < 1, f"pressed at {PASS}, and the camera looks at {looks_at(pressed)}")
    expect(math.dist(looks_at(dragged), RED_CAMP) < 1, f"dragged to {RED_CAMP}, and it looks at {looks_at(dragged)}")
    expect(commands(dragged, "selected") == 4, f"{commands(dragged, 'selected')} are selected after the drag")
    x, z = looks_at(outside)
    expect(x < 7 and 40 < z < 56, f"dragged off the minimap to the left it looks at {x:.1f}, {z:.1f}")
    report.did("the camera goes where the minimap is pressed, and along where it is dragged",
               f"{looks_at(dragged)[0]:.1f}, {looks_at(dragged)[1]:.1f}")


def act_drawn(state: str, report: Report) -> None:
    """At the start nobody of red's is in sight, and all of blue's stands by its keep."""
    marks = {what: commands(state, what) for what in ("friends", "foes", "sources", "outline")}
    buildings = commands(state, "buildings")
    expect(marks["friends"] > buildings and marks["foes"] == 0, f"on the minimap are {marks}, with {buildings} buildings")
    expect(marks["sources"] > 0, "neither gold nor timber is on the minimap")
    expect(marks["outline"] > 0, "what the camera sees is not outlined")
    report.did("the player's own, what there is to gather and what the camera sees are on it",
               ", ".join(f"{count} {what}" for what, count in marks.items()))


def act_resized(build: package.Build, scratch: Path, report: Report) -> None:
    """The ridge as it is packaged, since the editor's Play has no window of its own to resize."""
    world = packageable(build, package.AuthoredWorld(LEVEL.sample, LEVEL.export), scratch, report)
    game = Game(act_package(build, world, scratch, report), scratch)
    resized = ["2 mouse to 640 360", f"4 window {NARROW[0]} {NARROW[1]}"]
    pressed, sent = together(
        # The pointer then rests on the part of the minimap that is under the picture, where an edge would pan.
        lambda: game.hand("resized", [*resized, *press(10, PASS, window=NARROW)[:-1],
                                      f"16 mouse to {on_minimap((48, 90), NARROW)}"], 60),
        lambda: game.hand("resized-sent", [*resized, *key(10, "f"), *press(20, MEADOW, "right", NARROW)], 40))
    expect(math.dist(looks_at(pressed), PASS) < 1,
           f"in a window of {NARROW} pressed at {PASS}, and the camera looks at {looks_at(pressed)}")
    banner = place(sent, "Banner")
    expect(commands(sent, "orders") == 1 and math.dist(banner, MEADOW) < 1,
           f"in a window of {NARROW} sent to {MEADOW}, and the banner is at {banner}")
    report.did("in a window of another shape it takes the pointer where it is drawn, and the bars do not pan",
               f"{looks_at(pressed)[0]:.1f}, {looks_at(pressed)[1]:.1f}")


def act_sent(state: str, report: Report) -> None:
    expect(commands(state, "orders") == 1, f"{commands(state, 'orders')} orders were given")
    banner = place(state, "Banner")
    expect(math.dist(banner, MEADOW) < 1, f"sent to {MEADOW} on the minimap, and the banner is at {banner}")
    expect(commands(state, "arrived") == 4, f"{commands(state, 'arrived')} of 4 are there")
    report.did("a right click on the minimap sends the selected there", f"{banner[0]:.1f}, {banner[1]:.1f}")


def act_numbered(seen: list[str], report: Report) -> None:
    made, soldiers, added, everyone, once, twice, before, level = seen
    expect(commands(made, "grouped") == 12 and commands(made, "selected") == 8, "Control made no two groups")
    expect(commands(soldiers, "selected") == 4, f"the first group is {commands(soldiers, 'selected')}, not 4 soldiers")
    expect(commands(added, "grouped") == 16, f"with Shift the groups have {commands(added, 'grouped')}")
    expect(commands(everyone, "selected") == 12, f"the second group is {commands(everyone, 'selected')}, not 12")
    report.did("Control makes a group, its number selects it, and Shift adds to it")
    expect(math.dist(looks_at(once), PASS) < 1, f"a number pressed once took the camera to {looks_at(once)}")
    expect(math.dist(looks_at(twice), BLUE_CAMP) < 16, f"pressed twice it looks at {looks_at(twice)}")
    expect(commands(twice, "selected") == 4, "pressed twice it selects another group")
    report.did("twice goes to it, and once does not")
    levels = [whole(state, "export Opponent.level") for state in (before, level)]
    expect(levels == [NORMAL, HARD], f"after 1, 2 and 3 the opponent's level is {levels[0]}, and after F3 {levels[1]}")
    report.did("no number changes the opponent, and F3 does")


def play_minimap(build: package.Build, scratch: Path, report: Report) -> None:
    world = package.AuthoredWorld(MATCH.sample, MATCH.export)
    matches = Matches(Path(), build, scratch, report)
    matches.compile(world)
    still = "2 mouse to 640 360"
    soldiers = [still, *key(10, "f")]

    def at_the_end(name: str, lines: list[str], frames: int) -> str:
        return matches.play(name, world, frames, lines)[-1].state

    def dragged(name: str, *to: str) -> str:
        """The soldiers selected, the button pressed on the pass, and the pointer taken along `to` and let go."""
        way = [f"{30 + 5 * step} mouse to {at}" for step, at in enumerate(to)]
        return at_the_end(name, [*soldiers, f"20 mouse to {on_minimap(PASS)}", "21 mouse left down", *way,
                                 "50 mouse left up", "52 mouse to 640 360"], 80)

    numbers = [*soldiers, *key(14, "1", "leftControl"), *key(20, "g"), *key(24, "2", "leftControl"),
               *key(30, "1"), *key(40, "2", "leftShift"), *key(46, "2"), *press(60, PASS), *key(100, "1"),
               *key(160, "1"), *key(166, "1"), *key(200, "3"), *key(230, "f3")]
    pressed, moved, outside, sent, moments = together(
        lambda: at_the_end("pressed", [still, *press(10, PASS)], 40),
        lambda: dragged("dragged", on_minimap(BLUE_CAMP), on_minimap(RED_CAMP)),
        lambda: dragged("outside", f"900 {on_minimap(PASS).split()[1]}"),
        lambda: at_the_end("sent", [*soldiers, *press(20, MEADOW, "right")], 700),
        lambda: matches.play("numbers", world, 260, numbers, at=(28, 36, 44, 55, 140, 180, 220)))
    act_shown(pressed, moved, outside, report)
    act_drawn(pressed, report)
    act_sent(sent, report)
    act_numbered([moment.state for moment in moments], report)


def act_mourned(build: package.Build, scratch: Path, report: Report) -> None:
    """The dead of the ridge's battle leave their group."""
    hand = scratch / "numbered-storm.input"
    hand.write_text(STORM.read_text() + "\n".join(key(190, "5", "leftControl")) + "\n")
    module = build.directory / "world-module" / "out" / package.MODULE
    from authored_level import play_reference
    state = played([play_reference(build), "--source", LEVEL.export, "--project", LEVEL.sample, "--module", module],
                   scratch, "numbered-storm", hand, frames=FIGHT)[0]
    left = commands(state, "soldiers")
    expect(left < ARMY, "nobody fell")
    expect(commands(state, "grouped") == left, f"{commands(state, 'grouped')} are in the group of whom {left} live")
    report.did("who falls leaves the group", f"{ARMY - left} of {ARMY}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--minimap", action="store_true", help="the minimap and the control groups")
    arguments = parser.parse_args(argv)
    report = Report()
    try:
        with tempfile.TemporaryDirectory(prefix="cy-rts-sound-") as scratch_name:
            scratch = Path(scratch_name).resolve()
            build = package.Build.of(Path(arguments.build_dir).resolve())
            if arguments.minimap:
                play_minimap(build, scratch, report)
                act_mourned(build, scratch, report)
                act_resized(build, scratch, report)
            else:
                play_sound(build, scratch, report)
    except (Failed, package.PackageError, package.release.ReleaseError, subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
