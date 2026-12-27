#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""samples/05b-editor-window — the viewport proved through MCP, without touching the keyboard.

`smoke.editor_window_mcp` is the CTest entry; this file is what it runs.

`window.py` drives the editor with synthesised X11 input, which is the only way to prove keyboard
and pointer operation — and which takes the machine's input for the length of the run, so a person
using the same desktop breaks it (issue #18's verification lost four of twelve runs to a Caps Lock
pressed elsewhere). This driver asks the questions that need no input through the editor's own MCP
interface instead: it reads `editor:window?panel=viewport`, the window as the editor presented it,
and moves an entity with the registered commands. It imports no X11 or XTEST library, so it cannot
send input even by mistake.

Five acts, each able to fail:

  0. With no runtime, the viewport shows the editor's own sunken fill. The control: without it,
     act 1's "exact engine black" could not be told apart from the editor drawing nothing.
  1. An EMPTY world. PR #14 draws no stand-in geometry, so the engine's frame is black — and the
     viewport must show exactly that black, not the editor's fill.
  2. A DRAWABLE world (`worlds/city-blocks.cyworld`). The viewport carries colour, `scene.translate`
     changes it, and `edit.undo` puts it back.
  3. The whole window: the capture is the window's size and holds the hierarchy panel too.
  4. AN OBJECT BELOW ANOTHER that is turned. The engine publishes where it draws the gizmo's X arrow
     (`--layout`), and `scene.translate` along X, which is the drag a hand on that arrow makes, moves
     the object along it: in world space, in local space, and with one undo each.
"""

from __future__ import annotations

import argparse
import base64
import io
import json
import math
import os
import select
import subprocess
import sys
import time
from pathlib import Path

SAMPLE = Path(__file__).resolve().parent
ROOT = SAMPLE.parents[1]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(SAMPLE))
from artefact import Failed, Report, expect, socket_path  # noqa: E402
from window import MIN_VIEWPORT_CHROMA, binaries, prepare, read_layout, until  # noqa: E402

DRAWABLE = "worlds/city-blocks.cyworld"
EMPTY = "worlds/empty.cyworld"
NESTED = "worlds/nested.cyworld"

#: A post turned a quarter about the vertical and twice as large, and an arm below it that is turned
#: an eighth more: the world's X, the post's and the arm's are three directions.
NESTED_TEXT = """cyworld 1
type 1 runtime "Transform"
  field 1 quat "rotation" ""
  field 2 vec3 "translation" ""
  field 3 vec3 "scale" ""
type 2 runtime "MeshRenderer"
  field 4 text "mesh" ""
  field 5 text "material" ""
  field 6 vec3 "tint" ""
node 0 - "test" "Post"
  component 1
    field 1 0 0.70710677 0 0.70710677
    field 2 0 0 0
    field 3 2 2 2
  component 2
    field 4 "assets/primitives/Box.cyprim"
    field 5 ""
    field 6 0.72 0.22 0.9
node 1 0 "test" "Arm"
  component 1
    field 1 0 0.38268343 0 0.9238795
    field 2 0.5 1 0.5
    field 3 0.4 0.4 0.4
  component 2
    field 4 "assets/primitives/Box.cyprim"
    field 5 ""
    field 6 0.95 0.68 0.08
