#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Make the soldiers and the buildings of samples/12-rts from their published originals.

All are CC0 1.0: System G6's modular characters and their motions, Daniel Andersson's gatehouse and houses, a
kite shield and a longbow, each as its author published it on OpenGameArt. They become, in the project:

    characters/<unit>.glb           swordsman, archer and worker: one skinned mesh, its skeleton and its clips,
                                    with a material for each side
    characters/<unit>.cyanimgraph   the states the game plays, one for each clip
    models/buildings.glb            keep, tower, barracks, storehouse and a banner, and the materials of both sides
    models/plan-<building>.glb      where one would stand, in one colour

    python3 tools/content/make_rts_models.py --originals DIR [--blender PATH] [--check]

`--originals` holds the archives under the names `models/originals.json` of the project lists, each in any folder below
it; each is checked against its digest before anything in it is read. `--check` compares with the committed
files and writes nothing. Needs Blender 5.2, 7z, Pillow and numpy; a build does not run this.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from rts_glb import Glb, Look, same
from rts_units_layout import SIDES, UNITS
from rts_units_skins import brightness, picture, ramp, resized, skins

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
PROJECT = ROOT / "samples" / "12-rts" / "project"
ORIGINALS = PROJECT / "models" / "originals.json"
GENERATOR = "tools/content/make_rts_models.py"

CHARACTERS = "modular_rpg_characters.7z"
MOTIONS = "modular_rpg_characters_ik_rig_for_animating.7z"
SHIELD, BOW = "Kite-Shield-1.zip", "bow.blend"
GATEHOUSE, HOUSE2, HOUSE3 = (f"{name}Upload_blend.zip" for name in
                             ("76122_GateHouse2", "75861_House2_1", "75862_House3"))
SKINS = "modular_rpg_characters/textures"
#: What is read of each archive.
MEMBERS = {
    CHARACTERS: "modular_rpg_characters/human_male.blend",
    MOTIONS: "modular_rpg_characters_IK_rig_for_animating/animations_bake_human_male.blend",
    SHIELD: "Kite Shield 1.fbx",
    BOW: "bow.blend",
    GATEHOUSE: "76122_GateHouse2Upload_blend/GateHouse2Upload.blend",
    HOUSE2: "House2_1Upload.blend",
    HOUSE3: "House3Upload.blend",
}
SHIELD_SKIN = "Kite Shield 1/Textures 1/Kite Shield 1.png"
#: Edge of a building's pictures.
EDGE = 512
#: The colour a side's shingles go toward, and how far; and that of the beast on its flag.
SHINGLES = {"blue": (52, 86, 156), "red": (164, 54, 38)}
PAINTED = 0.8
BEAST = (222, 178, 78)
#: Where a building may stand, linear, and how much of it shines by itself: it reads the same in shadow.
ALLOWED = Look("allowed", rough=0.8, tint=(0.08, 0.75, 0.16), shines=0.35)


# --- Originals --------------------------------------------------------------------------------------------


def unpack(originals: Path, folder: Path) -> dict[str, Path]:
    """Each archive's own folder below `folder`, once its digest is right."""
    out = {}
    for name, digest in json.loads(ORIGINALS.read_text()).items():
        path = next(originals.rglob(name), None)
        if path is None:
            raise SystemExit(f"{name} is not in {originals}; samples/12-rts/project/models/PROVENANCE.md says where it "
                             "was published")
        found = hashlib.sha256(path.read_bytes()).hexdigest()
        if found != digest:
            raise SystemExit(f"{name}: {found} is not the digest originals.json records")
        out[name] = folder / path.stem
        out[name].mkdir(parents=True)
        if path.suffix == ".blend":
            (out[name] / name).write_bytes(path.read_bytes())
        else:
            subprocess.run(["7z", "x", "-y", f"-o{out[name]}", str(path)], check=True, stdout=subprocess.DEVNULL)
    return out


