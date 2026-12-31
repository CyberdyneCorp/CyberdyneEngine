#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.rts_menu, _saves, _saves_any_step and _save_files — the way into a match of samples/12-rts and out of it, as it ships.

smoke.rts_menu:
  1. TITLE       the game begins with its menu, behind which nothing goes on. New match begins the match that a game
                 without a menu would play, and one against the opponent that was picked.
  2. PAUSED      Escape lets go of a plan in hand, and the next one pauses. The match stands still, whatever is
                 pressed, and then goes on as one that never paused.
  3. SETTINGS    a volume that is moved in the menu is kept, and is that of the next match too.
  4. IN PLAY     in the editor's Play mode the menu works, Quit ends nothing, and nothing is saved. The screen at the
                 end of a match leads to the menu. On a map that has none, Play again begins the match again.

smoke.rts_saves:
  1. GOES ON     a match that is saved, and gone on with by a game started anew, is some hundred ticks later the match
                 that was never left: every value of its world, and every byte of the save that is made of it then.
  2. AUTOSAVE    the match is saved by itself, which changes nothing in it, and when it is left, by the menu or by
                 closing the window. Continue finds it.
  3. CUT SHORT   a game that is killed while it saves leaves the save before it whole, and one that has no room says so
                 and plays on.

smoke.rts_saves_any_step: a match that is saved in the step in which somebody falls or a source is spent, or while the
last of a source is carried, goes on as the one that was never left.

smoke.rts_save_files: a file that is foreign, cut off, damaged anywhere, of another version or of another map, or that does
not know everybody, is refused in words, and there is a match to be played after each.

A pause is some frames without a tick, so what is compared is compared at the same tick of the match, which each state
begins with.
"""

from __future__ import annotations

import argparse
import re
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass, field
from functools import partial
from pathlib import Path
from typing import Callable

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))
sys.path.insert(0, str(ROOT / "tools" / "content"))

import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from authored_level import act_package, packageable, played  # noqa: E402
from make_rts_match import Player as Mind  # noqa: E402
from make_rts_match import Setup  # noqa: E402
from test_packaged_world import built_editor  # noqa: E402
from test_rts_game import AT_ONCE_IN_A_MATCH, Game, together  # noqa: E402
from test_rts_match import DEFEAT, EASY, HARD, HOME, NORMAL, Matches, Moment, click  # noqa: E402
from test_ship_games import clean_environment  # noqa: E402

#: `Menu.page`: samples/12-rts/project/game/MenuScreen.swift.
NONE, TITLE, PAUSE = 0, 1, 2
#: Where the title page has the button of the hardest opponent, and New match.
PICK_HARD, NEW_MATCH = (426, 298), (290, 251)
#: A match that is over when it begins.
OVER = Setup(red=None, keeps=("storehouse", "keep"))
#: The same on a map that its author gave an opponent and no menu.
BARE = Setup(keeps=("storehouse", "keep"), menu=False)
#: Where Play again is on the screen at the end, when Main menu is not beside it.
AGAIN_OF_TWO = (537, 473)
#: Seconds and ticks from one autosave to the next in the match that is packaged here.
AUTOSAVE = 10
OFTEN = AUTOSAVE * 60
#: Frames from one key to the next.
BEAT = 6
#: What differs between two runs of one match and decides nothing: how often it was saved, what was heard of it, and
#: how far each has come in the clip it plays. A save starts the clips again.
APART = ("export Menu.", "export Soundscape.", "animator ")

# --- A hand and its game -----------------------------------------------------------------------------


@dataclass
class Hand:
    """A hand's script, written down as it goes on."""

    at: int = 5
    lines: list[str] = field(default_factory=list)

    def tap(self, *keys: str) -> Hand:
        for key in keys:
            self.lines += [f"{self.at} key {key} down", f"{self.at + 2} key {key} up"]
            self.at += BEAT
        return self

    def click(self, at: tuple[int, int], button: str = "left") -> Hand:
        self.lines += click(self.at, at, button)
        self.at += BEAT
        return self

    def rest(self, frames: int) -> Hand:
        self.at += frames
        return self

    def until(self, frame: int) -> Hand:
        expect(frame >= self.at, f"the hand is at {self.at} already, and not before {frame}")
        self.at = frame
        return self

    def close(self) -> Hand:
        """Closes the window by its close button, in the last frames of the hand. What comes after is not played."""
        self.lines.append(f"{self.at - 2} close")
        return self

    def save(self, slot: int) -> Hand:
        """Pauses, saves in the slot and leaves the menu open. A slot with a match in it is asked about."""
        return self.tap("escape", "down", "enter").rest(BEAT).tap(*["down"] * (slot - 1), "enter")