"""

#: What the editor fills the viewport with when no engine frame is shown: `Surface::Sunken` in the
#: dark theme, `cy_editor_visual::colour`.
SUNKEN = (6, 7, 8)
#: What the engine's authored frame shows where nothing is drawn, measured from its published frame.
ENGINE_EMPTY = (0, 0, 0)
#: The share of the viewport's centre that must be one exact colour to call it that colour.
UNIFORM = 0.9
#: Mean absolute channel difference that counts as "the picture changed", and as "it came back".
CHANGED = 2.0
RESTORED = 0.5
#: How far apart two directions on the screen may point and be the same one, as a cosine. Eight
#: degrees: perspective bends a metre of travel a little, and a wrong axis is tens of degrees off.
ALONG = 0.99
#: Pixels the gizmo has to go to have moved, and may be off by to be back.
TRAVELLED = 20.0
SAME_PIXEL = 1.5


class Mcp:
    """A JSON-RPC client over the editor's standard input and output."""

    def __init__(self, process: subprocess.Popen) -> None:
        self.process = process
        self.next_id = 0
        self.pending = b""

    def reply_line(self, deadline: float) -> bytes | None:
        while b"\n" not in self.pending:
            remaining = deadline - time.monotonic()
            if remaining <= 0 or not select.select([self.process.stdout], [], [], remaining)[0]:
                return None
            chunk = os.read(self.process.stdout.fileno(), 65536)
            if not chunk:
                raise Failed("the editor closed its MCP stream")
            self.pending += chunk
        line, self.pending = self.pending.split(b"\n", 1)
        return line

    def call(self, method: str, params: dict | None = None, seconds: float = 30.0) -> dict:
        self.next_id += 1
        message = {"jsonrpc": "2.0", "id": self.next_id, "method": method}
        if params is not None:
            message["params"] = params
        self.process.stdin.write(json.dumps(message) + "\n")
        self.process.stdin.flush()
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            line = self.reply_line(deadline)
            if line is None:
                break
            try:
                reply = json.loads(line)
            except (UnicodeDecodeError, json.JSONDecodeError):
                continue  # the editor's own log lines share the stream's terminal, not its protocol
            if reply.get("id") == self.next_id:
                if "error" in reply:
                    raise Failed(f"{method} failed: {reply['error']}")
                return reply["result"]
        raise Failed(f"{method} had no answer within {seconds:.0f} s")

    def initialise(self) -> None:
        self.call("initialize", {
            "protocolVersion": "2025-06-18",
            "capabilities": {},
            "clientInfo": {"name": "smoke.editor_window_mcp", "version": "1"},
        })
        self.process.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
        self.process.stdin.flush()

    def text(self, uri: str) -> str:
        result = self.call("resources/read", {"uri": uri})
        return result["contents"][0]["text"]

    def tool(self, name: str, arguments: dict) -> str:
        result = self.call("tools/call", {"name": name, "arguments": arguments})
        text = "\n".join(item.get("text", "") for item in result.get("content", []))
        expect(not result.get("isError"), f"{name} was refused: {text}")
        return text

    def capture(self, uri: str):
        """Read a window address, waiting for a frame when presentation is delayed."""
        from PIL import Image

        for _ in range(20):
            result = self.call("resources/read", {"uri": uri})
            if "contents" in result:
                entry = result["contents"][0]
                expect(entry.get("mimeType") == "image/png", f"{uri} answered {entry}")
                image = Image.open(io.BytesIO(base64.b64decode(entry["blob"]))).convert("RGB")
                return image, result["contents"][1]["text"]
            text = result["content"][0]["text"]
            expect("render" in text or "presented no frame" in text,
                   f"{uri} was refused: {text}")
            time.sleep(0.5)
        raise Failed(f"{uri} stayed over this connection's render budget")


def centre(image):
    """The middle of the viewport panel, clear of its toolbar, stats and orientation gizmo."""
    width, height = image.size
    return image.crop((int(width * 0.2), int(height * 0.25), int(width * 0.8), int(height * 0.75)))


def share_of(image, colour) -> float:
    pixels = list(image.getdata())
    return sum(1 for pixel in pixels if pixel == colour) / len(pixels)


def chroma(image) -> int:
    return max(max(pixel) - min(pixel) for pixel in image.resize((32, 24)).getdata())


def difference(a, b) -> float:
    if a.size != b.size:
        return 255.0
    left, right = list(a.getdata()), list(b.getdata())
    total = sum(abs(x - y) for p, q in zip(left, right) for x, y in zip(p, q))
    return total / (len(left) * 3)


class Session:
    """One runtime (or none) and one editor with `--mcp`, on the prepared project copy."""

    def __init__(self, editor: Path, runtime: Path | None, root: Path, work: Path, world: str,
                 display: str) -> None:
        self.runtime = None
        self.editor = None
        self.log = None
        self.layout = work / f"layout-{Path(world).stem}.json"
        self.layout.unlink(missing_ok=True)
        viewport = str(socket_path(work, "mcp-viewport.sock"))
        host = str(socket_path(work, "mcp-runtime.sock"))
        for path in (viewport, host):
            Path(path).unlink(missing_ok=True)
        try:
            if runtime is not None:
                self.log = open(work / f"runtime-{Path(world).stem}.log", "w")  # noqa: SIM115
                self.runtime = subprocess.Popen(
                    [str(runtime), "--project", str(root), "--world", world, "--socket", viewport,
                     "--host", host, "--width", "1280", "--height", "720", "--rate", "60",
                     "--seconds", "600", "--no-validation", "--audio", "simulated",
                     "--layout", str(self.layout)],
                    cwd=ROOT, stdout=self.log, stderr=subprocess.STDOUT, text=True,
                )
                wait_for_runtime(self.runtime, viewport, host)
            arguments = [str(editor), "--open", world, "--mcp", "--agent-scope", "author"]
            if runtime is not None:
                arguments += ["--host", host]
            self.editor = subprocess.Popen(
                arguments, cwd=root, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                stderr=subprocess.DEVNULL, text=True,
                env=dict(os.environ, DISPLAY=display, CY_VIEWPORT_SOCKET=viewport),
            )
            self.mcp = Mcp(self.editor)
            self.mcp.initialise()
        except Exception:
            self.close()
            raise

    def viewport(self):
        image, described = self.mcp.capture("editor:window?panel=viewport")
        return centre(image), described

    def close(self) -> None:
        for process in (self.editor, self.runtime):
            if process is None:
                continue
            if process.poll() is None:
                process.terminate()
            try:
                process.wait(timeout=20)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        if self.log is not None:
            self.log.close()


