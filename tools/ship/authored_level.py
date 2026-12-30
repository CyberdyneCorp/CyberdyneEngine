# SPDX-License-Identifier: MIT
"""A game that is a project of the editor: made by its script, kept in the checkout, packaged and played.

What the tests of such games share: tools/ship/test_playable_world.py and tools/ship/test_rts_game.py.
"""

from __future__ import annotations

import os
import platform
import re
import shutil
import struct
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))
sys.path.insert(0, str(ROOT / "tools" / "content"))

import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from authored_identity import navigation_worlds  # noqa: E402
from test_packaged_world import GAME, run  # noqa: E402
from test_ship_games import unpack  # noqa: E402

#: The kinds of machine the levels are made on, as `platform.machine()` names them.
MADE_ON = ("x86_64", "AMD64")
#: A material graph of a single colour.
ONE_COLOUR = ROOT / "samples" / "17-authored-world" / "playable" / "materials" / "signal.cygraph"


@dataclass(frozen=True)
class Level:
    """One project's world, and the recipe that makes it again."""

    sample: Path
    world: str
    recipe: str
    #: What makes it, one after the other: the project's `.cyscript`s by name.
    scripts: tuple[str, ...] = ("author", "navigation")

    @property
    def export(self) -> Path:
        return self.sample / "export" / f"{Path(self.world).stem}.cyground"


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


def one_colour(world: package.AuthoredWorld, project: Path) -> package.AuthoredWorld:
    """A copy of `world` in which every graph is ONE_COLOUR, which no shader has to be compiled for."""
    shutil.copytree(world.project, project)
    for graph in (project / "materials").glob("*.cygraph"):
        shutil.copyfile(ONE_COLOUR, graph)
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


def keep_imports(project: Path, imports: Path) -> None:
    """Keeps what the editor imported into `project` in `imports`, unless another world has already."""
    if imports.exists():
        return
    mine = imports.with_name(f"{imports.name}-{project.parent.name}")
    shutil.copytree(project / ".cy" / "cache", mine)
    try:
        mine.rename(imports)
    except OSError:
        shutil.rmtree(mine)


def act_author(level: Level, editor: Path, build_dir: Path, scratch: Path, report: Report,
               text: str | None = None, imports: Path | None = None) -> package.AuthoredWorld:
    """The level its scripts make, or the one that `text` makes in their place. Of several worlds with the same
    `imports` only the first has to import the project's models: that directory is the others' cache."""
    if text is None:
        text = "".join((level.sample / f"{name}.cyscript").read_text() for name in level.scripts)
    project = scratch / "project"
    shutil.rmtree(project, ignore_errors=True)
    shutil.copytree(level.sample, project,
                    ignore=shutil.ignore_patterns("worlds", "export", "assets", ".cy"))
    (project / "worlds").mkdir()
    if imports is not None and imports.exists():
        shutil.copytree(imports, project / ".cy" / "cache")
    script = scratch / "author.cyscript"
    script.write_text(text + "file.save\n")
    authored = run([editor, "--headless", "--project", project, "--open", level.world, "--script", script],
                   scratch, env={**os.environ, "CY_IMPORT_CLI": str(importer(build_dir))})
    expect(authored.returncode == 0, f"the editor did not author the level:\n"
           f"{authored.stdout[-1500:]}{authored.stderr[-1500:]}")
    report.did("the editor makes the level from its script")
    if imports is not None:
        keep_imports(project, imports)
    bake_rigs(build_dir, project, scratch)
    return package.export_world(editor, project, level.world)


def tool(build_dir: Path, name: str) -> Path:
    """A program that samples/17-authored-world makes for its own use."""
    found = list((build_dir / "samples" / GAME.directory).rglob(package.exe(name, package.host_target())))
    expect(bool(found), f"{name} was not built")
    return found[0]


