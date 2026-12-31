#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.packaged_materials, _light and _waters — a level's material graphs, packaged with no compiler,
as the viewport draws them.

  1. COOKED      samples/17-authored-world/playable, twice: every file the same bytes.
  2. SHARED      a cook with no compiler hands the level to a development build's, and with none to hand
                 it to, packaging is refused with nothing written. So it is with one built from
                 other shader sources, or when the sources were edited since the build.
  3. NO COMPILER the game's binary holds no symbol of the shader, the effect or the animation graph
                 compiler and loads none.
  4. REFUSED     at launch, naming the object and the material, when stored shaders are damaged, missing,
                 of another version or compiled from other sources.
  5. AS AUTHORED the game's picture is, to the bit, that of the viewport's frame, which compiles the
                 project's graphs itself.
  6. IN FOG      so is it with volumetric fog and a turned volume of it in the level, which is another
                 picture.
  7. EXPOSED     so is it with an automatic exposure in the level, which is another picture again.
  8. IN BLOOM    and with a bloom beside that exposure, which is another picture than without.

smoke.packaged_light, which `--light` runs. It draws the slowest, and runs beside the other:

  9. LIT BY GI   so is it with that fog and Global Illumination in the level, which is another picture
                 than the fog without it.
 10. THE ABBEY   so is that of samples/17-authored-world/project's abbey, which has everything the
                 editor puts in one: imported models, fog, spots and points, an exposure, plants.

smoke.packaged_waters, which `--waters` runs beside them:

 11. IN WATER    so is it with a wind, an ocean, a lake and a river in the level: over their water, in the
                 lake, and there in the viewport's Play mode.

`ctest -R "smoke.packaged_(materials|light|waters)"` runs them all. `--shots <directory>` keeps the pictures.
"""

from __future__ import annotations

import argparse
import re
import shutil
import struct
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

LEVEL = ROOT / "samples" / "17-authored-world" / "playable"
WORLD = package.AuthoredWorld(LEVEL, LEVEL / "export" / "yard.cyground")
SIZE = (640, 360)
FOV, SECONDS = "1.0", "0.4"


@dataclass(frozen=True)
class Shot:
    """A project, and where it is looked at from."""

    project: Path
    eye: str
    look: str


#: Over the crates, towards the button, the walls and the gate.
YARD = Shot(LEVEL, "26.5,3.4,39.5", "-0.18,-0.2,-1")
#: From the path, as abbey.cyscript's camera and docs/design/images/volumetric-fog-abbey.png.
ABBEY = Shot(ROOT / "samples" / "17-authored-world" / "project", "29.6,1.55,48.5", "0.1,0.13,-1")
#: What a level in fog says after its types, and after its nodes.
FOG_TYPES = """type {0} runtime "VolumetricFog"
  field {1} float "visibility_metres" ""
  field {2} float "max_distance_metres" ""
type {3} runtime "FogVolume"
  field {4} text "shape" ""
  field {5} float "visibility_metres" ""
"""
FOG_NODES = """node {0} - "test" "Fog"
  component {2}
    field {3} 200
    field {4} 300
node {1} - "test" "Mist"
  component {5}
    field {8} 0 0.3826834 0 0.9238795
    field {9} 25 1.5 34
    field {10} 3 3 6
  component {6}
    field {7} "box"
    field {11} 4
"""
#: The same of a level that is metered, and shown two stops brighter than that.
EXPOSURE_TYPES = """type {0} runtime "Exposure"
  field {1} text "mode" ""
  field {2} float "ev100" ""
  field {3} float "compensation_stops" ""
"""
EXPOSURE_NODES = """node {0} - "test" "Exposure"
  component {1}
    field {2} "automatic"
    field {3} 10
    field {4} 2
"""
#: With a bloom of all that is brighter than an eighth of white, as little by day is brighter than white.
BLOOM_TYPES = """type {0} runtime "Bloom"
  field {1} float "intensity" ""
  field {2} float "threshold_stops" ""
"""
BLOOM_NODES = """node {0} - "test" "Bloom"
  component {1}
    field {2} 0.5
    field {3} -3
"""
#: A windy level that stands in a lake above an ocean, with a river that comes into the lake.
WATER_TYPES = """type {0} runtime "Wind"
  field {4} float "speed_mps" ""
  field {5} float "gustiness" ""
type {1} runtime "Ocean"
  field {6} bool "enabled" ""
  field {7} float "sea_level_metres" ""
  field {8} bool "underwater_view" ""
type {2} runtime "Lake"
  field {9} float "clarity_metres" ""
  field {10} text "shape" ""
