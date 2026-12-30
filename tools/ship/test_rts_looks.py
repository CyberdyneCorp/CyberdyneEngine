#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.rts_looks — samples/12-rts's soldiers, workers and buildings: what they are seen to do is what they do.

  1. PACKAGED   every model that the two worlds show, with its materials, its pictures and its motions, is in what
                a package is made of; and no model in the project is without use.
  2. TOLD APART every unit and building of a side has that side's colours, and neither side's cloth has the other's.
  3. FOUGHT     three swordsmen against three, and three archers against three, looked at in every step: as many are
                seen to strike or to shoot as do, in the step in which they do; who moves runs; who fights and waits
                is on guard; and where one falls a body goes down, lies there for a while and is gone.
  4. WORKED     a side at its work: who stands at the gold digs, at the timber chops, and at a building hammers, and
                every load is taken at the end of a stroke. Workers of the other side who come too near fall too.

That the package and the editor's Play show the same, motions included, is in the digests of the other smokes.
"""

from __future__ import annotations

import argparse
import io
import json
import math
import re
import struct
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from functools import cached_property, partial
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))

import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from authored_level import Level, packageable  # noqa: E402
from make_rts_match import Player, Setup  # noqa: E402
from test_packaged_world import built_editor  # noqa: E402
from test_rts_game import LEVEL, MATCH, together  # noqa: E402
from test_rts_match import HARD, Matches, Moment  # noqa: E402

PROJECT = LEVEL.sample
SIDES = ("blue", "red")
STEPS = 60
#: Who strikes in what, and after how many steps again.
PERIOD = {"Soldier": 60, "Archer": 90, "Worker": 50}
ONE = {"Soldier": "a swordsman", "Archer": "an archer", "Worker": "a worker"}
#: What one blow and one arrow take off one of the same kind: the damage less the armour.
HARM = {"Soldier": 8, "Archer": 8}
#: Steps for which one has to run or to stand before it must be seen, and metres a second that are running.
SETTLED, RUNNING, STANDING = 12, 1.0, 0.05
#: Steps after which a body is gone.
GONE = 300
#: Where the two sides begin, in the open and out of the towers' reach: near enough to see each other.
SWORDS_AT, BOWS_AT = ((9.0, -8.0), (45.0, -37.0)), ((9.0, -8.0), (39.0, -37.0))
FIGHTS = {
    "Soldier": Setup(red=None, soldiers=((4, 1), (4, 1)), aside=SWORDS_AT, menu=False),
    "Archer": Setup(red=None, soldiers=((1, 1), (1, 1)), archers=(4, 1), aside=BOWS_AT, menu=False),
}
#: A side at its work, and before its towers and soldiers the other one's workers, whom nobody commands.
WORK = Setup(blue=Player(HARD, 1), red=None, soldiers=((5, 1), (1, 1)), aside=((0.0, 0.0), (45.0, -59.5)), menu=False)
#: Steps in which a fight is over and its bodies are gone, and in which a side has dug, felled and built.
FOUGHT, WORKED = 1350, 1500
#: How far from what it works at one stands at most: its own place there, and half of what is there.
AT = 4.0
#: Metres, along x and z: the bare ground round the patterns of what may be built.
MIDDLE = (44, 52.5)
#: So many pixels each way are looked at of a picture.
LOOKED_AT = 128
Point = tuple[float, float]


def name_hash(text: str) -> str:
    value = 14_695_981_039_346_656_037
    for byte in text.encode():
        value = ((value ^ byte) * 1_099_511_628_211) & (2**64 - 1)
    return f"{value:016x}"


ACTS = {name_hash(act): act for act in ("idle", "guard", "run", "strike", "dig", "chop", "hammer", "fall", "lying")}


# --- What is on the disk ------------------------------------------------------------------------------


def imported(source: Path) -> dict[str, str]:
    """The identities of what is in a model."""
    return dict(re.findall(r'^sub_asset\."([^"]+)" = "(\w+)"$', source.read_text(), re.MULTILINE))


def pictures(model: Path) -> dict[str, bytes]:
    """The base colour of each of its materials that have one: LOOKED_AT pixels each way, red, green and blue."""
    from PIL import Image

    data = model.read_bytes()
    size = struct.unpack_from("<I", data, 12)[0]
    about, binary = json.loads(data[20:20 + size]), data[28 + size:]
    out = {}
    for material in about["materials"]:
        texture = material["pbrMetallicRoughness"].get("baseColorTexture")
        if texture is not None:
            view = about["bufferViews"][about["images"][about["textures"][texture["index"]]["source"]]["bufferView"]]
            encoded = binary[view.get("byteOffset", 0):][:view["byteLength"]]
            whole = Image.open(io.BytesIO(encoded))
            whole.draft("RGB", (LOOKED_AT, LOOKED_AT))
            out[material["name"]] = whole.convert("RGB").resize((LOOKED_AT, LOOKED_AT), Image.Resampling.NEAREST).tobytes()
    return out


def cooked(level: Level, build: package.Build, scratch: Path, report: Report) -> set[bytes]:
    """All that is packaged for a level."""
    apart = scratch / f"packaged-{level.export.stem}"
    apart.mkdir()
    world = packageable(build, package.AuthoredWorld(level.sample, level.export), apart, report)
    package.cook_world(build, world, apart / "cooked", package.host_target())
    return {path.read_bytes() for path in (apart / "cooked").rglob("*") if path.is_file()}


def act_packaged(held: set[bytes], report: Report) -> None:
    """`held` is what is packaged for both worlds."""
    records = {source: imported(source) for source in sorted(PROJECT.glob("*/*.glb.import"))}
    shown = "".join(level.export.read_bytes().decode("latin-1") for level in (LEVEL, MATCH))
    used = 0
    for source, ids in records.items():
        placed = {name for name, identity in ids.items() if identity in shown}
        expect(placed, f"nothing in either world shows {source.name.removesuffix('.import')}")
        # A picture follows its material and a motion its body.
        placed |= {name for name in ids if name.startswith("texture/") or
                   (name.startswith("animation/") and any(one.startswith("mesh/") for one in placed))}
        for name in sorted(placed - {"prefab"}):
            asset = PROJECT / ".cy" / "cooked" / f"{ids[name]}.cyasset"
            expect(asset.is_file(), f"{source.name}: {name} was not cooked")
            if name.startswith(("mesh/", "texture/")):
                expect(asset.read_bytes() in held, f"{source.name}: {name} is in no package")
                used += 1
    report.did("every model that is shown is packaged, with its pictures, and every model is shown",
               f"{len(records)} models, {used} meshes and pictures")


def dyed(picture: bytes) -> dict[str, float]:
    """The share of a picture that is plainly blue, and plainly red."""
    many = {"blue": 0, "red": 0}
    for red, green, blue in zip(picture[::3], picture[1::3], picture[2::3]):
        red, green, blue = red + 8, green + 8, blue + 8
        many["blue"] += blue > 1.7 * max(red, green * 0.8)
        many["red"] += red > 2.2 * max(green, blue)
    return {side: 3 * count / len(picture) for side, count in many.items()}


def nodes(level) -> dict[str, str]:
    """What the export of a world says of each node, by its name. Of several with one name, the first."""
    out: dict[str, str] = {}
    for node in re.split(r"\n(?=node )", level.export.read_bytes().decode("latin-1")):
        name = re.match(r'node \d+ \S+ "[^"]*" "([^"]*)"', node)
        if name is not None:
            out.setdefault(name[1], node)
    return out


def act_patterns_hidden(report: Report) -> None:
    """What is only there to be copied or drawn elsewhere is not to be seen where it stands."""
    hidden = 0
    for level in (LEVEL, MATCH):
        types = level.export.read_bytes().decode("latin-1").split("\nnode ", 1)[0]
        field = re.search(r'"NodeFlags"\n(?:  field .*\n)*?  field (\d+) \w+ "visible"', types)[1]
        for name, node in nodes(level).items():
            if re.fullmatch(r"Arrow|(Red )?Fallen \w+|Barracks|Storehouse", name):
                expect(f"\n    field {field} false" in node, f"{level.export.stem}: {name} is seen where it stands")
                hidden += 1
    expect(hidden == 17, f"{hidden} patterns in both worlds")
    report.did("what is only there to be copied is not seen", f"{hidden} patterns")


def walkable(mesh: Path) -> list[list[Point]]:
    """The polygons of a baked navigation, from above: src/navigation/include/cy/navigation/bake_codec.h."""
    data = mesh.read_bytes()
    # The magic, the version, seven settings, layers, tags, the backend, the fingerprint and the identity.
    at = 8 + 4 + 7 * 4 + 2 * 8 + 1 + 2 * 8

    def counted(at: int) -> tuple[int, int]:
        return struct.unpack_from("<I", data, at)[0], at + 4

    tiles, at = counted(at)
    out = []
    for _ in range(tiles):
        count, at = counted(at + 3 * 4 + 6 * 4)
        vertices, at = list(struct.iter_unpack("<3f", data[at:at + 12 * count])), at + 12 * count
        count, at = counted(at)
        polygons, at = [struct.unpack_from("<IB", data, at + 22 * index) for index in range(count)], at + 22 * count
        count, at = counted(at)
        corners, at = struct.unpack_from(f"<{count}I", data, at), at + 4 * count + 8
        out += [[vertices[corner][::2] for corner in corners[first:first + size]] for first, size in polygons]
    expect(at == len(data), f"{mesh.name} is not what bake_codec.h says")
    return out


def covers(polygon: list[Point], point: Point) -> bool:
    x, z = point
    turns = [(bx - ax) * (z - az) - (bz - az) * (x - ax)
             for (ax, az), (bx, bz) in zip(polygon, polygon[1:] + polygon[:1])]
    return all(turn >= -1e-4 for turn in turns) or all(turn <= 1e-4 for turn in turns)


def in_the_middle(polygon: list[Point]) -> bool:
    return all(max(along) >= MIDDLE[0] and min(along) <= MIDDLE[1] for along in zip(*polygon))


def act_open_ground(report: Report) -> None:
    """The patterns are in the middle of the map, where nothing stands. One that is baked is a wall nobody sees."""
    along = [MIDDLE[0] + step / 2 for step in range(int(2 * (MIDDLE[1] - MIDDLE[0])))]
    spots = [(x, z) for x in along for z in along]
    meshes = sorted((PROJECT / "navigation").glob("*.cynavmesh"))
    expect(len(meshes) == 2, f"{len(meshes)} navigation meshes")
    for mesh in meshes:
        ground = [polygon for polygon in walkable(mesh) if in_the_middle(polygon)]
        shut = [spot for spot in spots if not any(covers(polygon, spot) for polygon in ground)]
        expect(not shut, f"{mesh.name}: nobody can walk at {len(shut)} of {len(spots)} places in the middle of the "
                         f"map, as at {shut[:1]}")
    report.did("nothing that is not seen is in the way", f"{len(spots)} places in the middle of either map")


def act_dyed(report: Report) -> None:
    said = "a side's cloth, roofs and flags are of its colour, and not of the other's"
    try:
        import PIL  # noqa: F401
    except ImportError:
        report.not_evaluated(said, "Pillow is not installed")
        return
    models = {unit: pictures(PROJECT / "characters" / f"{unit}.glb") for unit in ("swordsman", "archer", "worker")}
    buildings = pictures(PROJECT / "models" / "buildings.glb")
    models |= {part: {side: buildings[f"{part}-{side}"] for side in SIDES} for part in ("roof", "flag")}
    for thing, of_side in models.items():
        for side, other in (SIDES, SIDES[::-1]):
            share = dyed(of_side[side])
            expect(share[side] > 0.1 and share[other] < 0.01,
                   f"the {side} {thing} is {share[side]:.0%} {side} and {share[other]:.0%} {other}")
    report.did(said, f"{len(models)} things")


def act_told_apart(report: Report) -> None:
    whose = {identity: name.rsplit("/", 1)[1] for source in PROJECT.glob("*/*.glb.import")
             for name, identity in imported(source).items() if re.match(r"material/(.+-)?(blue|red)$", name)}
    seen = {side: 0 for side in SIDES}
    for level in (LEVEL, MATCH):
        for node in re.split(r"\n(?=node )", level.export.read_bytes().decode("latin-1")):
            name = re.match(r'node \d+ \S+ "[^"]*" "([^"]*)"', node)
            colours = {whose[identity].rsplit("-", 1)[-1] for identity in re.findall(r'"([0-9a-f]{32})"', node)
                       if identity in whose}
            if name is None or not colours or name[1] == "Shell":
                continue
            side = SIDES[name[1].startswith("Red")]
            expect(colours == {side}, f"{level.export.stem}: {name[1]} is {colours}")
            seen[side] += 1
    expect(min(seen.values()) > 50, f"in both worlds together there are {seen} in their colours")
    report.did("every unit and building is shown with its side's materials, and none of the other's", f"{seen}")


# --- What is seen --------------------------------------------------------------------------------------


@dataclass
class Seen:
    """What a body is doing: the state it is in or changes to."""

    act: str
    changing: bool
    #: Steps since it began, as far as that was looked at.
    steps: int = 0


class Look(Moment):
    """One step, with where everybody is and what they are seen to do."""

    @cached_property
    def bodies(self) -> dict[str, Seen]:
        out = {}
        for name, state, target in re.findall(r"^animator (.+?) ([0-9a-f]{16}) ([0-9a-f]{16}) ", self.state,
                                              re.MULTILINE):
            changing = int(target, 16) != 0
            out[name] = Seen(ACTS[target if changing else state], changing)
        return out

    @cached_property
    def places(self) -> dict[str, tuple[float, ...]]:
        return {name: struct.unpack(">3f", bytes.fromhex(at.replace(" ", "")))
                for name, at in re.findall(r"^node (.+?) ((?:[0-9a-f]{8} ){3})", self.state, re.MULTILINE)}

    @cached_property
    def loads(self) -> dict[str, tuple[int, int]]:
        """The gold and the wood on each worker's back."""
        names = [name for name in self.places if re.fullmatch(r"(Red )?Worker[ _]\d+", name)]
        return dict(zip(names, zip(self.every("Worker.gold"), self.every("Worker.wood")), strict=True))

    def of(self, kind: str) -> dict[str, Seen]:
        return {name: seen for name, seen in self.bodies.items() if re.fullmatch(rf"(Red )?{kind}[ _]\d+", name)}

    def health(self) -> list[int]:
        """What everybody has left who can be hit. One who fell is there with nothing for one step more."""
        return [int(value) for value in re.findall(r"^combat \d+ side \d health (\d+)", self.state, re.MULTILINE)]

    def arrows(self) -> int:
        return int(re.search(r"^shots (\d+) ", self.state, re.MULTILINE)[1])