def rebake(editor: Path, build_dir: Path, scratch: Path, report: Report, *levels: Level) -> None:
    """The navigation of every level of a project, baked as the editor bakes it, and the project's
    record of it renewed."""
    sample = levels[0].sample
    meshes = scratch / "navigation"
    meshes.mkdir()
    for level in levels:
        text = (sample / f"{level.scripts[0]}.cyscript").read_text()
        made = act_author(level, editor, build_dir, scratch, report, text)
        shutil.rmtree(made.project / "navigation", ignore_errors=True)
        baked = run([tool(build_dir, "cy_world_cook"), "--bake-navigation", made.export, made.project], scratch)
        expect(baked.returncode == 0, f"{level.world} was not baked: {baked.stdout}{baked.stderr}")
        shutil.copytree(made.project / "navigation", meshes, dirs_exist_ok=True)
        (sample / f"{level.scripts[1]}.cyscript").write_text(
            f"# What the bake of {level.world} left to record. Written by `just {level.recipe}`.\n"
            + "".join(recorded(baked.stdout, navigation_worlds(text, level.world))))
    shutil.rmtree(sample / "navigation", ignore_errors=True)
    shutil.copytree(meshes, sample / "navigation")
    report.did("the level's navigation is baked", f"{len(levels)} worlds")


def recorded(said: str, nodes: list[str]) -> list[str]:
    """The commands that record in the navigation worlds `nodes` what `cy_world_cook --bake-navigation` said."""
    lines = []
    for number, fields in re.findall(r"^navigation world=(\d+) (.*)$", said, re.MULTILINE):
        lines += [f"scene.set-field entity={nodes[int(number) - 1]} component=NavigationWorld field={field.split('=')[0]} "
                  f"value={field.split('=')[1]}\n" for field in fields.split()]
    return lines


def made_files(level: Level, world: package.AuthoredWorld) -> list[tuple[Path, Path]]:
    """Everything the script and the export write, and where the sample keeps it."""
    shapes = sorted((world.project / "assets").rglob("*.cyprim"))
    shapes += sorted((world.project / ".cy" / "cooked").glob("*.cyasset"))
    shapes += sorted(path for folder in ("textures", "characters", "models")
                     for path in (world.project / folder).glob("*.import"))
    shapes += sorted(path for path in (world.project / ".cy/cooked/animation").rglob("*")
                     if path.is_file())
    return [(world.project / level.world, level.sample / level.world), (world.export, level.export),
            *((shape, level.sample / shape.relative_to(world.project)) for shape in shapes)]


def as_kept(made: Path, kept: Path, machine: str) -> bool:
    """Byte for byte, except what is cooked, whose last digits are the machine's: an image's smaller
    levels are filtered through `pow`, and an animation clip drops the keys that an angle, rounded,
    says it can do without. Elsewhere than the kind of machine a level is made on, a clip may
    then keep a few keys more or fewer. What each is made from is in the import record beside its
    source, which is compared byte for byte everywhere."""
    if made.suffix != ".cyasset":
        return made.read_bytes() == kept.read_bytes()
    difference = abs(made.stat().st_size - kept.stat().st_size)
    return difference == 0 or (machine not in MADE_ON and difference <= kept.stat().st_size // 10)


def act_current(level: Level, world: package.AuthoredWorld, report: Report) -> None:
    for made, kept in made_files(level, world):
        expect(kept.is_file() and as_kept(made, kept, platform.machine()),
               f"{kept.relative_to(ROOT)} is not what its script makes; "
               f"run `just {level.recipe}`")
    report.did("the committed level is the one its script makes, exported")


def keep(*made: tuple[Level, package.AuthoredWorld]) -> None:
    """Make these the ones in the checkout: every level of a project, which share its shapes."""
    for level, _ in made:
        for folder in ("assets", ".cy/cooked"):
            shutil.rmtree(level.sample / folder, ignore_errors=True)
    for level, world in made:
        for made_file, kept in made_files(level, world):
            kept.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(made_file, kept)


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


def play_reference(build: package.Build) -> Path:
    """The editor's Play mode without the editor."""
    return tool(build.directory, "cy_world_play_reference")