type {3} runtime "River"
  field {11} text "points" ""
"""
WATER_NODES = """node {0} - "test" "Wind"
  component {4}
    field {9} 11
    field {10} 0.5
node {1} - "test" "Ocean"
  component {5}
    field {11} true
    field {12} -3
    field {13} true
node {2} - "test" "Lake"
  component {8}
{17}  component {6}
    field {14} 100
    field {15} "ellipse"
node {3} - "test" "River"
  component {7}
    field {16} "-4 9 22 5 2 2; 8 7 26 5 2 2; 20 5.4 30 6 2 2"
"""
#: Over that lake, and in it, and away from the crates, which fall in Play.
OVER_WATER = Shot(LEVEL, "26.5,8.5,45", "-0.25,-0.45,-1")
IN_WATER = YARD
PAST_THE_CRATES = Shot(LEVEL, "26.5,3.4,39.5", "1,0.05,0.2")
#: And of one with Global Illumination.
GI_TYPES = """type {0} runtime "GiSettings"
  field {1} text "mode" ""
"""
GI_NODES = """node {0} - "test" "Global Illumination"
  component {1}
    field {2} "dynamic"
"""
#: Each compiler: a program beside the game that holds it, and what its symbols look like.
COMPILERS = {
    "shader": ("cy_world_cook", re.compile(r"\bslang::|\bspCreateSession\b|\bslang_create")),
    "effect": ("cy_world_cook",
               re.compile(r"\bcy::vfx::(compile_system|read_authoring_\w+)\b")),
    "animation graph": ("cy_world_rig_bake", re.compile(r"\bcy::graph::pose::compile_pose\b"))}


def cooked_files(root: Path) -> dict[str, bytes]:
    return {path.relative_to(root).as_posix(): path.read_bytes()
            for path in sorted(root.rglob("*")) if path.is_file()}


def act_cooked(build: package.Build, scratch: Path, report: Report) -> Path:
    told = [package.cook_world(build, WORLD, scratch / name, package.host_target())
            for name in ("first", "second")]
    first, second = cooked_files(scratch / "first"), cooked_files(scratch / "second")
    differs = sorted(name for name in first.keys() | second.keys()
                     if first.get(name) != second.get(name))
    expect(not differs, f"two cooks of one level differ in {differs}")
    shaders = [name for name in first if name.endswith(".cysurface")]
    expect(len(shaders) == 4, f"four of the level's graphs need shaders, and it holds {shaders}")
    report.did("a level cooked twice is the same bytes",
               f"{len(first)} files, {sum(len(first[name]) for name in shaders)} bytes of shaders")
    expect("materials=4 rigs=1 effects=1" in told[0], told[0])
    return scratch / "first"


def without_compiler(tree: Path, build: package.Build, sources: str) -> None:
    """A cook as a release build's, built from `sources`: it says it has no compiler, and refuses a
    level that needs one."""
    cook = package.cook_in(tree, package.host_target())
    cook.parent.mkdir(parents=True)
    cook.write_text('#!/bin/sh\n[ "$1" = --compiler ] && '
                    f'echo "compiler=none shader_sources={sources}" && exit 0\nexit '
                    f"{package.COOK_NEEDS_COMPILER}\n")
    cook.chmod(0o755)
    plants = tree / "samples" / "plants"
    plants.mkdir(parents=True)
    (plants / "vegetation.cyplants").symlink_to(
        build.directory / "samples/plants/vegetation.cyplants")


def act_shared(build: package.Build, scratch: Path, report: Report) -> None:
    trees = scratch / "trees"
    target = package.host_target()
    sources = package.cook_says(package.cook_in(build.directory, target))["shader_sources"]
    without_compiler(trees / "release", build, sources)
    release = package.Build(trees / "release", "release", build.version, build.revision)
    out = scratch / "nowhere"
    try:
        package.cook_world(release, WORLD, out, package.host_target(), trees=trees)
    except package.PackageError as refusal:
        expect("just build-engine --profile dev" in str(refusal), str(refusal))
        expect(not any(out.iterdir()), "a refused cook wrote files")
    else:
        raise Failed("a level that needs a compiler was cooked without one")
    out.rmdir()
    report.did("with no compiler to hand, packaging is refused before it writes")
    (trees / "dev").symlink_to(build.directory)
    package.cook_world(release, WORLD, out, package.host_target(), trees=trees)
    expect(cooked_files(out) == cooked_files(scratch / "first"),
           "the level cooked for a release is not the one a development build cooks")
    report.did("a release takes the development build's cook, and the same bytes")
    shutil.rmtree(trees / "release")
    without_compiler(trees / "release", build, "0" * 64)
    try:
        package.compiling_cook(package.cook_in(trees / "release", target), target, trees)
    except package.PackageError as refusal:
        told = str(refusal)
        expect("other shader sources" in told and "just build-engine --profile dev" in told and
               "cy_world_cook" in told, told)
    else:
        raise Failed("a cook built from other shader sources than the game was taken")
    report.did("a cook built from other shader sources than the game is refused by name")
    edited = scratch / "edited"
    try:
        package.cook_world(release, WORLD, edited, target, trees=trees)
    except package.PackageError as refusal:
        expect("have changed since" in str(refusal), str(refusal))
        expect(not edited.exists(), "a refused cook wrote files")
    else:
        raise Failed("shader sources edited since the build were compiled")
    report.did("shader sources edited since the build are refused before anything is written")


def game_binary(build: package.Build) -> Path:
    game = package.GAMES["world"]
    return build.directory / "samples" / game.directory / game.binary


def act_no_compiler(build: package.Build, report: Report) -> None:
    if shutil.which("nm") is None:
        report.not_evaluated("the game holds no compiler",
                             "nm is not on this machine")
        return
    game = game_binary(build)
    plays = package.run(["nm", "-C", game]).stdout
    for what, (holder, compiler) in COMPILERS.items():
        held = package.run(["nm", "-C", game.with_name(holder)]).stdout
        expect(compiler.search(held) is not None,
               f"{holder}, which has the {what} compiler, shows none: this check would find nothing")
        found = compiler.search(plays)
        expect(found is None, f"the game links the {what} compiler: {found and found.group(0)}")
    loads = package.run(["ldd", game]).stdout.lower()
    expect("slang" not in loads and "dxcompiler" not in loads, f"the game loads a compiler:\n{loads}")
    report.did("the game holds no shader, effect or animation graph compiler and loads none")


def game(build: package.Build, world: Path, *arguments: str) -> subprocess.CompletedProcess:
    return subprocess.run([str(game_binary(build)), "--world", str(world), *arguments],
                          capture_output=True, text=True, timeout=200)


def act_refused(build: package.Build, cooked: Path, scratch: Path, report: Report) -> None:
    world = scratch / "broken"
    shutil.copytree(cooked, world)
    names = {path.name for path in world.rglob("*.cysurface")}
    for name in sorted(names):
        path = next(world.rglob(name))
        whole = path.read_bytes()
        middle = len(whole) // 2
        older = whole[:4] + b"\0" + whole[5:]
        sources = package.cook_says(package.cook_in(build.directory, package.host_target()))[
            "shader_sources"].encode()
        expect(sources in whole, f"{name} does not say what it was compiled from")
        elsewhere = whole.replace(sources, b"0" * len(sources))
        flipped = whole[:middle] + bytes([whole[middle] ^ 1]) + whole[middle + 1:]
        for what, content in (("damaged", flipped), ("another version", older),
                              ("other shader sources", elsewhere),
                              ("holds no shaders", None)):
            path.unlink()
            if content is not None:
                path.write_bytes(content)
            result = game(build, world, "--check")
            expect(result.returncode != 0 and what in result.stderr and
                   re.search(r"'\w+', materials/\w+\.cygraph", result.stderr) is not None,
                   f"{name}, {what}: exit {result.returncode}, {result.stderr!r}")
            path.write_bytes(whole)
    report.did("damaged, missing and other versions' shaders are refused at launch, by object and "
               "material", f"{len(names)} graphs")


def differing(first, second, more_than: int) -> int:
    from PIL import ImageChops
    lanes = ImageChops.difference(first, second).split()
    worst = ImageChops.lighter(ImageChops.lighter(lanes[0], lanes[1]), lanes[2])
    return sum(worst.histogram()[more_than + 1:])


def following(line: str, among: str) -> int:
    """The first number no `line` in `among` has."""
    return max(int(number) for number in re.findall(rf"^ *{line} (\d+)", among, re.M)) + 1


def with_text(export: Path, out: Path, change) -> package.AuthoredWorld:
    """The level of `export` with what `change` makes of its types and nodes. The header's third word is
    how long the world's text is."""
    whole = export.read_bytes()
    size = struct.unpack_from("<I", whole, 8)[0]
    text = whole[12:12 + size].decode()
    told = "".join(change(text[:text.index("\nnode ") + 1], text[text.index("\nnode ") + 1:])).encode()
    out.write_bytes(whole[:8] + struct.pack("<I", len(told)) + told + whole[12 + size:])
    return package.AuthoredWorld(LEVEL, out)


