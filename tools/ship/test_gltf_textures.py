#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.gltf_textures — a glTF's textures, imported, drawn in the viewport and in the packaged game.

  1. IMPORTED   the wall tools/content/make_textured_model.py writes cooks to the same textures from files,
                data URIs and a .glb, with nothing left out.
  2. PACKAGED   the game's folder holds each of its textures once, though two images are the same.
                and packaging a model that stands there forty times reads its files once.
  3. THE SAME   the game's picture is, to the bit, that of the viewport's frame.
  4. EXPECTED   and every cell of every swatch is what the wall made without a map there shows.
  5. TAKEN UP   an image changed and imported again keeps its identity, and the game shows it.
  6. A DECAL    of an imported image is packaged with it, and is on the wall in both, inside its box.
  7. THROUGH    a wall is seen through a blended pane and through glass, and the same in both.

`ctest -R smoke.gltf_textures` runs it. `--shots <directory>` keeps the pictures.
"""

from __future__ import annotations

import argparse
import json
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
sys.path.insert(0, str(ROOT / "tools" / "content"))

import make_textured_model as wall  # noqa: E402
import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from authored_level import importer  # noqa: E402

SAMPLE = ROOT / "samples" / "17-authored-world" / "project"
EXPORT = SAMPLE / "export" / "wood.cyground"
SIZE = (640, 360)
#: The wall is above the wood, and nothing else is in the picture.
HEIGHT, DISTANCE, FOV = 60.0, 3.1, 1.0
EYE, LOOK, SECONDS = f"0,{HEIGHT},{DISTANCE}", "0,0,-1", "0.4"
#: How far a cell's mean may be from the expected wall's, in levels of 255. BC7 is worth one or two.
NEAR = 3.0
SLOTS = 16
#: The width of the decal, in metres.
DECAL = 1.0


def import_models(build: package.Build, project: Path, *models: str) -> dict[str, dict]:
    ran = subprocess.run([importer(build.directory), "--project", project, "--out", project / ".cy/cooked",
                          "--cache", project / ".cy/cache", "--json", *models], capture_output=True, text=True)
    expect(ran.returncode == 0, f"the import failed:\n{ran.stdout}{ran.stderr}")
    return {source["source"]: source for source in json.loads(ran.stdout)["sources"]}


def assets(source: dict, kind: str) -> dict[str, str]:
    return {asset["name"]: asset["id"] for asset in source["assets"] if asset["name"].startswith(kind)}


def act_imported(build: package.Build, project: Path, report: Report) -> dict[str, dict]:
    wall.main([str(project / "models"), "--expected"])
    names = [path.relative_to(project).as_posix()
             for pattern in ("*.gltf", "*.glb") for path in sorted((project / "models").glob(pattern))]
    sources = import_models(build, project, *names)
    for name, source in sources.items():
        expect(source["warnings"] == source["errors"] == 0, f"{name}: {source}")
    cooked = {name: {texture: (project / ".cy/cooked" / f"{identity}.cyasset").read_bytes()
                     for texture, identity in assets(sources[f"models/{name}"], "texture/").items()}
              for name in ("wall.gltf", "embedded.gltf", "packed.glb")}
    expect(len(cooked["wall.gltf"]) == 8, f"the wall has {sorted(cooked['wall.gltf'])}")
    expect(cooked["wall.gltf"] == cooked["embedded.gltf"] == cooked["packed.glb"],
           "files, data URIs and a .glb cooked to different textures")
    report.did("files, data URIs and a .glb cook to the same textures", f"{len(cooked['wall.gltf'])} each")
    return sources


def world_with(models: list[dict], out: Path, decal: str | None = None) -> Path:
    """The wood's export with `models` in it, and the image `decal` on them. The header's third word is how long the world's text is."""
    whole = EXPORT.read_bytes()
    size = struct.unpack_from("<I", whole, 8)[0]
    text = whole[12:12 + size].decode()
    split = text.index("\nnode ") + 1
    types, nodes = text[:split], text[split:]

    def following(line: str, among: str) -> int:
        return max(int(number) for number in re.findall(rf"^ *{line} (\d+)", among, re.M)) + 1

    kind, field, node = following("type", types), following("field", types), following("node", nodes)
    transform = types[types.index('runtime "Transform"'):]
    placed = [re.search(rf'field (\d+) \w+ "{name}"', transform).group(1)
              for name in ("rotation", "translation", "scale")]
    types += f'type {kind} runtime "MeshRenderer"\n  field {field} text "mesh" ""\n'
    types += f'type {kind + 1} authoring "ImportedMaterialSlots"\n'
    types += "".join(f'  field {field + 1 + slot} text "slot_{slot}" ""\n' for slot in range(SLOTS))
    where = re.search(r'type (\d+) runtime "Transform"', types).group(1)
    for number, model in enumerate(models):
        instance = next(row for row in model["instances"] if row["mesh"])
        nodes += (f'\nnode {node + number} - "test" "Wall {number}"\n  component {where}\n'
                  f"    field {placed[0]} 0 0 0 1\n    field {placed[1]} 0 {HEIGHT} 0\n"
                  f"    field {placed[2]} 1 1 1\n"
                  f'  component {kind}\n    field {field} "{instance["mesh"]}"\n  component {kind + 1}\n')
        nodes += "".join(f'    field {field + 1 + slot} "{identity}"\n'
                         for slot, identity in enumerate(instance["materials"]))
    if decal is not None:
        # Turned to be painted to the north, onto the wall.
        types += (f'type {kind + 2} runtime "Decal"\n  field {field + SLOTS + 1} text "image" ""\n')
        nodes += (f'\nnode {node + len(models)} - "test" "Decal"\n  component {where}\n'
                  f"    field {placed[0]} 0.70710678 0 0 0.70710678\n    field {placed[1]} 0 {HEIGHT} 0\n"
                  f"    field {placed[2]} {DECAL} 1 {DECAL}\n"
                  f'  component {kind + 2}\n    field {field + SLOTS + 1} "{decal}"\n')
    told = (types + nodes).encode()
    out.write_bytes(whole[:8] + struct.pack("<I", len(told)) + told + whole[12 + size:])
    return out