def aged(looks: list[Look]) -> list[Look]:
    """The looks, with how long everybody has been at what they are seen to do."""
    for last, now in zip(looks, looks[1:]):
        for name, seen in now.bodies.items():
            before = last.bodies.get(name)
            begins = before is None or before.act != seen.act or (seen.changing and not before.changing)
            seen.steps = 0 if begins else before.steps + 1
    return looks


def paces(looks: list[Look], name: str) -> list[float]:
    """Metres a second over the ground, from each look to the next."""
    at = [look.places.get(name) for look in looks]
    return [math.dist(here[::2], there[::2]) * STEPS if here and there else math.nan for here, there in zip(at, at[1:])]


def runs_when_moving(looks: list[Look], kind: str) -> int:
    """How many looks at one who runs there were."""
    runs = 0
    for name in {name for look in looks for name in look.of(kind)}:
        pace = paces(looks, name)
        for step in range(SETTLED, len(pace)):
            seen = looks[step].bodies.get(name)
            last = pace[step - SETTLED:step]
            if seen is None:
                continue
            if min(last) > RUNNING:
                expect(seen.act == "run",
                       f"{name} moves at {last[-1]:.1f} m/s in step {step} and is seen to {seen.act}")
                runs += 1
            elif max(last) < STANDING:
                expect(seen.act != "run", f"{name} stands in step {step} and is seen to run")
    return runs


