#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.playable_world — a level made in the editor, packaged with its behaviours, and played.

  1. AUTHORED    the editor makes samples/17-authored-world/playable from nothing, by its script, and
                 the committed world and export are what that gives.
  2. PACKAGED    its Swift is compiled into the artefact, which holds no source and no compiler.
  3. PLAYED      unpacked outside the checkout, with a recorded input: the player walks the terrain and
                 pushes a crate, the crate strikes the post, the post's behaviour opens the gate, the
                 player walks through and carries off the relic, and the guard finds its way round a wall
                 to them, jogging and facing where it goes. Twice, with the same digest of every tick,
                 opening no file of the checkout or the project. Without the input, the gate stays shut.
                 Once more with an output device: its sounds are heard, and the digests are what they were
                 in silence.
  4. AS PLAY     the editor's Play mode over the same export, module and input leaves every node, every
                 export and every tick's digest the same.
     And with whoever acts in it below an object that is moved and turned, standing where they stood, the
     player still opens the gate and is still caught.
  5. ITS KEYS    the same level whose project declares its own input actions is played by its own keys and
                 not by the engine's, the same in the game and in Play, and a bad line in them is refused.
  6. DRAWN       the package's picture has its guard posed, and its effect with as many motes as its
                 object asks for, over the fire.
  7. CHECKED     an altered and a missing module are refused by name at launch.
  8. ITS OWN     the artefact, the program, the window, the icon, the menu entry and the player's folder
                 are named by the project, and it starts from the menu's link.

smoke.playable_world_faults (`--faults`) — the same level with something wrong in it.

  1. REPORTED    a behaviour that throws while it runs is named, and the game goes on.
  2. REFUSED     by name when packaging: a class the module lacks, an export out of its
                 range, a cue with no clip, a name no file can have and an icon that does not
                 decode.

A build with no shader compiler (profile and release) must refuse to package the level by itself. The test
checks that it does, and then plays a copy whose graphs are all of one colour, which needs no shader.
`smoke.packaged_materials` has the materials.

`ctest -R smoke.playable_world` runs both. `just author-playable-world` runs the first act and keeps what
it made as the sample. Its navigation is baked in the editor's window then, because a headless editor has no
engine, and what the bake recorded is kept as a script of its own.
"""

from __future__ import annotations

import argparse
import math
import os
import platform
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))
sys.path.insert(0, str(ROOT / "samples" / "05b-editor-window"))

import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from test_packaged_world import GAME, built_editor, run  # noqa: E402
from test_ship_games import clean_environment, executable_of, strace, unpack  # noqa: E402

SAMPLE = ROOT / "samples" / "17-authored-world" / "playable"
WORLD = "worlds/yard.cyworld"
EXPORT = SAMPLE / "export" / "yard.cyground"
INPUT = ROOT / "samples" / "17-authored-world" / "play" / "open-the-gate.input"
#: The game under the name the level's project gives it.
YARD = package.carrying(GAME, SAMPLE)
#: The actions the editor starts a project's own from, which are the engine's.
STARTING_INPUT = (ROOT / "editor" / "crates" / "cy-editor-services" / "src" / "input_map" /
                  "default.cyinput")
#: What SDL's dummy video driver answers when a window is given an icon.
HEADLESS_ICON = "That operation is not supported"
#: The kinds of machine `just author-playable-world` is run on, as `platform.machine()` names them.
MADE_ON = ("x86_64", "AMD64")
#: The gate stands across the road at this z; the player starts at 41 and walks towards 0.
GATE = 22.0
#: The guard stands at this x behind a wall whose near face is at the second.
GUARD, WALL = 35.0, 31.0
#: That wall's shape, and the name a refusal gives the level's navigation.
GUARDED_BY = "assets/primitives/GuardWall.cyprim"
NAVIGATION = "navigation world 1"
#: Who acts in the level, and find each other by "../Name"; and where act_below puts what they are below.
ACTORS = ("Player", "Crate", "Button", "Gate", "Beacon", "Relic", "Lair", "Guard")
CAMP = (10.0, 0.0, 30.0)
#: Two frames of the recording between which the guard is on its way.
CHASING = (640, 645)
#: Where act_drawn looks at the embers and at the guard from, and which way.
FIRE_EYE, GUARD_EYE = ("22,1.9,28", "-0.18,-0.2,-1"), ("35,1.4,15.8", "0,0.1,-1")
#: Where its pictures, 320 by 180, have them.
EMBERS, GUARD_BOX = (65, 20, 135, 120), (100, 90, 220, 180)


def importer(build_dir: Path) -> Path:
    """What the editor imports the level's texture with; it looks for one above the project."""
    found = build_dir / "tools" / "import" / package.exe("cy_import_cli", package.host_target())
    expect(found.is_file(), f"{found} was not built")
    return found