def fogged(types: str, nodes: str) -> tuple[str, str]:
    def placed(name: str) -> str:
        transform = types[types.index('runtime "Transform"'):]
        return re.search(rf'field (\d+) \w+ "{name}"', transform).group(1)

    kind, field, node = following("type", types), following("field", types), following("node", nodes)
    transform = re.search(r'type (\d+) runtime "Transform"', types).group(1)
    types += FOG_TYPES.format(kind, field, field + 1, kind + 1, field + 2, field + 3)
    nodes += FOG_NODES.format(node, node + 1, kind, field, field + 1, transform, kind + 1, field + 2,
                              placed("rotation"), placed("translation"), placed("scale"), field + 3)
    return types, nodes


def exposed(types: str, nodes: str) -> tuple[str, str]:
    kind, field = following("type", types), following("field", types)
    return (types + EXPOSURE_TYPES.format(kind, field, field + 1, field + 2),
            nodes + EXPOSURE_NODES.format(following("node", nodes), kind, field, field + 1, field + 2))


def bloomed(types: str, nodes: str) -> tuple[str, str]:
    types, nodes = exposed(types, nodes)
    kind, field = following("type", types), following("field", types)
    return (types + BLOOM_TYPES.format(kind, field, field + 1),
            nodes + BLOOM_NODES.format(following("node", nodes), kind, field, field + 1))