def cook(build: package.Build, project: Path, models: list[dict], scratch: Path, name: str,
         said: list[str] | None = None, decal: str | None = None) -> Path:
    """Where the world with `models` was packaged. What the cook printed is added to `said`."""
    cooked = scratch / name
    world = package.AuthoredWorld(project, world_with(models, scratch / f"{name}.cyground", decal))
    printed = package.cook_world(build, world, cooked, package.host_target())
    if said is not None:
        said.append(printed)
    return cooked


def act_read_once(build: package.Build, project: Path, source: dict, scratch: Path, report: Report) -> None:
    """The work of a package does not grow with how often a model stands in the world."""
    said: list[str] = []
    for placed in (1, 40):
        cook(build, project, [source] * placed, scratch, f"placed-{placed}", said)
    once, often = (int(re.search(r"surfaces_read=(\d+)", line).group(1)) for line in said)
    expect(once == len(assets(source, "material/")) + len(assets(source, "texture/")),
           f"{once} files read for the wall's materials and textures")
    expect(often == once, f"a wall reads {once} files, and forty of it {often}")
    report.did("a model placed forty times is read once", f"{once} materials and textures")


def act_packaged(project: Path, cooked: Path, source: dict, report: Report) -> None:
    held = [path.read_bytes() for path in cooked.rglob("*") if path.is_file()]
    made = [(project / ".cy/cooked" / f"{identity}.cyasset").read_bytes()
            for identity in assets(source, "texture/").values()]
    # Two of the wall's images are the same picture under two names.
    expect(len(set(made)) == len(made) - 1, f"{len(set(made))} of the wall's {len(made)} textures are distinct")
    for texture in set(made):
        expect(held.count(texture) == 1, f"a texture is in the package {held.count(texture)} times")
    report.did("the package holds every texture once", f"{len(set(made))}, of {len(made)} imported")


def game_picture(build: package.Build, cooked: Path, out: Path):
    """What the game shows. None on a machine that draws nothing."""
    from PIL import Image
    game = package.GAMES["world"]
    drawn = subprocess.run(
        [build.directory / "samples" / game.directory / game.binary, "--world", cooked, "--picture", out,
         "--size", f"{SIZE[0]}x{SIZE[1]}", "--at", EYE, "--look", LOOK, "--fov", str(FOV), "--seconds", SECONDS],
        capture_output=True, text=True, timeout=200)
    if "no Vulkan device" in drawn.stderr:
        return None
    expect(drawn.returncode == 0, f"the game drew nothing: {drawn.stdout}{drawn.stderr}")
    return Image.open(out).convert("RGB")


