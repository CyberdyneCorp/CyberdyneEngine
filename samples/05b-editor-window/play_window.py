#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""samples/05b-editor-window — a level with behaviours, played in the real editor, through MCP only.

`smoke.playable_world` compares a packaged level with the editor's Play runtime driven on its own.
This plays the same level, samples/17-authored-world/playable, in the editor a person opens:
`cy_editor_window_runtime` and `cyberdyne-editor --mcp` with a drawn, painted terrain. That is where a
part of the engine that is only there when something is drawn can keep Play from starting.

  1. Play starts, and is still running seconds later.
  2. The Game view shows the level, and its wind is heard on a device's thread.
  3. The painted trees are solid.
  4. Stop ends it and every sound, with every body simulated and the document as it was.

Needs a display, a Vulkan device and a Swift toolchain; exits 3 where it cannot run.
`--shots <directory>` keeps the viewport captures.
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

SAMPLE = Path(__file__).resolve().parent
ROOT = SAMPLE.parents[1]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(SAMPLE))
from artefact import Failed, Report, expect  # noqa: E402
from audio_window import status  # noqa: E402
from mcp_window import Session, require_pillow, settle  # noqa: E402
from window import binaries  # noqa: E402

LEVEL = ROOT / "samples" / "17-authored-world" / "playable"
WORLD = "worlds/yard.cyworld"
#: The level's bodies: the crates, the walls, the gate, its button, the ball and the lair's trigger.
BODIES = 10
#: How much of the Game view's lower half has to be grass or dirt. Sky, grey boxes and the "needs an
#: enabled Camera" card are none of either.
DRAWN = 0.4


def greenness(image) -> float:
    """The share of an image that is less blue than it is green: grass and dirt, not sky or grey."""
    pixels = list(image.getdata())
    return sum(1 for red, green, blue in pixels if green > blue + 8) / len(pixels)


def state(session: Session) -> str:
    return session.mcp.text("play:").splitlines()[0].removeprefix("state: ")


def said(session: Session, pattern: str) -> int:
    """How often the engine's log has said something."""
    log = Path(session.log.name).read_text(encoding="utf-8", errors="replace")
    return len(re.findall(pattern, log))


def answers(session: Session) -> int:
    """How often the engine has said what came of Play."""
    return said(session, r"Play (?:started|was refused)")


def entered(session: Session) -> str:
    """Play asked for once, and what came of it. The editor says "playing" from the moment it asks, so
    this waits for the engine's answer: its first frames can take seconds each."""
    if state(session) != "playing":
        before = answers(session)
        session.mcp.tool("play.enter", {})
        settle(lambda: answers(session), lambda count: count > before, 60.0)
        time.sleep(1.0)
    return state(session)


def project_with_module(work: Path, modules: Path) -> Path:
    """The level's project, with its Swift built where the editor's own build leaves it."""
    root = work / "project"
    if root.exists():
        shutil.rmtree(root)
    shutil.copytree(LEVEL, root)
    built = subprocess.run(
        [sys.executable, str(ROOT / "bindings" / "swift" / "tools" / "cy_swift_module.py"),
         "--work", str(modules), "--out", str(root / "build" / "script-module" / "out"),
         "--generation", f"0={root / 'game'}", "--configuration", "release", "--static-stdlib"],
        capture_output=True, text=True, check=False)
    expect(built.returncode == 0, f"the level's Swift did not build: {built.stderr[-800:]}")
    return root


def act_play(session: Session, shots: Path, report: Report) -> None:
    # Refused, by name, until the terrain has been built: asked again as a person would.
    now = settle(lambda: entered(session), lambda s: s == "playing", 60.0)
    time.sleep(3.0)
    now = state(session)
    expect(now == "playing", f"Play did not start or did not last: the editor says '{now}'")
    report.did("Play runs", "still playing after 3 s")
    image, _ = session.viewport()
    image.convert("RGB").save(shots / "playing.png")
    # Grass and dirt below, where a level without its ground shows sky.
    ground = image.convert("RGB").crop((0, image.height // 2, image.width, image.height))
    colour = greenness(ground)
    expect(colour >= DRAWN, f"the Game view shows no ground: {colour:.2f} of it is green or brown")
    report.did("the Game view shows it", f"{colour:.2f} of its lower half is ground")
    heard = settle(lambda: status(session), lambda s: float(s.get("play_voices", 0)) > 0, 15.0)
    expect(float(heard.get("play_voices", 0)) == 1 and float(heard.get("bus.Ambience.peak", 0)) > 0,
           f"the level's wind is not heard: {heard}")
    report.did("its wind is heard", f"on {heard['backend']}, peak {heard['bus.Ambience.peak']}")
    session.mcp.tool("play.leave", {})
    now = settle(lambda: state(session), lambda s: s == "editing", 20.0)
    expect(now == "editing", f"Stop left the editor '{now}'")
    left = settle(lambda: status(session), lambda s: float(s.get("active_voices", 1)) == 0, 15.0)
    expect(float(left.get("active_voices", 1)) == 0, f"sounds went on after Stop: {left}")
    report.did("and nothing is, after Stop")


def check_log(log: Path, report: Report) -> None:
    text = log.read_text(encoding="utf-8", errors="replace")
    found = re.search(r"play +(\d+) session\(s\), (\d+) tick\(s\), (\d+) bodies, (.*)", text)
    expect(found is not None, f"the engine reported no play: {text[-600:]}")
    sessions, ticks, bodies, document = found.groups()
    expect(sessions == "1" and int(ticks) > 60 and int(bodies) == BODIES,
           f"the engine played otherwise: {found.group(0)}")
    expect(document.startswith("document identical"), f"Play changed the document: {document}")
    trunks = re.search(r"trunks +(\d+) bodies of painted trees", text)
    expect(trunks is not None and int(trunks.group(1)) > 0, "the painted trees were not solid")
    report.did("the painted trees are solid", f"{trunks.group(1)} bodies")
    report.did("Stop ends it", f"{ticks} ticks, {bodies} bodies, {document}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", default="dev")
    parser.add_argument("--runtime", default="")
    parser.add_argument("--modules", required=True, help="where the level's Swift was built")
    parser.add_argument("--work", required=True)
    parser.add_argument("--shots", default="")
    parser.add_argument(
        "--display", default=os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY") or "")
    options = parser.parse_args()
    if not options.display and sys.platform != "darwin":
        print("editor-play-window: there is no display; not run here.", file=sys.stderr)
        return 3
    work = Path(options.work).resolve()
    work.mkdir(parents=True, exist_ok=True)
    shots = Path(options.shots).resolve() if options.shots else work
    shots.mkdir(parents=True, exist_ok=True)
    report = Report()
    session = None
    try:
        require_pillow()
        editor, runtime = binaries(options.profile, False, options.runtime)
        root = project_with_module(work, Path(options.modules).resolve())
        session = Session(editor, runtime, root, work, WORLD, options.display)
        act_play(session, shots, report)
        session.close()
        session = None
        check_log(work / "runtime-yard.log", report)
    except Failed as problem:
        print(f"editor-play-window: {problem}", file=sys.stderr)
        return 1
    finally:
        if session is not None:
            session.close()
    return report.exit_code


if __name__ == "__main__":
    sys.exit(main())