#: A match with something of everything under way when it is saved: a group on a march and one that was sent at the
#: enemy, a barracks that is founded, a worker in training, and somebody sent off a moment before.
def played_on(until: int) -> Hand:
    hand = Hand().tap("f")
    hand.lines += [f"{hand.at} key leftControl down", f"{hand.at + 4} key leftControl up"]
    hand.rest(1).tap("1").click((900, 200), "right")
    hand.rest(20).tap("g").click((700, 520), "right")
    hand.rest(20).tap("b").click((700, 330)).rest(300)
    hand.lines += [f"{hand.at} key d down", f"{hand.at + 30} key d up"]
    hand.rest(40).until(until - 20).tap("1").click((900, 180), "right").until(until)
    hand.lines.append(f"{until - 1} mouse to 640 300")
    return hand


class Player:
    """Whoever sits at one computer: the game, with their files."""

    def __init__(self, game: Game, name: str) -> None:
        self.game, self.name = game, name
        self.saves = game.scratch / "saves" / name
        self.user = game.scratch / "users" / name

    def file(self, name: str) -> Path:
        return self.saves / f"{name}.cyridge"

    def given(self, **files: bytes) -> Player:
        """With these saves and no other."""
        shutil.rmtree(self.saves, ignore_errors=True)
        self.saves.mkdir(parents=True)
        for name, content in files.items():
            self.file(name.replace("_", "-")).write_bytes(content)
        return self

    def play(self, hand: Hand, frames: int | None = None, at: tuple[int, ...] = (), in_match: bool = False,
             keeps: bool = True, looks: list | None = None) -> tuple[Moment, list[Moment], str]:
        """The last moment, those `at` ticks on the way, and what the game said."""
        environment = clean_environment(self.user) | (AT_ONCE_IN_A_MATCH if in_match else {})
        script = self.game.scratch / f"{self.name}.input"
        script.write_text("\n".join(hand.lines) + "\n")
        command = [*self.game.command, *(looks or []), *(["--user-data", self.saves] if keeps else []),
                   *(["--state-at", ",".join(map(str, at))] if at else [])]
        state, said = played(command, self.game.scratch, self.name, script, None, environment,
                             frames=frames or hand.at)
        way = [Moment((self.game.scratch / f"{self.name}.state.{tick}").read_text()) for tick in at]
        return Moment(state), way, said.stdout + said.stderr


def closed_and_saved(file: Path, end: Moment, before: int, said: str) -> None:
    """The window was closed at `end`, and that is what the autosave has now, and not the one of second `before`."""
    expect(" closed=1 " in said, "the window was not closed")
    seconds, now = Save.of(file.read_bytes()).fields[SECONDS], end.tick // 60
    expect(seconds == now > before, f"closed in second {now}, and the autosave is of second {seconds}")


def world_of(moment: Moment) -> list[str]:
    return [line for line in moment.world if not line.startswith(APART)]


def same(ours: Moment, theirs: Moment, what: str) -> None:
    expect(ours.tick == theirs.tick, f"{what}: tick {ours.tick} is compared with {theirs.tick}")
    a, b = world_of(ours), world_of(theirs)
    differs = [pair for pair in zip(a, b) if pair[0] != pair[1]]
    expect(a == b, f"{what}: {len(differs)} of {len(a)} values differ at tick {ours.tick}, first {differs[:1]}")


# --- smoke.rts_menu ----------------------------------------------------------------------------------