def bake_rigs(build_dir: Path, project: Path, scratch: Path) -> None:
    """Every animation graph of the level, on the character it is beside: what the editor's animation
    panel does through its running engine, which a script's headless editor has not."""
    baker = next((build_dir / "samples" / GAME.directory).rglob(
        package.exe("cy_world_rig_bake", package.host_target())), None)
    expect(baker is not None, "cy_world_rig_bake was not built")
    for graph in sorted((project / "characters").glob("*.cyanimgraph")):
        baked = run([baker, project, graph.relative_to(project),
                     graph.with_suffix(".glb").relative_to(project)], scratch)
        expect(baked.returncode == 0, f"{graph.name} was not baked: {baked.stdout}{baked.stderr}")


def act_author(editor: Path, build_dir: Path, scratch: Path, report: Report,
               scripts: tuple[str, ...] = ("author", "navigation")) -> package.AuthoredWorld:
    project = scratch / "project"
    shutil.rmtree(project, ignore_errors=True)
    shutil.copytree(SAMPLE, project,
                    ignore=shutil.ignore_patterns("worlds", "export", "assets", ".cy"))
    (project / "worlds").mkdir()
    script = scratch / "author.cyscript"
    script.write_text("".join((SAMPLE / f"{name}.cyscript").read_text() for name in scripts)
                      + "file.save\n")
    authored = run([editor, "--headless", "--project", project, "--open", WORLD, "--script", script],
                   scratch, env={**os.environ, "CY_IMPORT_CLI": str(importer(build_dir))})
    expect(authored.returncode == 0, f"the editor did not author the level:\n"
           f"{authored.stdout[-1500:]}{authored.stderr[-1500:]}")
    report.did("the editor makes the level from its script")
    bake_rigs(build_dir, project, scratch)
    return package.export_world(editor, project, WORLD)


def rebake(editor: Path, build_dir: Path, profile: str, runtime: str, scratch: Path,
           report: Report) -> None:
    """The level without a mesh, baked in the editor's window, and the sample's record of it renewed."""
    from bake_window import bake  # Needs the window's own modules, which only this act has a use for.
    level = act_author(editor, build_dir, scratch, report, ("author",))
    shutil.rmtree(level.project / "navigation", ignore_errors=True)
    work = scratch / "bake"
    work.mkdir()
    recorded = bake(level.project, WORLD, work, profile, runtime)
    (SAMPLE / "navigation.cyscript").write_text(
        "# What the editor's bake of world 1 recorded. Written by `just author-playable-world`.\n" + recorded)
    shutil.rmtree(SAMPLE / "navigation", ignore_errors=True)
    shutil.copytree(level.project / "navigation", SAMPLE / "navigation")
    report.did("the editor bakes the level's navigation")


def one_colour(world: package.AuthoredWorld, project: Path) -> package.AuthoredWorld:
    """A copy of `world` in which every graph is the level's one of a single colour, which no shader
    has to be compiled for."""
    shutil.copytree(world.project, project)
    for graph in (project / "materials").glob("*.cygraph"):
        shutil.copyfile(world.project / "materials" / "signal.cygraph", graph)
    return package.AuthoredWorld(project, project / world.export.relative_to(world.project))


def packageable(build: package.Build, world: package.AuthoredWorld, scratch: Path,
                report: Report) -> package.AuthoredWorld:
    """`world` where this build has a shader compiler. Where it has none, the level is refused, and
    this is its copy in one colour."""
    target = package.host_target()
    if package.cook_says(package.cook_in(build.directory, target)).get("compiler") != "none":
        return world
    nowhere = scratch / "no-builds"
    nowhere.mkdir()
    try:
        package.cook_world(build, world, scratch / "uncompiled", target, trees=nowhere)
    except package.PackageError as refusal:
        expect("shader compiler" in str(refusal), f"the level was refused otherwise: {refusal}")
        report.did("with no shader compiler the level's own materials are refused")
    else:
        raise Failed("a build with no shader compiler packaged the level's materials")
    return one_colour(world, scratch / "one-colour")


def made_files(world: package.AuthoredWorld) -> list[tuple[Path, Path]]:
    """Everything the script and the export write, and where the sample keeps it."""
    shapes = sorted((world.project / "assets").rglob("*.cyprim"))
    shapes += sorted((world.project / ".cy" / "cooked").glob("*.cyasset"))
    shapes += sorted(path for folder in ("textures", "characters")
                     for path in (world.project / folder).glob("*.import"))
    shapes += sorted(path for path in (world.project / ".cy/cooked/animation").rglob("*")
                     if path.is_file())
    return [(world.project / WORLD, SAMPLE / WORLD), (world.export, EXPORT),
            *((shape, SAMPLE / shape.relative_to(world.project)) for shape in shapes)]