def wait_for_runtime(process: subprocess.Popen, viewport: str, host: str) -> None:
    def ready() -> bool:
        return Path(viewport).exists() and Path(host).exists()

    until(lambda: ready() or process.poll() is not None, seconds=60.0, poll=0.2)
    if ready():
        return
    status = process.poll()
    if status is not None:
        raise Failed(f"the runtime exited with status {status} before opening its viewport sockets")
    raise Failed(f"the runtime did not open {viewport} and {host}")


def settle(read, predicate, seconds: float = 30.0):
    """Read until `predicate` holds, returning the last reading either way."""
    deadline = time.monotonic() + seconds
    reading = read()
    while not predicate(reading) and time.monotonic() < deadline:
        time.sleep(0.4)
        reading = read()
    return reading


def steady(session: Session, seconds: float = 15.0):
    """The viewport once two consecutive captures agree."""
    previous, _ = session.viewport()
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        time.sleep(0.4)
        current, _ = session.viewport()
        if difference(previous, current) < RESTORED / 5:
            return current
        previous = current
    raise Failed("the viewport never settled after the selection")


def act_control(session: Session, shots: Path, report: Report) -> None:
    image, _ = settle(session.viewport, lambda r: share_of(r[0], SUNKEN) >= UNIFORM, 15.0)
    image.save(shots / "mcp-0-no-runtime.png")
    share = share_of(image, SUNKEN)
    expect(
        share >= UNIFORM,
        f"with no runtime the viewport's centre is {share:.0%} the editor's sunken fill "
        f"{SUNKEN}; the control that makes act 1 meaningful does not hold",
    )
    report.did("control: no runtime shows the editor's own fill",
               f"{share:.0%} of the viewport centre is {SUNKEN}")


def act_empty(session: Session, shots: Path, report: Report) -> None:
    image, described = settle(session.viewport,
                              lambda r: share_of(r[0], ENGINE_EMPTY) >= UNIFORM)
    image.save(shots / "mcp-1-empty-world.png")
    engine, fill = share_of(image, ENGINE_EMPTY), share_of(image, SUNKEN)
    expect(
        engine >= UNIFORM,
        f"the empty world's viewport centre is {engine:.0%} the engine's empty frame "
        f"{ENGINE_EMPTY} and {fill:.0%} the editor's fill {SUNKEN}: the editor is not showing the "
        f"runtime's frame ({described})",
    )
    report.did("an empty world shows the engine's frame, not the editor's fill",
               f"{engine:.0%} of the centre is exactly {ENGINE_EMPTY}; {described}")


def act_drawable(session: Session, shots: Path, report: Report) -> None:
    image, described = settle(session.viewport, lambda r: chroma(r[0]) >= MIN_VIEWPORT_CHROMA)
    image.save(shots / "mcp-2-drawable.png")
    measured = chroma(image)
    expect(
        measured >= MIN_VIEWPORT_CHROMA,
        f"the drawable world's viewport is neutral (chroma {measured}); {described}",
    )
    report.did("a drawable world shows the engine's colours",
               f"chroma {measured} in the viewport panel; {described}")

    pillar = session.mcp.text("hierarchy:").split()[0]
    session.mcp.tool("edit.select", {"entity": pillar})
    # The reference is taken once the selection's gizmo has arrived from the engine, which is a
    # round trip or two after the selection; otherwise the undo is compared with a picture that
    # never had a gizmo in it.
    before = steady(session)
    before.save(shots / "mcp-2b-selected.png")
    session.mcp.tool("scene.translate", {"amount": [1.5, 0, 0]})
    moved, _ = settle(session.viewport, lambda r: difference(before, r[0]) > CHANGED)
    moved.save(shots / "mcp-3-translated.png")
    changed = difference(before, moved)
    expect(changed > CHANGED,
           f"scene.translate on {pillar} changed the viewport by {changed:.2f}; nothing moved")
    session.mcp.tool("edit.undo", {})
    restored, _ = settle(session.viewport, lambda r: difference(before, r[0]) < RESTORED)
    restored.save(shots / "mcp-4-undone.png")
    left = difference(before, restored)
    expect(left < RESTORED,
           f"edit.undo left the viewport {left:.2f} away from before the move")
    report.did("an MCP move is visible in the viewport and undo takes it back",
               f"translate changed the panel by {changed:.2f}, undo left {left:.2f}")