def act_title(game: Game, report: Report) -> None:
    begun = Hand(at=130).tap("enter")
    direct, picked = Hand(), Hand(at=130).click(PICK_HARD).click(NEW_MATCH).rest(30)
    (match, looks, _), (_, ways, _), (hard, _, _) = together(
        lambda: Player(game, "title").play(begun, 520, (60, 125)),
        lambda: Player(game, "direct").play(direct, 420, tuple(range(370, 420)), in_match=True),
        lambda: Player(game, "picked").play(picked))
    first, later = looks
    expect(first.one("Menu.page") == TITLE, f"the game begins on page {first.one('Menu.page')}")
    # The fog's line holds the tick it was seen in.
    still = [[line for line in world_of(moment) if not line.startswith("fog ")] for moment in (first, later)]
    expect(still[0] == still[1], "something goes on behind the menu")
    report.did("the game begins with its menu, behind which the map stands still")
    expect(match.one("Menu.page") == NONE, "New match did not leave the menu")
    twin = next((moment for moment in ways if moment.tick == match.tick), None)
    expect(twin is not None, f"the match is at tick {match.tick} after {520 - 130} frames")
    same(match, twin, "the match begun from the menu and one begun at once")
    expect(match.one("Opponent.level") == NORMAL and hard.one("Opponent.level") == HARD,
           "the opponent is not the one that was picked")
    report.did("New match is the match of a game without a menu, and against the opponent that was picked",
               f"{len(world_of(match))} values the same at tick {match.tick}")


def act_paused(game: Game, report: Report) -> None:
    def played_to(frame: int) -> Hand:
        # With a plan in hand, of which Escape lets go.
        return played_on(frame - 40).tap("g", "b", "escape").until(frame)

    still = played_to(500).tap("escape").rest(5)
    before = still.at
    # Orders to train, to stop and to go, and a click where the button that trains is.
    still.tap("t", "x", "3").click((640, 360), "right").click((560, 690)).rest(40)
    paused = still.at
    still.tap("escape").rest(400)
    (end, _, said), (stood, _, _), (stood_on, _, _), (_, ways, _) = together(
        lambda: Player(game, "paused").play(still, in_match=True),
        lambda: Player(game, "stood").play(still, before, in_match=True),
        lambda: Player(game, "stood-on").play(still, paused, in_match=True),
        lambda: Player(game, "never").play(played_to(500), still.at, tuple(range(end_of(still, paused), still.at)),
                                           in_match=True))
    expect(stood.state == stood_on.state, "the match does not stand still while it is paused")
    pauses = int(re.search(r" pauses=(\d+) ", said).group(1))
    expect(pauses == 1, f"it paused {pauses} times: Escape with a plan in hand is not for the pause")
    twin = next((moment for moment in ways if moment.tick == end.tick), None)
    expect(twin is not None, f"after the pause the match is at tick {end.tick}")
    same(end, twin, "a match that was paused and one that was not")
    heard = [(moment.one("Soundscape.orders"), moment.one("Soundscape.tune")) for moment in (end, twin)]
    expect(heard[0] == heard[1] and heard[0][0] > 0 and heard[0][1] == 1,
           f"orders confirmed and tune: {heard[0]} with a pause and {heard[1]} without")
    report.did("Escape lets go of a plan, then pauses, and what is pressed in the pause changes nothing",
               f"{paused - before} frames at tick {stood.tick}, the same match at {end.tick}")


def end_of(hand: Hand, paused: int) -> int:
    """A tick that the match cannot have come to before the hand has ended: all frames but the paused ones."""
    return hand.at - (paused - 500) - 40


def act_settings(game: Game, report: Report) -> None:
    settings = game.scratch / "settings.cfg"
    # Down past the levels and Load to Settings; the first slider is for all sound.
    hand = Hand(at=30).tap("down", "down", "down", "enter").rest(BEAT).tap("left", "left", "escape")
    hand.rest(BEAT).tap("enter").rest(60)
    end, _, _ = Player(game, "settings").play(hand, looks=["--settings", settings])
    kept = re.search(r"^audio\.master\s*=?\s*([\d.]+)", settings.read_text(), re.MULTILINE)
    expect(kept is not None and abs(float(kept.group(1)) - 0.9) < 0.001,
           f"the volume that was moved two steps down is not kept: {settings.read_text()}")
    expect(end.one("Menu.page") == NONE, "the settings did not lead back to the menu, or it not to a match")
    report.did("a volume that is moved in the menu is kept, by the keys alone")