def as_kept(made: Path, kept: Path, machine: str) -> bool:
    """Byte for byte, except what is cooked, whose last digits are the machine's: an image's smaller
    levels are filtered through `pow`, and an animation clip drops the keys that an angle, rounded,
    says it can do without. Elsewhere than the kind of machine the sample is made on, a clip may
    then keep a few keys more or fewer. What each is made from is in the import record beside its
    source, which is compared byte for byte everywhere."""
    if made.suffix != ".cyasset":
        return made.read_bytes() == kept.read_bytes()
    difference = abs(made.stat().st_size - kept.stat().st_size)
    return difference == 0 or (machine not in MADE_ON and difference <= kept.stat().st_size // 10)


def act_current(world: package.AuthoredWorld, report: Report) -> None:
    for made, kept in made_files(world):
        expect(kept.is_file() and as_kept(made, kept, platform.machine()),
               f"{kept.relative_to(ROOT)} is not what its script makes; "
               "run `just author-playable-world`")
    report.did("the committed level is the one its script makes, exported")


def act_package(build: package.Build, world: package.AuthoredWorld, scratch: Path,
                report: Report) -> Path:
    artefact = package.package(GAME, package.host_target(), build, scratch / "artefact", None, world)
    root = unpack(artefact, scratch / "unpacked")
    names = [path.relative_to(root).as_posix() for path in root.rglob("*") if path.is_file()]
    source = [name for name in names if re.search(r"\.(swift|swiftmodule|cyworld|cyscript)$|swiftc", name)]
    expect(not source, f"the package carries source: {source}")
    expect(any(name.endswith(package.MODULE) for name in names), "the package carries no module")
    authored = [name for name in names if re.search(r"\.(glb|cyanimgraph|cyvfxdoc|cyvfxmodule)$", name)]
    expect(not authored, f"the package carries what only the editor reads: {authored}")
    report.did("the level is packaged with its module and no source", f"{len(names)} files")
    return root


def played(command: list, scratch: Path, name: str, script: Path | None, trace: Path | None = None,
           environment: dict | None = None, audio: str = "off",
           frames: int = 1000) -> tuple[str, subprocess.CompletedProcess]:
    state = scratch / f"{name}.state"
    full = [*command, "--play", "--headless", "--fixed-clock", "--frames", frames, "--audio", audio,
            "--state", state]
    if script is not None:
        full += ["--input-script", script]
    if trace is not None:
        full = ["strace", "-f", "-qq", "-e", "trace=open,openat,execve", "-o", trace, *full]
    result = run(full, scratch, env=environment)
    expect(result.returncode == 0 and state.is_file(),
           f"{name}: exit {result.returncode}\n{result.stdout[-800:]}{result.stderr[-1500:]}")
    return state.read_text(), result


def floats(state: str, label: str) -> list[float]:
    """The numbers on `label`'s line, which the state holds as the hexadecimal of their bits."""
    line = next((line for line in state.splitlines() if line.startswith(label + " ")), None)
    expect(line is not None, f"the state has no '{label}'")
    return [struct.unpack(">f", bytes.fromhex(word))[0]
            for word in re.findall(r"\b[0-9a-f]{8}\b", line[len(label):])]


def whole(state: str, label: str) -> int:
    return int(re.search(rf"^{re.escape(label)} (-?\d+)$", state, re.MULTILINE).group(1))


def act_play(root: Path, world: package.AuthoredWorld, scratch: Path, report: Report) -> str:
    game = [executable_of(root, YARD)]
    traced = strace() is not None
    trace = scratch / "trace.txt" if traced else None
    environment = clean_environment(scratch / "user", traced=traced)
    first, _ = played(game, scratch, "first", INPUT, trace, environment)
    second, _ = played(game, scratch, "second", INPUT, None, environment)
    expect(first == second, "the same input gave two different runs")
    strikes = whole(first, "export GateButton.strikes")
    opened = floats(first, "export GateButton.opened")[0]
    player = floats(first, "node Player")
    expect(strikes > 0, "the crate never struck the post")
    expect(abs(opened - 2.6) < 1e-5, f"the gate rose {opened} m, not the 2.6 m its author asked for")
    expect(player[2] < GATE - 1.0, f"the player stopped at z={player[2]:.2f}, before the gate")
    report.did("the player pushes the crate, the gate opens and they walk through",
               f"{strikes} strikes, gate up {opened:.2f} m, player at z={player[2]:.2f}")
    report.did("the same input gives the same digest twice", first.splitlines()[0])
    act_heard(game, first, scratch, environment, report)
    guard = floats(first, "node Guard")
    walked = floats(first, "export Guard.walked")[0]
    visits = [whole(first, f"export Lair.{count}") for count in ("entered", "left")]
    expect(visits == [1, 1], f"the player came into the lair and left it {visits} times, not once each")
    expect(re.search(r"^export Guard\.caught (1|true)$", first, re.MULTILINE) is not None,
           f"the guard stopped at x={guard[0]:.1f} z={guard[2]:.1f} without catching the player")
    relic = floats(first, "node Relic")
    expect(abs(relic[2] - player[2]) < 0.2 and 1.0 < relic[1] - player[1] < 2.0,
           f"the relic is at y={relic[1]:.1f} z={relic[2]:.1f}, not above the player")
    straight = GUARD - guard[0]
    expect(guard[0] < WALL and walked > straight + 1.0,
           f"the guard walked {walked:.1f} m to a place {straight:.1f} m off: through its wall")
    report.did("the player takes the relic and the guard comes round its wall for them",
               f"{walked:.1f} m walked, {straight:.1f} m off")
    idle, _ = played(game, scratch, "idle", None, None, environment)
    expect(whole(idle, "export GateButton.strikes") == 0, "the gate opened with nobody playing")
    expect(floats(idle, "export Guard.walked")[0] < 0.05, "the guard left its post for nobody")
    if not traced:
        report.not_evaluated("the game opens no file outside its installation",
                             "Linux's strace is not on this machine")
        return first
    opened_files = re.findall(r'(?:open|openat|execve)\([^"]*"([^"]+)"', trace.read_text())
    reached = sorted({path for path in opened_files if path != str(INPUT) and
                      path.startswith((f"{ROOT}/", f"{world.project}/"))})
    expect(not reached, "the game opened files outside its installation:\n  " + "\n  ".join(reached))
    report.did("the game opens no file of the checkout or the project",
               f"{len(opened_files)} opens traced")
    return first


def act_heard(game: list, silent: str, scratch: Path, environment: dict, report: Report) -> None:
    """The same run with an output device: a thread that mixes, with no sound card behind it."""
    state, result = played(game, scratch, "heard", INPUT, None, environment, audio="simulated")
    line = next((line for line in result.stdout.splitlines() if line.startswith("play audio ")), "")
    peak = re.search(r" backend=miniaudio-simulated .* peak=([\d.]+)", line)
    expect(peak is not None and float(peak.group(1)) > 0.01, f"the level was not heard: {line!r}")
    expect(state == silent, "the level heard is not the level played in silence")
    report.did("the level is heard, and plays the same as in silence", f"peak {peak.group(1)}")


def play_reference(build: package.Build) -> Path:
    """The editor's Play mode without the editor."""
    found = list((build.directory / "samples" / GAME.directory).rglob(
        package.exe("cy_world_play_reference", package.host_target())))
    expect(bool(found), "cy_world_play_reference was not built")
    return found[0]


def name_hash(name: str) -> int:
    """CY_NAME_HASH of cy_abi.h: what the state calls an animator's state by."""
    value = 14695981039346656037
    for byte in name.encode():
        value = (value ^ byte) * 1099511628211 % (1 << 64)
    return value


def shown_state(state: str) -> tuple[int, int]:
    """The animation the guard is in, and the one it is changing to: 0 for none."""
    line = re.search(r"^animator Guard ([0-9a-f]{16}) ([0-9a-f]{16}) ", state, re.MULTILINE)
    expect(line is not None, "the guard is not animated")
    return int(line.group(1), 16), int(line.group(2), 16)


def act_animated(root: Path, caught: str, scratch: Path, report: Report) -> None:
    """The guard on its way, two frames apart: it jogs, facing where it goes. At the end it stands."""
    environment = clean_environment(scratch / "user", traced=False)
    before, after = (played([executable_of(root, YARD)], scratch, f"chasing-{frames}", INPUT, None,
                            environment, frames=frames)[0] for frames in CHASING)
    # Both frames are after a new path to the player: one that began its jog again would be changing to it.
    expect(shown_state(before) == shown_state(after) == (name_hash("jog"), 0),
           "the guard does not jog on while it walks its path")
    expect(shown_state(caught) == (name_hash("idle"), 0),
           "the guard does not stand once it has caught the player")
    (x, _, z), (_, sine, _, cosine) = (floats(after, "node Guard")[part] for part in (slice(3), slice(3, 7)))
    from_x, _, from_z = floats(before, "node Guard")[:3]
    went = math.hypot(x - from_x, z - from_z)
    expect(went > 0.05, f"the guard is not on its way at frame {CHASING[1]}")
    # Half the angle about the vertical; at none it faces -Z.
    along = -((x - from_x) * 2 * sine * cosine + (z - from_z) * (cosine ** 2 - sine ** 2)) / went
    expect(along > 0.8, f"the guard faces {along:.2f} of the way it goes")
    report.did("the guard jogs on its way, facing it, and stands at its end")


def drawn(root: Path, scratch: Path, name: str, ticks: int, eye: tuple[str, str]) -> tuple[Path, int] | None:
    """The package's picture after `ticks` steps, and the motes in it; None where nothing can draw it."""
    picture = scratch / f"{name}-{ticks}.png"
    told = run([executable_of(root, YARD), "--picture", picture, "--size", "320x180", "--at", eye[0],
                "--look", eye[1], "--fov", "0.9", "--seconds", "0", "--ticks", ticks], scratch,
               env=clean_environment(scratch / "user", traced=False))
    if "no Vulkan device" in told.stderr:
        return None
    expect(told.returncode == 0, f"the game drew nothing: {told.stdout}{told.stderr}")
    shown = re.search(r"characters=1 effects=1 particles=(\d+)", told.stdout)
    expect(shown is not None, f"not shown: {told.stdout}")
    return picture, int(shown.group(1))


def warm(picture, box: tuple[int, int, int, int]) -> int:
    """The pixels of `box` that are as orange as an ember; nothing else there is."""
    return sum(red > blue + 90 for red, _, blue in picture.crop(box).getdata())


def armour(picture, box: tuple[int, int, int, int]) -> set[tuple[int, int]]:
    """Where a box of a picture is the dark blue of the guard, which nothing else there is."""
    left, top, right, bottom = box
    return {(x, y) for y in range(top, bottom) for x in range(left, right)
            for red, green, blue in [picture.getpixel((x, y))]
            if blue < 140 and blue > 1.6 * red and blue > 1.25 * green}


def act_drawn(root: Path, scratch: Path, report: Report) -> None:
    """The embers after 1, 20 and 120 steps, and the guard at its post after 60, when it has come down on
    the ground, and 120. The embers are simulated in every second step, and their object asks for three
    motes each time where their document says two: none after one step, 30 after 20."""
    fire = [drawn(root, scratch, "embers", ticks, FIRE_EYE) for ticks in (1, 20, 120)]
    post = [drawn(root, scratch, "guard", ticks, GUARD_EYE) for ticks in (60, 120)]
    if None in fire or None in post:
        report.not_evaluated("the package draws its character and effect", "no Vulkan device")
        return
    particles = [count for _, count in fire]
    expect(particles[:2] == [0, 30] and particles[2] > 100,
           f"after 1, 20 and 120 steps the game drew {particles} motes, not 0, 30 and over 100")
    report.did("the package draws its character posed, and as many motes as its effect's object asks",
               f"{particles[2]} after two seconds")
    try:
        from PIL import Image
    except ImportError:
        report.not_evaluated("the guard and the embers move in the picture", "Pillow is not installed")
        return

    def read(picture: tuple[Path, int]):
        return Image.open(picture[0]).convert("RGB")

    glowing = [warm(read(picture), EMBERS) for picture in (fire[0], fire[-1])]
    expect(glowing[0] == 0 and glowing[1] > 15, f"the embers' pixels went from {glowing[0]} to "
           f"{glowing[1]}: they are not in the picture")
    before, after = (armour(read(picture), GUARD_BOX) for picture in post)
    expect(min(len(before), len(after)) > 1000,
           f"the guard is {len(before)} and {len(after)} pixels: it is not drawn at its post")
    # The grass before its boots changes some 20 pixels of one that is not posed; its breath, over 300.
    breath = len(before ^ after)
    expect(breath > 100, f"a second of breathing changed {breath} of the guard's pixels")
    report.did("the embers are in the picture over their fire, and the guard breathes at its post",
               f"{glowing[1]} pixels of embers")


def act_as_play(build: package.Build, world: package.AuthoredWorld, packaged: str, scratch: Path,
                report: Report) -> None:
    module = build.directory / "world-module" / "out" / package.MODULE
    reference, _ = played([play_reference(build), "--source", world.export, "--project", world.project,
                           "--module", module], scratch, "editor-play", INPUT)
    differs = next((pair for pair in zip(packaged.splitlines(), reference.splitlines())
                    if pair[0] != pair[1]), None)
    expect(packaged == reference, f"the package and Play mode differ, first at {differs}")
    report.did("the editor's Play mode gives the same world at every tick",
               f"{len(reference.splitlines()) - 1} values")


def turned(one: list[float], other: list[float]) -> list[float]:
    """The product of two rotations, each x, y, z, w."""
    (ax, ay, az, aw), (bx, by, bz, bw) = one, other
    return [aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz]


#: The same, a quarter turn about the vertical: the camp's.
QUARTER = [0.0, math.sqrt(0.5), 0.0, math.sqrt(0.5)]


def words(numbers) -> str:
    return " ".join(f"{number:.7f}" for number in numbers)


def under_the_camp(block: str, rotation: str, translation: str) -> str:
    """A node's block with its place, which was in the world, under the camp."""
    placed = re.search(rf"^    field {rotation} (.+)\n    field {translation} (.+)$", block, re.MULTILINE)
    turn, (x, y, z) = ([float(word) for word in part.split()] for part in placed.groups())
    back = [-QUARTER[0], -QUARTER[1], -QUARTER[2], QUARTER[3]]
    return block.replace(placed.group(0),
                         f"    field {rotation} {words(turned(back, turn))}\n"
                         f"    field {translation} {words((CAMP[2] - z, y - CAMP[1], x - CAMP[0]))}")


def below_a_camp(text: str) -> str:
    """A world document with ACTORS below a new object at CAMP, a quarter turn about the vertical, and
    each of them where it was."""
    transform, rotation, translation, scale = re.search(
        r'^type (\d+) runtime "Transform"\n  field (\d+) .*\n  field (\d+) .*\n  field (\d+) ',
        text, re.MULTILINE).groups()
    head, *blocks = re.split(r"^(?=node )", text, flags=re.MULTILINE)
    # A node's number is its place in the file, and a parent is before what is below it.
    camp = next(index for index, block in enumerate(blocks) if '"Player"' in block.splitlines()[0])
    for index, block in enumerate(blocks[camp:], camp):
        parent, name = re.match(r'node \d+ (-|\d+) "[^"]*" "([^"]*)"\n', block).groups()
        expect(parent == "-", f"'{name}' is below another object, which this does not renumber")
        if name in ACTORS:
            parent, block = str(camp), under_the_camp(block, rotation, translation)
        blocks[index] = re.sub(r"^node \d+ \S+", f"node {index + 1} {parent}", block)
    blocks.insert(camp, f'node {camp} - "" "Camp"\n  component {transform}\n    field {rotation} {words(QUARTER)}\n'
                        f"    field {translation} {words(CAMP)}\n    field {scale} 1 1 1\n")
    return head + "".join(blocks)


def act_below(editor: Path, build: package.Build, world: package.AuthoredWorld, packaged: str,
              scratch: Path, report: Report) -> None:
    """The level with its actors below a turned object: each behaviour starts and looks from where its node
    stands in the world. The relic is left out of what is asked: the lair puts it at a place under its parent."""
    project = scratch / "below"
    shutil.copytree(world.project, project)
    level = project / WORLD
    level.write_text(below_a_camp(level.read_text()))
    export = package.export_world(editor, project, WORLD).export
    module = build.directory / "world-module" / "out" / package.MODULE
    state, _ = played([play_reference(build), "--source", export, "--project", project, "--module", module],
                      scratch, "below", INPUT)
    began, _ = played([play_reference(build), "--source", export, "--project", project, "--module", module],
                      scratch, "below-began", INPUT, frames=1)
    stood = floats(began, "node Player")
    expect(math.dist(stood[::2][:2], (24.0, 41.0)) < 0.01, f"the player started at {stood[:3]}, not where they stand")
    expect(whole(state, "export GateButton.strikes") > 0,
           "below a turned object the player's crate never struck the post")
    expect(re.search(r"^export Guard\.caught (1|true)$", state, re.MULTILINE) is not None,
           "below a turned object the guard did not catch the player")
    apart = math.dist(floats(state, "node Player")[:3], floats(packaged, "node Player")[:3])
    expect(apart < 0.2, f"below a turned object the player ended {apart:.1f} m from where they did")
    report.did("below a moved and turned object the level plays as it did", f"the player ends {apart:.3f} m off")


def act_own_input(build: package.Build, world: package.AuthoredWorld, packaged: str, scratch: Path,
                  report: Report) -> None:
    """Cooked as the packager does, and played by the binary it ships with the module it compiled."""
    own = one_colour(world, scratch / "own-input")
    project = own.project
    actions = project / "game" / "input" / "actions.cyinput"
    actions.parent.mkdir(parents=True)
    shutil.copyfile(STARTING_INPUT.with_suffix(".cyinput-ids"), actions.with_suffix(".cyinput-ids"))
    text = STARTING_INPUT.read_text()
    script = INPUT.read_text()
    for old, new in (("w", "f1"), ("a", "1"), ("d", "2")):
        expect(f"keyboard/{old} " in text, f"{STARTING_INPUT.name} does not bind {old}")
        text = text.replace(f"keyboard/{old} ", f"keyboard/{new} ")
        script = re.sub(rf"key {old} ", f"key {new} ", script)
    actions.write_text(text)
    own_script = scratch / "own.input"
    own_script.write_text(script)
    cooked = scratch / "own-cooked"
    package.cook_world(build, own, cooked, package.host_target())
    module = build.directory / "world-module" / "out" / package.MODULE
    game = [build.directory / "samples" / GAME.directory / package.exe(GAME.binary, package.host_target()),
            "--world", cooked, "--module", module]
    environment = clean_environment(scratch / "user", traced=False)
    state, _ = played(game, scratch, "own", own_script, None, environment)
    expect(state == packaged, "the project's own keys did not play the level as the engine's do")
    deaf, _ = played(game, scratch, "deaf", INPUT, None, environment)
    expect(whole(deaf, "export GateButton.strikes") == 0, "the engine's keys still play the level")
    in_play, _ = played([play_reference(build), "--source", own.export, "--project", project, "--module", module],
                        scratch, "own-play", own_script)
    expect(in_play == state, "Play and the package read the project's actions differently")
    report.did("a project's own keys play the level, in the game and in Play, and the engine's do not")

    actions.write_text(text + "  control keyboard/hyper\n")
    line = f"game/input/actions.cyinput:{len(text.splitlines()) + 1}"
    try:
        package.cook_world(build, own, scratch / "refused-input", package.host_target())
    except package.PackageError as refusal:
        expect(line in str(refusal), f"the refusal does not name {line}: {refusal}")
        report.did("a bad line in them is refused when packaging", line)
    else:
        raise Failed("a project whose input has a bad line was packaged")


def altered(world: package.AuthoredWorld, scratch: Path, name: str, file: str, old: str,
            new: str) -> package.AuthoredWorld:
    # What is wrong is not in a material, so no time goes on shaders.
    broken = one_colour(world, scratch / name)
    project = broken.project
    text = (project / file).read_text()
    expect(old in text, f"{file} has no {old!r}")
    (project / file).write_text(text.replace(old, new))
    return broken


def flip_middle(file: Path) -> None:
    whole_bytes = file.read_bytes()
    middle = len(whole_bytes) // 2
    file.write_bytes(whole_bytes[:middle] + bytes([whole_bytes[middle] ^ 1]) + whole_bytes[middle + 1:])


def act_refused(build: package.Build, world: package.AuthoredWorld, scratch: Path,
                report: Report) -> None:
    mesh = next((world.project / "navigation").glob("*.cynavmesh")).relative_to(world.project)
    widened = altered(world, scratch, "widened", GUARDED_BY, "extent 0.6", "extent 1.6")
    absent, damaged = (altered(world, scratch, name, WORLD, "", "") for name in ("absent", "damaged"))
    (absent.project / mesh).unlink()
    flip_middle(damaged.project / mesh)
    lacking = altered(world, scratch, "lacking", "game/Yard.swift", "Beacon.self,", "")
    ranged = altered(world, scratch, "ranged", "game/GateButton.swift",
                     "@Export(range: 0...10) var lift", "@Export(range: 0...1) var lift")
    unheard = altered(world, scratch, "unheard", "game/audio/cues/gate.cycue", "gate.wav", "gone.wav")
    broken_icon = altered(world, scratch, "broken-icon", "project.json", '"icon.png"', '"broken.png"')
    whole_icon = (SAMPLE / "icon.png").read_bytes()
    (broken_icon.project / "broken.png").write_bytes(whole_icon[:len(whole_icon) // 2])
    unnameable = altered(world, scratch, "unnameable", "project.json", '"Yard"', '"The Yard: Two"')
    for what, project, names in (("a name no file can have", unnameable, ("The Yard: Two", "':'")),
                                 ("an icon that does not decode", broken_icon, ("broken.png",)),
                                 ("a class the module lacks", lacking, ("Beacon",)),
                                 ("a cue with no clip", unheard, ("gate.cycue", "gone.wav")),
                                 ("an export out of its range", ranged, ("Button", "lift")),
                                 ("a wall changed after its bake", widened, (NAVIGATION, "stale")),
                                 ("a missing mesh", absent, (NAVIGATION, "missing")),
                                 ("a damaged mesh", damaged, (NAVIGATION, "damaged"))):
        try:
            package.package(GAME, package.host_target(), build, scratch / "refused", None, project)
        except package.PackageError as refusal:
            told = str(refusal).strip().splitlines()[-1]
            expect(all(name in told for name in names), f"{what}: {refusal}")
            report.did(f"{what} is refused when packaging", told)
        else:
            raise Failed(f"{what} was packaged")


def act_named(root: Path, scratch: Path, report: Report) -> None:
    """Installed as its README says, in a home of its own, and started as the menu starts it."""
    expect(root.name == f"Yard-0.1.0-linux-{package.architecture()}", f"it unpacks to {root.name}")
    home = scratch / "home"
    programs = home / ".local" / "bin"
    programs.mkdir(parents=True)
    (programs / "yard").symlink_to(root / "bin" / "yard")
    shutil.copytree(root / "share", home / ".local" / "share")
    entry = home / ".local" / "share" / "applications" / "yard.desktop"
    icons = home / ".local" / "share" / "icons" / "hicolor"
    expect((icons / "256x256" / "apps" / "yard.png").read_bytes() == (SAMPLE / "icon.png").read_bytes(),
           "the menu's icon is not the project's")
    validator = shutil.which("desktop-file-validate")
    if validator is not None:
        told = run([validator, entry], scratch)
        expect(told.returncode == 0, f"the menu entry is not valid: {told.stdout}{told.stderr}")
    command = re.search(r"^Exec=(.+)$", entry.read_text(), re.MULTILINE).group(1)
    environment = {**clean_environment(home), "PATH": f"{programs}:{os.environ.get('PATH', '')}"}
    del environment["CY_SHIP_USER_DIR"]
    result = run(["env", command, "--play", "--headless", "--frames", "2"], scratch, env=environment)
    # The headless driver has no window icons, and its own refusal shows that the open window was given one.
    window = f'world window title="Yard" icon=none ({HEADLESS_ICON})'
    expect(result.returncode == 0 and window in result.stdout,
           f"the menu's command: exit {result.returncode}\n{result.stdout[-800:]}{result.stderr[-800:]}")
    kept = {path.relative_to(home).as_posix() for path in home.rglob("*") if path.is_dir()}
    folders = sorted(path for path in kept if path.endswith("/CyberdyneEngine/Yard"))
    expect(bool(folders) and not any("CyberdyneWorld" in path for path in kept),
           f"the player's files are not under the project's name: {sorted(kept)}")
    report.did("the game carries its project's name, version and icon", ", ".join(folders))


def act_checked(root: Path, scratch: Path, report: Report) -> None:
    module = next(root.rglob(package.MODULE))
    whole_bytes = module.read_bytes()
    environment = clean_environment(scratch / "user", traced=False)
    flip_middle(module)
    changed = run([executable_of(root, YARD)], scratch, env=environment)
    module.unlink()
    missing = run([executable_of(root, YARD)], scratch, env=environment)
    module.write_bytes(whole_bytes)
    for what, result in (("altered", changed), ("missing", missing)):
        expect(result.returncode != 0 and package.MODULE in result.stderr,
               f"module {what}: exit {result.returncode}, {result.stderr!r}")
    report.did("an altered or a missing module is refused by name at launch")


def act_reported(build: package.Build, world: package.AuthoredWorld, scratch: Path,
                 report: Report) -> None:
    """Cooked and compiled as the packager does, and played by the binary it ships. The archive is
    left out: act_package makes one, and compressing the symbols is most of a package's time."""
    broken = altered(world, scratch, "broken", "game/Beacon.swift",
                     "let here = try", "throw YardError.noGate\n        let here = try")
    cooked = scratch / "broken-cooked"
    package.cook_world(build, broken, cooked, package.host_target())
    module = package.compile_behaviours(build, broken, cooked)
    game = build.directory / "samples" / GAME.directory / package.exe(GAME.binary,
                                                                     package.host_target())
    state, result = played([game, "--world", cooked, "--module", module], scratch, "throwing", INPUT,
                           None, clean_environment(scratch / "user", traced=False))
    told = result.stdout + result.stderr
    expect("Beacon" in told and "noGate" in told, f"nothing named the behaviour:\n{told[-1500:]}")
    expect(whole(state, "export GateButton.strikes") > 0, "the rest of the game stopped")
    report.did("a behaviour that throws is named, and the game goes on")


def play_through(editor: Path, build: package.Build, world: package.AuthoredWorld, scratch: Path,
                 report: Report) -> None:
    act_current(world, report)
    world = packageable(build, world, scratch, report)
    root = act_package(build, world, scratch, report)
    act_named(root, scratch, report)
    packaged = act_play(root, world, scratch, report)
    act_as_play(build, world, packaged, scratch, report)
    act_below(editor, build, world, packaged, scratch, report)
    act_animated(root, packaged, scratch, report)
    act_own_input(build, world, packaged, scratch, report)
    act_drawn(root, scratch, report)
    act_checked(root, scratch, report)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir")
    parser.add_argument("--profile", required=True, help="the profile the editor was built in")
    parser.add_argument("--runtime", default="", help="the editor's engine, for --update")
    parser.add_argument("--update", action="store_true", help="rewrite the level from its script")
    parser.add_argument("--faults", action="store_true", help="run smoke.playable_world_faults")
    arguments = parser.parse_args(argv)
    report = Report()
    try:
        with tempfile.TemporaryDirectory(prefix="cy-playable-world-") as scratch_name:
            scratch = Path(scratch_name).resolve()
            editor = built_editor(arguments.profile)
            build_dir = Path(arguments.build_dir or ROOT / "build" / arguments.profile).resolve()
            if arguments.update:
                rebake(editor, build_dir, arguments.profile, arguments.runtime, scratch, report)
            world = act_author(editor, build_dir, scratch, report)
            if arguments.update:
                for folder in ("assets", ".cy/cooked"):
                    shutil.rmtree(SAMPLE / folder, ignore_errors=True)
                for made, kept in made_files(world):
                    kept.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(made, kept)
                return 0
            build = package.Build.of(build_dir)
            if arguments.faults:
                act_reported(build, world, scratch, report)
                act_refused(build, world, scratch, report)
            else:
                play_through(editor, build, world, scratch, report)
    except (Failed, package.PackageError, package.release.ReleaseError,
            subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