def watered(types: str, nodes: str) -> tuple[str, str]:
    kind, field, node = following("type", types), following("field", types), following("node", nodes)
    text = types[types.index('runtime "Transform"'):]
    placed = {name: re.search(rf'field (\d+) \w+ "{name}"', text).group(1) for name in ("translation", "scale")}
    lies = sorted([(int(placed["translation"]), "25 5.4 36"), (int(placed["scale"]), "60 1 60")])
    transform = re.search(r'type (\d+) runtime "Transform"', types).group(1)
    types += WATER_TYPES.format(*range(kind, kind + 4), *range(field, field + 8))
    nodes += WATER_NODES.format(*range(node, node + 4), *range(kind, kind + 4), transform,
                                *range(field, field + 8),
                                "".join(f"    field {number} {value}\n" for number, value in lies))
    return types, nodes


def bounced(types: str, nodes: str) -> tuple[str, str]:
    types, nodes = fogged(types, nodes)
    kind, field = following("type", types), following("field", types)
    return (types + GI_TYPES.format(kind, field),
            nodes + GI_NODES.format(following("node", nodes), kind, field))


def game_picture(build: package.Build, cooked: Path, scratch: Path, report: Report, wanted_for: str,
                 name: str = "", shot: Shot = YARD) -> Path | None:
    """What the game draws of `cooked`. None on a machine that cannot, on which `wanted_for` is not
    evaluated."""
    try:
        import PIL  # noqa: F401
    except ImportError:
        report.not_evaluated(wanted_for, "Pillow is not installed")
        return None
    packaged = scratch / f"packaged{name}.png"
    drawn = game(build, cooked, "--picture", str(packaged), "--size", f"{SIZE[0]}x{SIZE[1]}",
                 "--at", shot.eye, "--look", shot.look, "--fov", FOV, "--seconds", SECONDS)
    if "no Vulkan device" in drawn.stderr:
        report.not_evaluated(wanted_for, "no Vulkan device")
        return None
    expect(drawn.returncode == 0, f"the game drew nothing: {drawn.stdout}{drawn.stderr}")
    return packaged


