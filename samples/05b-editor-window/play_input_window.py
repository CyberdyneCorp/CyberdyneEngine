#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""samples/05b-editor-window — a level played in the editor's Game view, by hand.

`play_window.py` plays the level of samples/17-authored-world/playable without touching it. This one
clicks into the Game view and plays it with the keyboard and mouse, as synthesised X11 input the
editor cannot tell from a person's:

  1. Before the click, `w` is the editor's own key and the player stands still.
  2. After it, `w` walks and the mouse turns, with the cursor held by the window.
  3. Escape gives both back, and the player stops though its key is still down.
  4. Pause lets go of a key that is held, and so does stopping: neither is still walking afterwards.
  5. An engine that dies while the game has the mouse gives the mouse back.

The input goes to a nested X server where Xephyr is installed, so nobody's desktop is typed into;
otherwise to `--display`. Needs a display, a Vulkan device and a Swift toolchain; exits 3 where it
cannot run. `--shots <directory>` keeps the pictures of the window.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

SAMPLE = Path(__file__).resolve().parent
ROOT = SAMPLE.parents[1]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(SAMPLE))
from artefact import Absent, Failed, Report, expect  # noqa: E402
from mcp_window import Session, difference, require_pillow, settle  # noqa: E402
from play_window import WORLD, entered, project_with_module, said, state  # noqa: E402
from window import Session as Hand  # noqa: E402
from window import binaries, until, viewport_rect  # noqa: E402

#: Where a player who walks or turns is told from one who stands, as a mean channel difference. The
#: plants and clouds of one who stands move the picture by 1 to 2.5, and a walk by 9 or more.
MOVED = 5.0


#: What the engine says once a session is drawn through the game's own camera.
SHOWN = r"the Game view shows the game's camera"


def is_dark(display: str) -> bool:
    """Whether power saving has turned this display's monitor off."""
    from Xlib import display as xdisplay

    server = xdisplay.Display(display)
    try:
        if not server.has_extension("DPMS"):
            return False
        power = server.dpms_info()
        return bool(power.state) and power.power_level != 0
    finally:
        server.close()


class Desktop:
    """The X display the editor opens on: one of its own where Xephyr is installed."""

    def __init__(self, display: str) -> None:
        self.server = None
        self.name = display
        if shutil.which("Xephyr") is None:
            if is_dark(display):
                raise Absent("the screen is off, and an editor on it hardly paints; not run here")
            return
        for number in range(70, 90):
            if Path(f"/tmp/.X{number}-lock").exists():
                continue
            self.name = f":{number}"
            # Not with `-glamor`: that waits for the real monitor, and paints every few seconds while it
            # is off.
            self.server = subprocess.Popen(
                ["Xephyr", self.name, "-screen", "1600x950", "-ac", "-noreset"],
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                env=dict(os.environ, DISPLAY=display))
            expect(until(lambda: Path(f"/tmp/.X11-unix/X{number}").exists(), 30.0),
                   "the nested X server did not start")
            return

    def close(self) -> None:
        if self.server is not None:
            self.server.terminate()
            self.server.wait(timeout=20)