def act_window(session: Session, shots: Path, report: Report) -> None:
    whole, described = session.mcp.capture("editor:window")
    whole.save(shots / "mcp-5-window.png")
    hierarchy, where = session.mcp.capture("editor:window?panel=hierarchy")
    expect(hierarchy.size[0] < whole.size[0] and hierarchy.size[1] < whole.size[1],
           f"the hierarchy panel {hierarchy.size} is not inside the window {whole.size}")
    expect(f"of a {whole.size[0]}x{whole.size[1]} window" in where,
           f"the panel does not name the window it was cut from: {where}")
    report.did("the whole window, and one panel of it",
               f"{described}; hierarchy: {where}")


def resting_gizmo(session: Session) -> dict:
    """The gizmo the engine publishes, once two readings a moment apart agree."""
    seen: list[dict | None] = [None]

    def still() -> bool:
        before, seen[0] = seen[0], read_layout(session.layout)
        return (before is not None and seen[0] is not None and "axis-x" in seen[0]["handles"]
                and before["centre"] == seen[0]["centre"]
                and before["handles"]["axis-x"] == seen[0]["handles"]["axis-x"])

    expect(until(still, seconds=20.0, poll=0.4),
           f"the engine published no gizmo at rest to {session.layout}")
    return seen[0]


def arrow_of(layout: dict) -> tuple[float, float]:
    """Which way the X arrow points on the screen."""
    return (layout["handles"]["axis-x"][0] - layout["centre"][0],
            layout["handles"]["axis-x"][1] - layout["centre"][1])


def travel(before: dict, after: dict) -> tuple[float, float]:
    return tuple(after["centre"][axis] - before["centre"][axis] for axis in (0, 1))


def cosine(one: tuple[float, float], other: tuple[float, float]) -> float:
    lengths = math.hypot(*one) * math.hypot(*other)
    return 0.0 if lengths == 0.0 else (one[0] * other[0] + one[1] * other[1]) / lengths


def pull_along_x(session: Session, space: str) -> tuple[dict, str]:
    """Move the selection along the arrow the engine drew, and take it back with one undo."""
    before = resting_gizmo(session)
    arrow = arrow_of(before)
    session.mcp.tool("scene.translate", {"amount": [1.0, 0, 0]})
    until(lambda: math.hypot(*travel(before, resting_gizmo(session))) > TRAVELLED, seconds=8.0)
    went = travel(before, resting_gizmo(session))
    expect(math.hypot(*went) > TRAVELLED, f"in {space} space the arm's gizmo went {went} px")
    along = cosine(arrow, went)
    expect(along > ALONG,
           f"in {space} space the X arrow points {tuple(round(v) for v in arrow)} px and the arm "
           f"went {tuple(round(v) for v in went)} px: {math.degrees(math.acos(along)):.0f} degrees "
           "from the arrow it was moved along")
    session.mcp.tool("edit.undo", {})
    until(lambda: math.hypot(*travel(before, resting_gizmo(session))) < SAME_PIXEL, seconds=8.0)
    left = math.hypot(*travel(before, resting_gizmo(session)))
    expect(left < SAME_PIXEL, f"one undo left the arm's gizmo {left:.1f} px from where it was")
    return before, f"{space}: went {math.hypot(*went):.0f} px, cosine {along:.4f} with the arrow"