def blender(program: str, script: str, made: Path, **paths: Path) -> None:
    command = [program, "-b", "--factory-startup", "--disable-autoexec", "-noaudio", "--python-exit-code", "1",
               "--python", str(HERE / script), "--"]
    for name, path in paths.items():
        command += [f"--{name}", str(path)]
    done = subprocess.run([*command, "--out", str(made)], cwd=made, capture_output=True, text=True)
    if done.returncode != 0:
        raise SystemExit(f"{script} failed:\n{done.stdout[-3000:]}{done.stderr[-3000:]}")
    for line in done.stdout.splitlines():
        if line.startswith(("RUN", "UNIT", "BUILDING")):
            print(line)


# --- Units ------------------------------------------------------------------------------------------------


def unit_files(made: Path, sources: dict[str, bytes]) -> dict[Path, bytes]:
    clips = json.loads((made / "clips.json").read_text())
    out = {}
    for name, unit in UNITS.items():
        model = Glb.read((made / f"{name}.glb").read_bytes())
        for clip, seconds in model.clips().items():
            if abs(seconds - clips[name][clip]["seconds"]) > 0.002:
                raise SystemExit(f"{name}'s {clip} takes {seconds:.3f} s and not {clips[name][clip]['seconds']:.3f}")
        model.dress([Look(side, colour=side, orm="orm", metal=1.0) for side in SIDES], skins(unit, sources, SIDES))
        out[PROJECT / "characters" / f"{name}.glb"] = model.bytes(GENERATOR)
        out[PROJECT / "characters" / f"{name}.cyanimgraph"] = graph(name, clips[name]).encode()
    return out


def graph(name: str, clips: dict[str, dict]) -> str:
    """The states of a unit: one for each clip, and `idle` first, which is what it starts in."""
    lines = ["cygraph 1", f'graph "{name}" version 1', "capability", "deterministic true"]
    order = sorted(clips, key=lambda clip: (clip != "idle", clip))
    for index, clip in enumerate(order):
        seconds, loop = f"{clips[clip]['seconds']:.7g}", int(clips[clip]["loop"])
        lines += [
            f'node {2 * index + 1} "pose.clip" v1 {{', f'    prop "clip" : "name" = "{clip}"',
            f'    prop "duration" : "float" = ({seconds}, 0, 0, 0, 0)', '    prop "events" : "name" = ""',
            f'    prop "loop" : "bool" = (0, 0, 0, 0, {loop})', '    prop "time_parameter" : "name" = (0, 0, 0, 0, 0)',
            "}", f'node {2 * index + 2} "pose.state" v1 {{', f'    prop "name" : "name" = "{clip}"', "}"]
    lines += [f'link {2 * index + 1} "pose" -> {2 * index + 2} "pose"' for index in range(len(order))]
    lines += [f"layout {2 * index + column + 1} at {16 + 214 * column} {16 + 244 * index}"
              for index in range(len(order)) for column in (0, 1)]
    return "\n".join(lines) + "\n"


# --- Buildings --------------------------------------------------------------------------------------------


def painted(pixels: np.ndarray, colour: tuple[int, int, int], share: float) -> np.ndarray:
    """`pixels` toward `colour`, with their light and dark."""
    light = brightness(pixels)
    shade = (light / np.percentile(light, 85))[..., None]
    return pixels + (np.clip(np.array(colour) / 255.0 * shade, 0, 1) - pixels) * share


def flag(pixels: np.ndarray, colour: tuple[int, int, int]) -> np.ndarray:
    """The pack's black beast on yellow, as a golden one on the side's colour."""
    cloth = ramp(pixels[..., 0] - pixels[..., 2], 0.15, 0.4)[..., None]
    # The flag hangs in the middle of its picture, and the rest is empty.
    hangs = np.flatnonzero((cloth[..., 0] > 0.5).mean(axis=0) > 0.6)
    cloth = cloth[:, hangs[0] + 2 : hangs[-1] - 1]
    return np.array(BEAST) / 255.0 * (1 - cloth) + np.array(colour) / 255.0 * cloth