def act_same(build: package.Build, project: Path, cooked: Path, ours, out: Path, report: Report,
             play: bool = False) -> None:
    from PIL import Image, ImageChops
    package.run([build.directory / "samples/17-authored-world/cy_world_viewport_picture", cooked, project,
                 build.directory / "samples/plants/vegetation.cyplants", EYE, LOOK, SECONDS, *SIZE, out,
                 *(["--play"] if play else [])])
    apart = ImageChops.difference(ours, Image.open(out).convert("RGB")).getbbox()
    whose = "Play's" if play else "the viewport's"
    expect(apart is None, f"the game's picture and {whose} differ in {apart}")
    report.did(f"the game's picture is {whose}", f"{SIZE[0]}x{SIZE[1]}, every pixel")


def cell_colour(picture, swatch: int, row: int, column: int) -> list[float]:
    """The mean of the middle of a sixteenth of a swatch."""
    import math
    from PIL import ImageStat
    scale = SIZE[1] / 2 / (math.tan(FOV / 2) * DISTANCE)
    x, y, _ = wall.corner_of(swatch)
    left, top = x + column / 4, y + 1.0 - row / 4
    box = [SIZE[0] / 2 + scale * (left + 0.07), SIZE[1] / 2 - scale * (top - 0.07),
           SIZE[0] / 2 + scale * (left + 0.18), SIZE[1] / 2 - scale * (top - 0.18)]
    return ImageStat.Stat(picture.crop([round(edge) for edge in box])).mean


def off_by(first: list[float], second: list[float]) -> float:
    return max(abs(one - other) for one, other in zip(first, second))


def told(colour: list[float]) -> str:
    return " ".join(f"{lane:.0f}" for lane in colour)


def act_expected(ours, theirs, report: Report) -> None:
    for swatch, name in enumerate(wall.SWATCHES):
        cells = [(row, column) for row in range(4) for column in range(4)]
        drawn = [cell_colour(ours, swatch, *cell) for cell in cells]
        wanted = [cell_colour(theirs, swatch, *cell) for cell in cells]
        worst = max(range(len(cells)), key=lambda at: off_by(drawn[at], wanted[at]))
        apart = off_by(drawn[worst], wanted[worst])
        expect(apart <= NEAR, f"{name}: cell {cells[worst]} is {told(drawn[worst])}, "
               f"and {told(wanted[worst])} was expected")
        # A swatch of one colour would say nothing of where its texture lies.
        spread = max(off_by(one, other) for one in wanted for other in wanted)
        expect(spread > 4 * NEAR,
               f"{name} is nearly one colour, {spread:.1f} levels apart: this check would find nothing")
        report.did(f"{name} is as expected", f"{apart:.1f} levels off at most, of {spread:.0f} between its cells")


def act_taken_up(build: package.Build, project: Path, before: dict, ours, scratch: Path,
                 report: Report) -> None:
    turned = [list(reversed(row)) for row in wall.COLOURS]
    (project / "models/textures/colour.png").write_bytes(wall.png(wall.opaque(turned)))
    after = import_models(build, project, "models/wall.gltf")["models/wall.gltf"]
    expect(after["cache"] != "hit" and "colour.png" in after["cache_reason"],
           f"the cache did not name the image: {after['cache']}, {after['cache_reason']}")
    expect(assets(after, "") == assets(before, ""), "an image changed and an identity with it")
    changed = game_picture(build, cook(build, project, [after], scratch, "changed"), scratch / "changed.png")
    for column in range(4):
        apart = off_by(cell_colour(changed, 0, 0, column), cell_colour(ours, 0, 0, 3 - column))
        expect(apart <= NEAR, f"the new image is not what is drawn: {apart} levels off")
    report.did("a changed image is cooked again under its identity, and drawn")


def act_decal(build: package.Build, project: Path, source: dict, ours, scratch: Path, report: Report) -> None:
    import math
    from PIL import ImageChops
    image = "models/textures/colour.png"
    import_models(build, project, image)
    identity = re.search(r'^id = "(\w+)"', (project / f"{image}.meta").read_text(), re.M).group(1)
    cooked = cook(build, project, [source], scratch, "decal", decal=identity)
    expect(any(path.name.startswith(identity) for path in cooked.rglob("*")), "the decal's image is not packaged")
    drawn = game_picture(build, cooked, scratch / "decal.png")
    act_same(build, project, cooked, drawn, scratch / "decal-viewport.png", report)
    half = SIZE[1] / 2 / (math.tan(FOV / 2) * DISTANCE) * DECAL / 2
    box = ImageChops.difference(ours, drawn).getbbox()
    expect(box is not None, "the decal is not on the wall")
    wanted = (SIZE[0] / 2 - half, SIZE[1] / 2 - half, SIZE[0] / 2 + half, SIZE[1] / 2 + half)
    expect(all(abs(one - other) <= 3 for one, other in zip(box, wanted)), f"the decal is at {box}, not {wanted}")
    report.did("a decal of an imported image is packaged and drawn inside its box")