def act_nested(session: Session, shots: Path, report: Report) -> None:
    settle(session.viewport, lambda r: chroma(r[0]) >= MIN_VIEWPORT_CHROMA)
    # The arm is the one line that is indented: the only object below another.
    below = [line for line in session.mcp.text("hierarchy:").splitlines() if line.startswith("  ")]
    expect(len(below) == 1, f"the hierarchy has {len(below)} objects below another, not the arm alone")
    session.mcp.tool("edit.select", {"entity": below[0].split()[0]})
    world, first = pull_along_x(session, "world")
    session.mcp.tool("viewport.toggle-space", {})
    until(lambda: cosine(arrow_of(world), arrow_of(resting_gizmo(session))) < ALONG, seconds=8.0)
    local, second = pull_along_x(session, "local")
    turned = cosine(arrow_of(world), arrow_of(local))
    expect(turned < ALONG,
           "the X arrow of an object turned by 135 degrees points along the world's in local space")
    session.mcp.capture("editor:window")[0].save(shots / "mcp-6-nested.png")
    report.did("an object below a turned one goes along the arrow it is moved by", f"{first}; {second}")


def capture_scene(session: Session, destination: Path) -> str:
    """Save the live editor window after its MCP viewport shows an Engine scene."""
    viewport, described = settle(
        session.viewport, lambda r: chroma(r[0]) >= MIN_VIEWPORT_CHROMA)
    measured = chroma(viewport)
    expect(measured >= MIN_VIEWPORT_CHROMA,
           f"the scene viewport is neutral (chroma {measured}); {described}")
    whole, window_description = session.mcp.capture("editor:window")
    destination.parent.mkdir(parents=True, exist_ok=True)
    whole.save(destination)
    return f"viewport chroma {measured}; {described}; {window_description}"


def require_pillow() -> None:
    try:
        import PIL.Image  # noqa: F401
    except ImportError as error:
        raise Failed("Pillow is required for MCP image capture; install it in this Python "
                     "environment") from error


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", default="dev")
    parser.add_argument("--build", action="store_true")
    parser.add_argument("--runtime", default="")
    parser.add_argument("--work", default="")
    parser.add_argument("--world", default=DRAWABLE,
                        help="the drawable world for acts 2 and 3; worlds/city.cyworld must fail")
    parser.add_argument("--capture", default="",
                        help="save one live scene editor window through MCP instead of the smoke acts")
    parser.add_argument(
        "--display", default=os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY") or "")
    options = parser.parse_args()
    if not options.display and sys.platform != "darwin":
        print("editor-window-mcp: there is no display, and this reads a window; not run here.",
              file=sys.stderr)
        return 3
    try:
        require_pillow()
        editor, runtime = binaries(options.profile, options.build, options.runtime)
    except (Failed, subprocess.CalledProcessError) as problem:
        print(f"editor-window-mcp: {problem}", file=sys.stderr)
        return 2
    if not runtime.is_file():
        print(f"editor-window-mcp: no runtime at {runtime}; not run here.", file=sys.stderr)
        return 3

    work = Path(options.work).resolve() if options.work else (
        ROOT / os.environ.get("CY_BUILD_DIR", "build") / "editor-window-mcp")
    work.mkdir(parents=True, exist_ok=True)
    root, _journal, shots = prepare(work)
    (root / EMPTY).write_text("cyworld 1\n")
    (root / NESTED).write_text(NESTED_TEXT)
    print(f"==> editor-window-mcp  profile={options.profile}  display={options.display}")
    print(f"    editor   {editor}\n    runtime  {runtime}\n    project  {root}")

    if options.capture:
        session = None
        try:
            session = Session(editor, runtime, root, work, options.world, options.display)
            detail = capture_scene(session, Path(options.capture).resolve())
            print(f"MCP capture: {options.capture} ({detail})")
            return 0
        except Failed as problem:
            print(f"editor-window-mcp: {problem}", file=sys.stderr)
            return 1
        finally:
            if session is not None:
                session.close()

    report = Report()
    acts = [
        ("act 0: no runtime, the editor's own fill", None, EMPTY, [act_control]),
        ("act 1: an empty world shows the engine's frame", runtime, EMPTY, [act_empty]),
        ("act 2 and 3: a drawable world, an MCP move and its undo, the whole window",
         runtime, options.world, [act_drawable, act_window]),
        ("act 4: an object below a turned one, moved along its gizmo's arrow",
         runtime, NESTED, [act_nested]),
    ]
    code = 0
    try:
        for title, engine, world, steps in acts:
            print(f"--- {title} ---")
            session = Session(editor, engine, root, work, world, options.display)
            try:
                for step in steps:
                    step(session, shots, report)
            finally:
                session.close()
    except Failed as problem:
        print(f"\neditor-window-mcp: {problem}", file=sys.stderr)
        code = 1
    return code or report.exit_code


if __name__ == "__main__":
    sys.exit(main())