def struck(before: Look, now: Look, kind: str) -> tuple[int, int]:
    """How many blows fell in the step between, or arrows were let go: at least, and at most. An arrow that finds
    nobody any more is gone without a trace, so all that were in the air may have come down."""
    had = [health for health in before.health() if health > 0]
    left = now.health()
    expect(len(left) == len(had), f"{len(had)} live and {len(left)} are in the fight in the next step")
    hits = sum(math.ceil((was - now) / HARM[kind]) for was, now in zip(had, left))
    if kind != "Archer":
        return hits, hits
    more = now.arrows() - before.arrows()
    return max(more + hits, 0), more + before.arrows()


def strokes(looks: list[Look], kind: str) -> int:
    """How many blows there were. Each is seen in the step after it, and none is seen that there was not."""
    blows = [struck(before, now, kind) for before, now in zip(looks, looks[1:])]
    seen = 0
    for step, look in enumerate(looks[2:], 2):
        due = [name for name, body in look.of(kind).items() if body.act == "strike" and body.steps % PERIOD[kind] == 0]
        least, most = blows[step - 2]
        expect(least <= len(due) <= most,
               f"step {step}: {least} to {most} blows, and {due or 'nobody'} is seen to strike one")
        seen += len(due)
    return seen


def act_fallen(looks: list[Look], kind: str, report: Report) -> None:
    fallen = 0
    for step in range(1, len(looks)):
        for name in looks[step - 1].of(kind).keys() - looks[step].of(kind).keys():
            stood = looks[step - 1].places[name]
            bodies = [body for body in looks[step].of(f"Fallen {kind}")
                      if math.dist(stood[::2], looks[step].places[body][::2]) < 0.5
                      and body.startswith("Red") == name.startswith("Red")]
            expect(len(bodies) == 1, f"{name} fell in step {step}, and there are {len(bodies)} bodies in their place")
            body = bodies[0]
            expect(looks[step].bodies[body].act == "fall", f"{body} is seen to {looks[step].bodies[body].act}")
            end = step + GONE + 2
            expect(end < len(looks), f"{name} fell in step {step}, too late to be watched")
            expect(body in looks[step + GONE // 2].bodies, f"{body} was gone at once")
            expect(body not in looks[end].bodies, f"{body} is still there {GONE} steps later")
            fallen += 1
    expect(fallen >= 3, f"{fallen} of the {kind.lower()}s fell")
    report.did(f"where {ONE[kind]} falls a body goes down, lies there and is gone", f"{fallen}")


def act_fought(kind: str, looks: list[Look], report: Report) -> None:
    expect(len(looks[0].of(kind)) == 6, f"{len(looks[0].of(kind))} {kind.lower()}s begin")
    ran, landed = runs_when_moving(looks, kind), strokes(looks, kind)
    expect(landed > 10, f"{landed} blows were struck")
    for look in looks:
        for name, seen in look.of(kind).items():
            expect(seen.act in ("idle", "guard", "run", "strike"), f"{name} is seen to {seen.act}")
    expect(ran > 0, f"no {kind.lower()} ran")
    report.did(f"{ONE[kind]} is seen to strike in the step in which they do, and runs when they move",
               f"{landed} blows, {ran} looks at one running")
    act_fallen(looks, kind, report)


def standing(looks: list[Look], name: str) -> list[int]:
    """For how many steps `name` has stood in each look."""
    steps = [0]
    for pace in paces(looks, name):
        steps.append(steps[-1] + 1 if pace < STANDING else 0)
    return steps


def its_own(looks: list[Look]) -> list[str]:
    """The workers of the side at work, who are nobody's to fight."""
    return [name for name in looks[0].of("Worker") if not name.startswith("Red")]


def act_worked(looks: list[Look], report: Report) -> None:
    def at_work(name: str, step: int) -> str | None:
        """What `name` stands at in `step`, and has stood at for a while, since they walked there."""
        if not SETTLED <= stood[name][step] < step:
            return None
        here = looks[step].places[name][::2]
        for what, act in (("Gold ", "dig"), ("Timber ", "chop"), ("Barracks_", "hammer"), ("Storehouse_", "hammer")):
            for thing, at in looks[step].places.items():
                if re.fullmatch(rf"{what}\d+", thing) and math.dist(here, at[::2]) < AT + 2 * (act == "hammer"):
                    return act
        return None

    stood = {name: standing(looks, name) for name in its_own(looks)}
    seen = {"dig": 0, "chop": 0, "hammer": 0}
    loads = 0
    for name in stood:
        carried = [look.loads[name] for look in looks]
        for step in range(len(looks) - SETTLED):
            act = at_work(name, step)
            if act is None:
                continue
            body = looks[step].bodies[name]
            if body.act == act:
                seen[act] += 1
            if carried[step] == (0, 0) and carried[step + 1] != (0, 0):
                expect(body.act == act and body.steps % PERIOD["Worker"] >= PERIOD["Worker"] - 2,
                       f"{name} takes a load in step {step} and is seen to {body.act}, {body.steps} steps in")
                loads += 1
            elif carried[step] == (0, 0) and act != "hammer" and at_work(name, step + SETTLED):
                expect(body.act == act,
                       f"{name} stands at what it is to {act} in step {step} and is seen to {body.act}")
    expect(min(seen.values()) > 100 and loads > 5, f"looks at the work: {seen}, and {loads} loads")
    runs = runs_when_moving(looks, "Worker")
    report.did("a worker digs at the gold, chops at the timber and hammers at a building, and a load is the end of a "
               "stroke", f"{seen}, {loads} loads, {runs} looks at one running")
    act_fallen(looks, "Worker", report)


def made(matches: Matches) -> dict[str, package.AuthoredWorld]:
    """The worlds that are looked at, and their module."""
    worlds = {kind: matches.world(kind.lower(), setup) for kind, setup in (FIGHTS | {"Worker": WORK}).items()}
    matches.compile(worlds["Worker"])
    return worlds


def play_through(matches: Matches, build: package.Build, report: Report) -> None:
    act_dyed(report)
    act_told_apart(report)
    act_patterns_hidden(report)
    act_open_ground(report)
    # Beside each other, as each is a good part of the time in an unoptimised build.
    worlds, *held = together(lambda: made(matches), *(partial(cooked, level, build, matches.scratch, report)
                                                      for level in (LEVEL, MATCH)))
    act_packaged(set().union(*held), report)
    # The first steps are the engine's, in which everybody is made.
    until = {"Soldier": FOUGHT, "Archer": FOUGHT, "Worker": WORKED}

    def looked(kind: str) -> list[Look]:
        steps = tuple(range(3, until[kind]))
        return aged([Look(moment.state)
                     for moment in matches.play(f"looked-{kind}", worlds[kind], until[kind], at=steps)])

    soldiers, archers, workers = together(*(lambda kind=kind: looked(kind) for kind in ("Soldier", "Archer", "Worker")))
    act_fought("Soldier", soldiers, report)
    act_fought("Archer", archers, report)
    act_worked(workers, report)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir", required=True)
    parser.add_argument("--profile", required=True, help="the profile the editor was built in")
    arguments = parser.parse_args(argv)
    report = Report()
    try:
        with tempfile.TemporaryDirectory(prefix="cy-rts-looks-") as scratch_name:
            build = package.Build.of(Path(arguments.build_dir).resolve())
            matches = Matches(built_editor(arguments.profile), build, Path(scratch_name).resolve(), report)
            play_through(matches, build, report)
    except (Failed, package.PackageError, package.release.ReleaseError, subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