def trim(door: np.ndarray, window: np.ndarray, log: np.ndarray) -> np.ndarray:
    """What a building has little of, in one picture: a door, a window, the end of a beam, iron and the dark."""
    half = EDGE // 2
    out = np.zeros((EDGE, EDGE, 3), dtype=np.float32)
    # Dull glass: its blue is a side's, and both sides have windows.
    glass = 0.35 * window + 0.35 * brightness(window)[..., None]
    out[:half, :half], out[:half, half:] = resized(door, (half, half)), resized(glass, (half, half))
    out[half:, :half] = resized(log, (half, half))
    out[half:, half : half + half // 2] = 0.24
    out[half:, half + half // 2 :] = 0.03
    return out


def building_files(made: Path) -> dict[Path, bytes]:
    plain = {path.stem: picture(path.read_bytes()) for path in made.glob("*.picture")}
    pixels = {name: resized(plain[name], (EDGE, EDGE)) for name in ("stone", "wood", "plaster", "brick")}
    pixels["trim"] = trim(plain["door"], plain["window"], plain["log"])
    for side, colour in SIDES.items():
        roof = resized(plain["roof"], (EDGE, EDGE))
        pixels[f"roof-{side}"] = painted(roof, SHINGLES[side], PAINTED)
        pixels[f"flag-{side}"] = resized(flag(plain["flag"], colour), (EDGE // 2, EDGE // 2))
    bytewise = {name: np.rint(np.clip(value, 0, 1) * 255).astype(np.uint8) for name, value in pixels.items()}
    model = Glb.read((made / "buildings.glb").read_bytes())
    # Blender's names for what one side has are the blue ones here, and red's come after all others.
    for material in model.document["materials"]:
        if material["name"] in ("roof", "flag"):
            material["name"] += "-blue"
    looks = [Look(name, colour=name, rough=rough) for name, rough in
             (("stone", 0.92), ("wood", 0.85), ("plaster", 0.95), ("brick", 0.92), ("trim", 0.7),
              ("roof-blue", 0.8), ("flag-blue", 0.95), ("roof-red", 0.8), ("flag-red", 0.95))]
    model.dress(looks, bytewise)
    out = {PROJECT / "models" / "buildings.glb": model.bytes(GENERATOR)}
    for path in sorted(made.glob("plan-*.glb")):
        plan = Glb.read(path.read_bytes())
        plan.dress([ALLOWED], {})
        out[PROJECT / "models" / path.name] = plan.bytes(GENERATOR)
    return out


def make(program: str, originals: Path, folder: Path) -> dict[Path, bytes]:
    unpacked = unpack(originals, folder / "in")
    paths = {name: unpacked[name] / member for name, member in MEMBERS.items()}
    made = folder / "out"
    made.mkdir()
    blender(program, "rts_units_blender.py", made, characters=paths[CHARACTERS], rig=paths[MOTIONS],
            shield=paths[SHIELD], bow=paths[BOW])
    blender(program, "rts_buildings_blender.py", made, gatehouse=paths[GATEHOUSE], house2=paths[HOUSE2],
            house3=paths[HOUSE3])
    sources = {path.stem: path.read_bytes() for path in (unpacked[CHARACTERS] / SKINS).glob("*.png")}
    sources["kite"] = (unpacked[SHIELD] / SHIELD_SKIN).read_bytes()
    return unit_files(made, sources) | building_files(made)


def is_current(path: Path, data: bytes) -> bool:
    if not path.is_file():
        return False
    return same(path.read_bytes(), data) if path.suffix == ".glb" else path.read_bytes() == data


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--originals", type=Path, required=True)
    parser.add_argument("--blender", default="blender")
    parser.add_argument("--check", action="store_true", help="compare with what is committed")
    options = parser.parse_args()
    with tempfile.TemporaryDirectory() as scratch:
        files = make(options.blender, options.originals.resolve(), Path(scratch))
    differing = [path for path, data in files.items() if options.check and not is_current(path, data)]
    for path, data in files.items():
        if not options.check:
            path.write_bytes(data)
            print(f"{path.relative_to(ROOT)}: {len(data)} bytes")
    for path in differing:
        print(f"{path.relative_to(ROOT)} is not what the originals make", file=sys.stderr)
    return 1 if differing else 0


if __name__ == "__main__":
    sys.exit(main())