class Player(Hand):
    """A hand on the Game view."""

    def view(self):
        """The middle of the Game view, clear of the hint and the view switch."""
        left, top, right, bottom = viewport_rect(self.width, self.height)
        width, height = right - left, bottom - top
        return self.region(left + width // 5, top + height // 5, width * 3 // 5, height * 3 // 5)

    def click_game(self) -> tuple[int, int]:
        left, top, right, bottom = viewport_rect(self.width, self.height)
        middle = ((left + right) // 2, (top + bottom) // 2)
        self.click(*middle)
        expect(until(self.cursor_is_held, 20.0), "clicking the Game view did not hold the cursor")
        return middle

    def hold(self, key: str, down: bool) -> None:
        kind = self.X.KeyPress if down else self.X.KeyRelease
        self.xtest.fake_input(self.display, kind, self._code(key))
        self.display.sync()

    def turn(self, right: int) -> None:
        """Push the mouse, a little at a time, relative to wherever it is."""
        for _ in range(20):
            self.xtest.fake_input(self.display, self.X.MotionNotify, detail=1, x=right // 20, y=0)
            self.display.sync()
            time.sleep(0.02)

    def changed_in(self, seconds: float) -> float:
        before = self.view()
        time.sleep(seconds)
        return difference(before.resize((160, 90)), self.view().resize((160, 90)))

    def cursor_is_at(self, where: tuple[int, int]) -> bool:
        pointer = self.root.query_pointer()
        return (abs(pointer.root_x - self.geometry[0] - where[0]) < 4
                and abs(pointer.root_y - self.geometry[1] - where[1]) < 4)

    def cursor_is_held(self) -> bool:
        """Whether another client has the pointer: asking for it is how X11 says."""
        answer = self.root.grab_pointer(
            False, 0, self.X.GrabModeAsync, self.X.GrabModeAsync, 0, 0, self.X.CurrentTime)
        if answer == self.X.GrabSuccess:
            self.display.ungrab_pointer(self.X.CurrentTime)
            self.display.sync()
        return answer != self.X.GrabSuccess


def presented(session: Session, frames: int = 3) -> None:
    """Wait until the editor has put this many more frames on screen. One whose window is held up paints
    once a second, and what a person did reaches the engine, and its picture them, a frame at a time."""
    for _ in range(frames):
        session.viewport()


def stands(session: Session, hand: Player, when: str) -> float:
    presented(session)
    time.sleep(0.6)
    moved = hand.changed_in(0.8)
    expect(moved < MOVED, f"the player moves {when}: {moved:.1f}")
    return moved


def walks(hand: Player, when: str) -> float:
    moved = settle(lambda: hand.changed_in(0.8), lambda change: change > MOVED, 20.0)
    expect(moved > MOVED, f"the player does not walk {when}: {moved:.1f}")
    return moved


def play(session: Session) -> None:
    before = said(session, SHOWN)
    now = settle(lambda: entered(session), lambda s: s == "playing", 60.0)
    expect(now == "playing", f"Play did not start: the editor says '{now}'")
    expect(until(lambda: said(session, SHOWN) > before, 60.0),
           "the Game view never showed the game's camera")
    presented(session)


def act_before(session: Session, hand: Player, report: Report) -> None:
    hand.ensure_focus()
    hand.hold("w", True)
    still = stands(session, hand, "before the Game view was clicked")
    hand.hold("w", False)
    expect(not hand.cursor_is_held(), "the cursor is held before the Game view was clicked")
    report.did("w is the editor's key", f"the picture moved {still:.1f}")


def releases(session: Session) -> int:
    """How often the engine has let go of what a person was holding in the game."""
    return said(session, r"the game let go of its input")


def act_play(session: Session, hand: Player, shots: Path, report: Report) -> None:
    middle = hand.click_game()
    before = hand.view()
    hand.hold("w", True)
    walked = walks(hand, "with w held")
    hand.capture(shots / "walked.png")
    hand.hold("w", False)
    stands(session, hand, "after w came up")
    hand.turn(300)
    presented(session)
    turned = difference(before.resize((160, 90)), hand.view().resize((160, 90)))
    expect(turned > MOVED, f"the mouse did not turn the player: {turned:.1f}")
    hand.capture(shots / "turned.png")
    hand.turn(-300)
    report.did("the level is played", f"w moved the picture {walked:.1f}, the mouse {turned:.1f}")

    # Back the way it came, here and below: the road ends at a gate and a crate.
    hand.hold("s", True)
    walks(hand, "back")
    before = releases(session)
    hand.hold("Escape", True)
    hand.hold("Escape", False)
    # Asked at once: over a nested server's window, the desktop's own mouse moves the cursor too.
    expect(until(lambda: hand.cursor_is_at(middle), 5.0),
           "the cursor did not come back to where it was clicked")
    # A busy engine takes the release frames after the editor has given the cursor back.
    expect(until(lambda: releases(session) > before, 60.0), "Escape's release never reached the engine")
    still = stands(session, hand, "after Escape, with s still down")
    expect(not hand.cursor_is_held(), "Escape did not free the cursor")
    hand.hold("s", False)
    report.did("Escape gives it back", f"the picture moved {still:.1f}, the cursor is where it was")


def act_pause(session: Session, hand: Player, report: Report) -> None:
    hand.click_game()
    hand.hold("w", True)
    walks(hand, "before the pause")
    session.mcp.tool("play.pause", {})
    expect(until(lambda: not hand.cursor_is_held(), 5.0), "the pause did not free the cursor")
    session.mcp.tool("play.enter", {})
    stands(session, hand, "after the pause, though nobody clicked again")
    hand.hold("w", False)
    hand.click_game()
    hand.hold("s", True)
    walks(hand, "before Stop")
    session.mcp.tool("play.leave", {})
    expect(until(lambda: not hand.cursor_is_held(), 5.0), "Stop did not free the cursor")
    hand.hold("s", False)
    play(session)
    stands(session, hand, "in the session after one stopped with s held")
    report.did("pause and Stop let go", "of the key and of the cursor")


def act_crash(session: Session, hand: Player, report: Report) -> None:
    hand.click_game()
    session.runtime.kill()
    expect(until(lambda: not hand.cursor_is_held(), 10.0),
           "the engine died and the editor kept the cursor")
    report.did("a dead engine frees the cursor", "within the deadline")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", default="dev")
    parser.add_argument("--runtime", default="")
    parser.add_argument("--modules", required=True, help="where the level's Swift was built")
    parser.add_argument("--work", required=True)
    parser.add_argument("--shots", default="")
    parser.add_argument("--display", default=os.environ.get("DISPLAY") or "")
    options = parser.parse_args()
    if not options.display:
        print("editor-play-input: there is no X display; not run here.", file=sys.stderr)
        return 3
    work = Path(options.work).resolve()
    work.mkdir(parents=True, exist_ok=True)
    shots = Path(options.shots).resolve() if options.shots else work
    report = Report()
    session = None
    desktop = None
    try:
        require_pillow()
        editor, runtime = binaries(options.profile, False, options.runtime)
        root = project_with_module(work, Path(options.modules).resolve())
        desktop = Desktop(options.display)
        hand = Player(desktop.name)
        # The editor would open on a Wayland session before the X display it was given.
        os.environ.pop("WAYLAND_DISPLAY", None)
        session = Session(editor, runtime, root, work, WORLD, desktop.name)
        hand.attach(session.editor.pid)
        play(session)
        act_before(session, hand, report)
        act_play(session, hand, shots, report)
        act_pause(session, hand, report)
        act_crash(session, hand, report)
    except Absent as missing:
        print(f"editor-play-input: {missing}", file=sys.stderr)
        return 3
    except Failed as problem:
        print(f"editor-play-input: {problem}", file=sys.stderr)
        return 1
    finally:
        if session is not None:
            session.close()
        if desktop is not None:
            desktop.close()
    return report.exit_code


if __name__ == "__main__":
    sys.exit(main())