def act_as_authored(build: package.Build, cooked: Path, scratch: Path, report: Report,
                    shots: Path | None, name: str = "", shot: Shot = YARD, play: bool = False) -> Path | None:
    """The game's picture of `cooked`, once it is the viewport's, in Play mode with `play`. None on a
    machine that draws none."""
    of = f" of the {name}" if shot is not YARD else name and f" with {name}"
    said = f"the game's picture{of} is the viewport's{' in Play' if play else ''}"
    viewport = scratch / f"viewport{name}.png"
    packaged = game_picture(build, cooked, scratch, report, said, name, shot)
    if packaged is None:
        return None
    from PIL import Image
    package.run([build.directory / "samples/17-authored-world/cy_world_viewport_picture", cooked,
                 shot.project, build.directory / "samples/plants/vegetation.cyplants", shot.eye,
                 shot.look, SECONDS, *SIZE, viewport, *(["--play"] if play else [])])
    ours, theirs = (Image.open(path).convert("RGB") for path in (packaged, viewport))
    if shots is not None:
        shots.mkdir(parents=True, exist_ok=True)
        for path in (packaged, viewport):
            shutil.copyfile(path, shots / path.name)
    expect(differing(ours, ours.transpose(Image.Transpose.FLIP_LEFT_RIGHT), 24) >
           SIZE[0] * SIZE[1] // 10, "the picture is empty")
    count = differing(ours, theirs, 0)
    expect(count == 0, f"{count} pixels differ between the game and the viewport")
    report.did(said, f"{SIZE[0]}x{SIZE[1]}, every pixel")
    return packaged


def act_with(name: str, change, build: package.Build, before: Path, scratch: Path, report: Report,
             shots: Path | None, more_than: int = 8) -> Path:
    """The picture with `change` is the viewport's too, and half of it differs from the one `before` by
    more than that."""
    from PIL import Image
    cooked = scratch / f"with-{name}"
    package.cook_world(build, with_text(WORLD.export, scratch / f"{name}.cyground", change), cooked,
                       package.host_target())
    drawn = act_as_authored(build, cooked, scratch, report, shots, name)
    expect(drawn is not None, f"a machine that drew the level did not draw it with {name}")
    changed = differing(Image.open(before).convert("RGB"), Image.open(drawn).convert("RGB"), more_than)
    expect(changed > SIZE[0] * SIZE[1] // 2, f"{name} changed {changed} pixels")
    return drawn


def act_abbey(build: package.Build, scratch: Path, report: Report, shots: Path | None) -> None:
    cooked = scratch / "abbey"
    package.cook_world(build, package.AuthoredWorld(ABBEY.project, ABBEY.project / "export/abbey.cyground"),
                       cooked, package.host_target())
    act_as_authored(build, cooked, scratch, report, shots, "abbey", ABBEY)


def run_materials(build: package.Build, scratch: Path, report: Report, shots: Path | None) -> None:
    cooked = act_cooked(build, scratch, report)
    act_shared(build, scratch, report)
    act_no_compiler(build, report)
    act_refused(build, cooked, scratch, report)
    clear = act_as_authored(build, cooked, scratch, report, shots)
    if clear is not None:
        act_with("fog", fogged, build, clear, scratch, report, shots)
        metered = act_with("exposure", exposed, build, clear, scratch, report, shots)
        act_with("bloom", bloomed, build, metered, scratch, report, shots, 0)


def run_light(build: package.Build, scratch: Path, report: Report, shots: Path | None) -> None:
    cooked = scratch / "fog-alone"
    package.cook_world(build, with_text(WORLD.export, scratch / "fog-alone.cyground", fogged), cooked,
                       package.host_target())
    fog = game_picture(build, cooked, scratch, report, "the game's pictures with gi and of the abbey",
                       "fog-alone")
    if fog is not None:
        # A level in the open, by day: what its few walls throw back and keep out is little.
        act_with("gi", bounced, build, fog, scratch, report, shots, 0)
        act_abbey(build, scratch, report, shots)


def run_waters(build: package.Build, scratch: Path, report: Report, shots: Path | None) -> None:
    cooked = scratch / "dry"
    package.cook_world(build, WORLD, cooked, package.host_target())
    dry = game_picture(build, cooked, scratch, report, "the game's pictures over water and in it", "dry")
    if dry is None:
        return
    from PIL import Image
    cooked = scratch / "with-waters"
    package.cook_world(build, with_text(WORLD.export, scratch / "waters.cyground", watered), cooked,
                       package.host_target())
    wet = act_as_authored(build, cooked, scratch, report, shots, "in-water", IN_WATER)
    for name, shot, play in (("in-water-played", PAST_THE_CRATES, True), ("over-water", OVER_WATER, False)):
        act_as_authored(build, cooked, scratch, report, shots, name, shot, play)
    changed = differing(Image.open(dry).convert("RGB"), Image.open(wet).convert("RGB"), 8)
    expect(changed > SIZE[0] * SIZE[1] * 9 // 10, f"in the lake {changed} pixels are other than in the air")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--shots", type=Path)
    parser.add_argument("--light", action="store_true", help="run smoke.packaged_light")
    parser.add_argument("--waters", action="store_true", help="run smoke.packaged_waters")
    arguments = parser.parse_args(argv)
    report = Report()
    try:
        build = package.Build.of(Path(arguments.build_dir).resolve())
        with tempfile.TemporaryDirectory(prefix="cy-packaged-materials-") as scratch_name:
            scratch = Path(scratch_name).resolve()
            acts = run_waters if arguments.waters else run_light if arguments.light else run_materials
            acts(build, scratch, report, arguments.shots)
    except (Failed, package.PackageError, subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