def act_through(build: package.Build, project: Path, scratch: Path, report: Report) -> None:
    pictures = {}
    for name in ("panes", "behind"):
        wall.panes(name == "panes").write_binary(project / "models" / f"{name}.glb")
        source = import_models(build, project, f"models/{name}.glb")[f"models/{name}.glb"]
        expect(source["warnings"] == source["errors"] == 0, f"{name}: {source}")
        cooked = cook(build, project, [source], scratch, name)
        pictures[name] = game_picture(build, cooked, scratch / f"{name}.png")
        act_same(build, project, cooked, pictures[name], scratch / f"{name}-viewport.png", report)

    def seen(name: str, swatch: int, row: int = 1, column: int = 1) -> list[float]:
        return cell_colour(pictures[name], swatch, row, column)

    red, wanted = seen("panes", wall.BLENDED), seen("behind", wall.BLENDED)
    expect(red[1] < wanted[1] - 4 * NEAR and red[0] - red[1] > wanted[0] - wanted[1] + 4 * NEAR,
           f"the blended pane is {told(red)} before a wall of {told(wanted)}")
    # The image's left lets nothing through in its first row, and its right all.
    hole = off_by(seen("panes", wall.BY_TEXTURE, 0, 3), seen("behind", wall.BY_TEXTURE, 0, 3))
    leaf = off_by(seen("panes", wall.BY_TEXTURE, 0, 0), seen("behind", wall.BY_TEXTURE, 0, 0))
    expect(hole <= NEAR < 4 * NEAR < leaf, f"the texture's alpha: {hole:.1f} levels where it is 0, {leaf:.1f} at 1")
    green, wanted = seen("panes", wall.GLASS), seen("behind", wall.GLASS)
    expect(max(green[0] / wanted[0], green[2] / wanted[2]) < 0.6 and abs(green[1] - wanted[1]) < 4 * NEAR,
           f"the green glass is {told(green)} before a wall of {told(wanted)}")
    report.did("a wall is seen through a blended pane and green glass", f"{told(wanted)} is {told(green)}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--shots", type=Path)
    arguments = parser.parse_args(argv)
    report = Report()
    try:
        build = package.Build.of(Path(arguments.build_dir).resolve())
        with tempfile.TemporaryDirectory(prefix="cy-gltf-textures-") as scratch_name:
            scratch = Path(scratch_name).resolve()
            project = scratch / "project"
            shutil.copytree(SAMPLE, project)
            sources = act_imported(build, project, report)
            source = sources["models/wall.gltf"]
            cooked = cook(build, project, [source], scratch, "textured")
            act_packaged(project, cooked, source, report)
            act_read_once(build, project, source, scratch, report)
            try:
                act_drawn(build, project, sources, cooked, scratch, report)
            finally:
                if arguments.shots is not None:
                    arguments.shots.mkdir(parents=True, exist_ok=True)
                    for picture in scratch.glob("*.png"):
                        shutil.copy(picture, arguments.shots)
    except (Failed, package.PackageError, subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


def act_drawn(build: package.Build, project: Path, sources: dict[str, dict], cooked: Path, scratch: Path,
              report: Report) -> None:
    said = "the wall in the game, in the viewport and as expected"
    try:
        import PIL  # noqa: F401
    except ImportError:
        report.not_evaluated(said, "Pillow is not installed")
        return
    ours = game_picture(build, cooked, scratch / "game.png")
    if ours is None:
        report.not_evaluated(said, "no Vulkan device")
        return
    act_same(build, project, cooked, ours, scratch / "viewport.png", report)
    plain = [source for name, source in sorted(sources.items()) if "expected" in name]
    theirs = game_picture(build, cook(build, project, plain, scratch, "expected"), scratch / "expected.png")
    act_expected(ours, theirs, report)
    act_decal(build, project, sources["models/wall.gltf"], ours, scratch, report)
    act_taken_up(build, project, sources["models/wall.gltf"], ours, scratch, report)
    act_through(build, project, scratch, report)


if __name__ == "__main__":
    raise SystemExit(main())