def act_in_play_mode(matches: Matches, world: package.AuthoredWorld, over: package.AuthoredWorld,
                     bare: package.AuthoredWorld, report: Report) -> None:
    # Quit is the last button. Up from the first one leads round to it, or it is where Down ends.
    hand = Hand(at=30).tap(*["down"] * 4, "enter").rest(30)
    quits = hand.at
    hand.click(NEW_MATCH).rest(200)
    at_the_end = Hand(at=60).click(HOME).rest(30)
    once_more = Hand(at=30).tap("f3").until(60).click(AGAIN_OF_TWO).rest(60)
    (refused, match), (ended, menu), (first, *begun, second) = together(
        lambda: matches.play("menu-in-play", world, hand.at, hand.lines, (quits,), menu=True),
        lambda: matches.play("home-in-play", over, at_the_end.at, at_the_end.lines, (59,)),
        lambda: matches.play("bare-in-play", bare, once_more.at, once_more.lines, tuple(range(59, 80))))
    expect(refused.one("Menu.page") == TITLE and match.one("Menu.page") == NONE,
           "in Play mode Quit left the menu, or New match did not")
    expect(match.one("Menu.saved") == 0, "a match was saved in Play mode")
    expect(ended.one("Match.shown") == DEFEAT and menu.one("Menu.page") == TITLE,
           "the screen at the end does not lead to the menu")
    report.did("in Play mode the menu works and Quit ends nothing, and the end of a match leads to the menu")
    expect(not second.every("Menu.page"), "the map without a menu has one")
    expect(any(moment.one("Match.ended") == 0 for moment in begun), "on a map without a menu nothing was begun again")
    expect(first.result() == second.result() and second.one("Match.shown") == DEFEAT,
           f"without a menu the match ended with {first.result()}, and after Play again with {second.result()}")
    expect(second.one("Opponent.level") == HARD, "Play again forgot the opponent that was picked")
    report.did("on a map without a menu Play again begins the match again, against the same opponent")


def play_menu(matches: Matches, worlds: list[package.AuthoredWorld], game: Game, report: Report) -> None:
    world, over, bare = worlds
    act_title(game, report)
    act_paused(game, report)
    act_settings(game, report)
    act_in_play_mode(matches, world, over, bare, report)


# --- smoke.rts_saves: the file -----------------------------------------------------------------------

#: samples/12-rts/project/game/SaveFile.swift: the name, then version, date, level, seconds, size and sum of the rest,
#: and the sum of these.
MAGIC, HEAD = b"CYRIDGE\0", 64
VERSION, DATE, LEVEL, SECONDS, SIZE = range(5)
#: And the engine's own head, in the state it gives: src/game_backend/play/src/play_state.cpp.
ENGINE_VERSION, ENGINE_WORLD, ENGINE_BODY = 6, 8, 32


def sum_of(content: bytes) -> int:
    def mix(total: int, word: int) -> int:
        total = ((total ^ word) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
        return total ^ (total >> 29)

    total = 0xCBF29CE484222325 ^ len(content)
    whole = len(content) // 8 * 8
    for word in struct.unpack(f"<{whole // 8}Q", content[:whole]):
        total = mix(total, word)
    for byte in content[whole:]:
        total = mix(total, byte)
    return total


@dataclass
class Save:
    """A file taken apart, and sealed again: with sums that are right, whatever is in it."""

    fields: list[int]
    game: bytes
    engine: bytes

    @classmethod
    def of(cls, content: bytes) -> Save:
        expect(content[:8] == MAGIC, f"a save begins with {content[:8]!r}")
        size = struct.unpack_from("<Q", content, HEAD)[0]
        engine = HEAD + 8 + size
        return cls(list(struct.unpack_from("<5Q", content, 8)), content[HEAD + 8:engine], content[engine + 8:])

    def sealed(self) -> bytes:
        rest = b"".join(struct.pack("<Q", len(part)) + part for part in (self.game, self.engine))
        front = struct.pack("<6Q", *self.fields[:SIZE], len(rest), sum_of(rest))
        return MAGIC + front + struct.pack("<Q", sum_of(front)) + rest

    def but(self, fields: dict[int, int] | None = None, game: bytes | None = None,
            engine: bytes | None = None) -> bytes:
        changed = [(fields or {}).get(index, value) for index, value in enumerate(self.fields)]
        return Save(changed, self.game if game is None else game, self.engine if engine is None else engine).sealed()


def with_byte(content: bytes, at: int) -> bytes:
    """With another byte there."""
    return content[:at] + bytes([content[at] ^ 0x5A]) + content[at + 1:]


# --- smoke.rts_saves: the acts -----------------------------------------------------------------------

#: The frame at which the match is saved, and how much longer both are played.
SAVED, LONGER = 900, 600


def gone_on(game: Game, name: str, first: bytes, tick: int) -> tuple[Moment, bytes]:
    """The match of the save `first`, played on until `tick` and saved again there."""
    player = Player(game, name)

    def until(frame: int) -> tuple[Moment, bytes]:
        # Continue is the button that is chosen first. What the hand does after is not to be missed.
        hand = Hand(at=30).tap("enter")
        hand.lines.append(f"{hand.at} mouse to 640 300")
        hand.until(frame).save(2).rest(4)
        moment, _, _ = player.given(slot_1=first).play(hand)
        return moment, player.file("slot-2").read_bytes()

    moment, second = until(200)
    if moment.tick != tick:
        moment, second = until(200 + tick - moment.tick)
    return moment, second


def act_goes_on(game: Game, report: Report) -> bytes:
    """Gives the first save."""
    first = Player(game, "saves").given()
    hand = played_on(SAVED).save(1).rest(4).tap("escape").rest(LONGER).save(2).rest(4).close()
    began = int(time.time())
    end, _, said = first.play(hand, in_match=True)
    content = first.file("slot-1").read_bytes()
    save, again = Save.of(content), Save.of(first.file("slot-2").read_bytes())
    expect(save.sealed() == content, "the save is not what SaveFile.swift says")
    expect(save.fields[VERSION] == 2 and save.fields[LEVEL] == NORMAL and save.fields[SECONDS] == SAVED // 60
           and began <= save.fields[DATE] <= time.time(), f"the head of the save says {save.fields}")

    closed_and_saved(first.file("autosave"), end, end.tick // OFTEN * AUTOSAVE, said)
    report.did("a match whose window is closed in the pause is saved", f"at tick {end.tick}")

    loaded, second = gone_on(game, "loads", content, end.tick)
    same(loaded, end, "the match that was saved and gone on with, and the one that was never left")
    # Its counts begin anew. The fight that goes on is heard, and there is music.
    # Which sounds are left of it after the save is up to the ground.
    fight, whole = (sum(moment.one(f"Soundscape.{noise}") for noise in ("swords", "bows", "arrows", "falls"))
                    for moment in (loaded, end))
    tune = loaded.one("Soundscape.tune")
    expect(0 < fight < whole and tune == 1,
           f"after a load {fight} sounds of the fight are heard, of {whole}, and tune {tune}")
    ours = Save.of(second)
    expect(ours.game == again.game, "what the game keeps of the two is not the same")
    apart = sum(a != b for a, b in zip(ours.engine[ENGINE_BODY:], again.engine[ENGINE_BODY:]))
    # The counts of what was heard, a byte or two of each.
    expect(len(ours.engine) == len(again.engine) and apart <= 40,
           f"{apart} bytes of what the engine keeps of the two differ")
    report.did("a match that was saved goes on as the one that was never left",
               f"{len(world_of(end))} values and {len(ours.game)} bytes the same {LONGER} ticks on, at {end.tick}; "
               f"a save of {len(content) / 1024:.0f} KiB")
    return content


def act_autosave(game: Game, report: Report) -> None:
    player = Player(game, "autosaves").given()
    hand = Hand(at=2 * OFTEN + 60)
    kept, _, _ = player.play(hand, in_match=True)
    bare, _, _ = Player(game, "keeps-none").play(hand, in_match=True, keeps=False)
    expect((kept.one("Menu.saved"), bare.one("Menu.saved")) == (2, 0),
           f"{kept.one('Menu.saved')} autosaves by tick {kept.tick}, and {bare.one('Menu.saved')} without a place")
    same(kept, bare, "a match that is saved now and then and one that is not")
    head = Save.of(player.file("autosave").read_bytes()).fields
    expect(head[SECONDS] == 2 * AUTOSAVE, f"the autosave is of second {head[SECONDS]}")
    expect([file.name for file in player.saves.iterdir()] == ["autosave.cyridge"], "a slot was written by itself")

    # Main menu is the fifth button of the pause. Then Continue.
    hand = Hand(at=200).tap("escape", *["down"] * 4, "enter").rest(20)
    left = hand.at
    hand.tap("enter").rest(60).close()
    end, (menu,), said = player.given().play(hand, at=(left - 40,), in_match=True)
    expect(menu.one("Menu.page") == TITLE, f"Main menu led to page {menu.one('Menu.page')}")
    expect(end.one("Menu.page") == NONE and end.tick > 200, f"Continue led to tick {end.tick}")
    closed_and_saved(player.file("autosave"), end, 200 // 60, said)
    report.did("the match is saved by itself without changing, and when it is left, and Continue finds it; and when its "
               "window is closed", f"at tick {end.tick}")


def act_refused(game: Game, content: bytes, report: Report) -> None:
    save = Save.of(content)
    broken = with_byte(save.engine, ENGINE_BODY + 5000)
    listed = {
        "autosave": (b"\x89PNG\r\n\x1a\n" + bytes(200), "Autosave is not a save of this game"),
        "slot_1": (content[:len(content) // 2], "Slot 1 is damaged"),
        "slot_2": (save.but({VERSION: 3}), "Slot 2 was made by a newer version of the game"),
        "slot_3": (save.but({VERSION: 0}), "Slot 3 was made by an older version of the game"),
        "slot_4": (b"", "Slot 4 is damaged"),
    }
    # Each of these looks well until it is read, or until its match is there and has to be left again.
    taken = {
        "a byte of it is another": (with_byte(content, 3000), "is damaged"),
        "the engine's part is damaged": (save.but(engine=broken), "is damaged"),
        "the engine's part is another version's":
            (save.but(engine=with_byte(save.engine, ENGINE_VERSION)), "was made by another version of the game"),
        "it is of another map":
            (save.but(engine=with_byte(save.engine, ENGINE_WORLD)), "is not of this map"),
        "the game's part is cut off": (save.but(game=save.game[:-9]), "is damaged"),
        "the game's part names nobody": (save.but(game=save.game[:-600] + bytes(600)), "is damaged"),
        "the game's part does not know everybody": (with_one_less(save), "is damaged"),
    }

    def shown() -> str:
        hand = Hand(at=30).tap("down", "down", "enter").rest(20).tap("enter").rest(20).close()
        player = Player(game, "listed").given(**{name: file for name, (file, _) in listed.items()})
        end, _, said = player.play(hand)
        expect(end.one("Menu.page") == TITLE, "the page of saves with nothing to load did not lead back")
        expect(" closed=1 " in said and player.file("autosave").read_bytes() == listed["autosave"][0],
               "closing the title saved the match behind it")
        return said

    def tried(index: int, file: bytes) -> tuple[Moment, Moment, str]:
        # Continue, which is refused at once or after a moment. Then New match, below it.
        hand = Hand(at=30).tap("enter").rest(60)
        refused = hand.at
        hand.tap("down", "enter").rest(20)
        # The question about the autosave does not come: this is a slot.
        hand.rest(60)
        end, (menu,), said = Player(game, f"refused-{index}").given(slot_1=file).play(hand, at=(refused,))
        return menu, end, said

    said, *each = together(shown, *(lambda index=index, file=file: tried(index, file)
                                    for index, (file, _) in enumerate(taken.values())))
    for _, words in listed.values():
        expect(words in said, f"nothing says that {words}:\n{said[-1500:]}")
    for (what, (_, words)), (menu, end, said) in zip(taken.items(), each):
        expect(f"Slot 1 {words}" in said, f"when {what}, nothing says that it {words}:\n{said[-1500:]}")
        expect((menu.one("Menu.page"), menu.one("Menu.told")) == (TITLE, 1),
               f"when {what}, there is page {menu.one('Menu.page')}, and no title that says so")
        expect(end.one("Menu.page") == NONE and end.tick < 100, f"when {what}, no new match can be begun after")
    report.did("a file that is no save of this game and version is refused in words, and a match begun after it",
               f"{len(listed) + len(taken)} files")


def act_cut_short(game: Game, content: bytes, report: Report) -> None:
    """With less room for a file than a save takes: the system ends whoever writes past it, or only refuses."""
    try:
        import resource
    except ImportError:
        report.did("a save cut short is not tried here: this system has no limit on a file's size")
        return
    room = 200_000
    expect(len(content) > room, f"a save of {len(content)} bytes is not cut short at {room}")
    old = with_byte(content, 0)
    hand = Hand(at=60).tap("escape", "down", "enter").rest(BEAT).tap("enter")
    hand.rest(BEAT).tap("left", "enter").rest(10).tap("escape").rest(60)

    def limited(name: str, ends: bool) -> tuple[subprocess.CompletedProcess, Path, Path]:
        player = Player(game, name).given()
        # Once with room for all, as the game unpacks itself the first time.
        player.play(Hand(at=5))
        player.given(slot_1=old)

        def limit() -> None:
            resource.setrlimit(resource.RLIMIT_FSIZE, (room, room))
            signal.signal(signal.SIGXFSZ, signal.SIG_DFL if ends else signal.SIG_IGN)

        script, state = game.scratch / f"{name}.input", game.scratch / f"{name}.state"
        script.write_text("\n".join(hand.lines) + "\n")
        state.unlink()
        done = subprocess.run(
            [*map(str, game.command), "--play", "--headless", "--fixed-clock", "--frames", str(hand.at), "--audio",
             "off", "--state", str(state), "--input-script", str(script), "--user-data", str(player.saves)],
            cwd=game.scratch, env=clean_environment(player.user) | AT_ONCE_IN_A_MATCH, preexec_fn=limit,
            capture_output=True, text=True, timeout=280)
        return done, player.file("slot-1"), state

    (killed, kept, _), (full, spared, state) = together(
        lambda: limited("killed", True), lambda: limited("full", False))
    expect(killed.returncode == -signal.SIGXFSZ, f"the game was not killed while it saved: {killed.returncode}")
    expect(kept.read_bytes() == old, "a game that was killed while it saved left another file than there was")
    expect(full.returncode == 0 and "Slot 1 was not saved" in full.stdout + full.stderr,
           f"without room the game ended with {full.returncode}:\n{full.stderr[-1500:]}")
    expect(spared.read_bytes() == old, "a save without room for it left another file than there was")
    end = Moment(state.read_text())
    expect(end.one("Menu.page") == NONE and end.one("Menu.saved") == 0, "the match does not go on after it")
    report.did("a game that is killed while it saves leaves the old save, and one without room says so and plays on")


# --- smoke.rts_saves_any_step ------------------------------------------------------------------------

#: The red soldiers begin before the blue side's towers, and there is next to nothing in the ground.
BRIEF = Setup(blue=Mind(EASY, 1), red=None, barren=True, aside=((0.0, 0.0), (45.0, -48.0)))
#: Ticks by which all of STEPS have come, and frames for which a match goes on after it was loaded.
ALL_COME, ON = 400, 100
#: What comes or goes in a step: the names of those who are there, and whether it is new. Whoever falls is gone, and their
#: body is made.
STEPS = {
    "somebody falls": (r"(Red )?Fallen \w+_\d+", True),
    "a source is spent": (r"(Gold|Timber) \d+", False),
}
#: And steps after a source was spent in which whoever took the last of it is on their way with it.
CARRIED, SPENT = "the last of a source is carried", "a source is spent"
ON_THE_WAY = 20


def steps_of(way: list[Moment]) -> list[tuple[int, str]]:
    """For each of STEPS a tick in which it comes about, one after the other and with time for a hand between them."""
    there = [set(re.findall(r"^node (\S.*?) [0-9a-f]{8} ", moment.state, re.MULTILINE)) for moment in way]
    changes = [(moment.tick, now - before, before - now) for before, now, moment in zip(there, there[1:], way[1:])]
    found: dict[str, int] = {}

    def is_free(tick: int) -> bool:
        return all(abs(tick - other) > BEAT for other in found.values())

    for what, (name, comes) in STEPS.items():
        ticks = [tick for tick, new, gone in changes if any(re.fullmatch(name, one) for one in (new if comes else gone))]
        free = [tick for tick in ticks if is_free(tick)]
        expect(free != [], f"{what} at {ticks} by tick {ALL_COME}, and there is {found}")
        found[what] = free[0]
    found[CARRIED] = next(filter(is_free, range(found[SPENT] + ON_THE_WAY, ALL_COME)))
    return sorted((tick, what) for what, tick in found.items())


def saved_in(game: Game, steps: list[tuple[int, str]]) -> list[bytes]:
    """One match, saved in a slot in each step but the last, in which its window is closed."""
    player, hand, paused = Player(game, "saved-in-steps").given(), Hand(), 0
    for slot, (tick, _) in enumerate(steps[:-1], 1):
        # A pause begins in the frame in which its key goes down, and so many frames have no tick.
        began = hand.until(tick + paused).at
        hand.save(slot).rest(4)
        paused += hand.at - began
        hand.tap("escape")
    last = steps[-1][0]
    end, _, _ = player.play(hand.until(last + paused + 1).close(), in_match=True)
    expect(end.tick == last, f"the match was left at tick {end.tick} and not at {last}")
    return [player.file(name).read_bytes() for name in (*(f"slot-{slot}" for slot in range(1, len(steps))), "autosave")]


def act_any_step(game: Game, report: Report) -> None:
    ticks = tuple(range(20, ALL_COME + ON + 20))
    _, way, _ = Player(game, "never-left").play(Hand(at=ticks[-1] + 1), at=ticks, in_match=True)
    at_tick = {moment.tick: moment for moment in way}
    steps = steps_of([moment for moment in way if moment.tick <= ALL_COME])
    saves = saved_in(game, steps)

    def tried(tick: int, what: str, content: bytes) -> int:
        end, _, said = Player(game, f"goes-on-{tick}").given(slot_1=content).play(Hand(at=30).tap("enter").rest(ON))
        expect(end.one("Menu.page") == NONE, f"a match saved when {what}, at tick {tick}, is refused:\n{said[-600:]}")
        expect(end.tick in at_tick, f"a match saved at tick {tick} is at {end.tick}")
        same(end, at_tick[end.tick], f"a match saved when {what} and gone on with, and one that was never left")
        return end.tick - tick

    longer = together(*(lambda step=step, content=content: tried(*step, content)
                        for step, content in zip(steps, saves)))
    expect(len(set(longer)) == 1 and ON - 2 * BEAT < longer[0] <= ON + BEAT,
           f"the matches went on for {longer} ticks: they were not saved in the steps {steps}")
    report.did("a match that is saved in any step goes on as the one that was never left",
               ", ".join(f"{what} at {tick}" for tick, what in steps))


def play_any_step(_: Matches, __: list[package.AuthoredWorld], game: Game, report: Report) -> None:
    act_any_step(game, report)


# --- smoke.rts_save_files ----------------------------------------------------------------------------

def with_one_less(save: Save) -> bytes:
    """Without what the match itself knew, whose nine bytes nobody else has as many of: Match.swift."""
    count, at, parts = struct.unpack_from("<Q", save.game)[0], 8, []
    for _ in range(count):
        size = struct.unpack_from("<Q", save.game, at + 8)[0]
        parts.append(save.game[at:at + 16 + size])
        at += 16 + size
    left = [part for part in parts if len(part) != 16 + 9]
    expect(len(left) == count - 1, f"{count - len(left)} of {count} have nine bytes in the save")
    return save.but(game=struct.pack("<Q", len(left)) + b"".join(left) + save.game[at:])


def play_files(_: Matches, __: list[package.AuthoredWorld], game: Game, report: Report) -> None:
    player = Player(game, "saves-one").given()
    player.play(Hand().until(60).close(), in_match=True)
    act_refused(game, player.file("autosave").read_bytes(), report)


def play_saves(_: Matches, __: list[package.AuthoredWorld], game: Game, report: Report) -> None:
    # One game each at a time.
    content, _ = together(lambda: act_goes_on(game, report), lambda: act_autosave(game, report))
    act_cut_short(game, content, report)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--profile", required=True, help="the profile the editor was built in")
    parser.add_argument("--menu", dest="act", action="store_const", const=play_menu, default=play_saves)
    parser.add_argument("--any-step", dest="act", action="store_const", const=play_any_step)
    parser.add_argument("--files", dest="act", action="store_const", const=play_files)
    arguments = parser.parse_args(argv)
    act: Callable = arguments.act
    report = Report()
    try:
        with tempfile.TemporaryDirectory(prefix="cy-rts-saves-") as scratch_name:
            build, scratch = package.Build.of(Path(arguments.build_dir).resolve()), Path(scratch_name).resolve()
            matches = Matches(built_editor(arguments.profile), build, scratch, report)
            setups = {"often": BRIEF if act in (play_any_step, play_files) else Setup(autosaves=AUTOSAVE)}
            if act is play_menu:
                setups |= {"over": OVER, "bare": BARE}
            # Making a level is a good part of the time in an unoptimised build, and neither needs the other.
            made, *others = together(*(partial(matches.world, *setup) for setup in setups.items()))
            world = packageable(build, made, scratch, report)
            act(matches, [world, *others], Game(act_package(build, world, scratch, report), scratch), report)
    except (Failed, package.PackageError, package.release.ReleaseError, subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
