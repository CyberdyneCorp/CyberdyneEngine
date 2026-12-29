#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""smoke.packaged_world — a world painted in the editor, packaged, and the plants the game holds.

One session, each act on what the one before it left:

  1. THE PACKAGED EDITOR. The editor is staged as a release stages it, outside the checkout, and
                 paints the sample's project from nothing with samples/17-authored-world/project/
                 author.cyscript: the commands a person's brush makes. It can only do that if it
                 carries the list of plants.
  2. THE SAMPLE IS WHAT ITS SCRIPT MAKES. The committed world and its committed export are the ones
                 the script gives, so the sample a tree without the editor packages is current. So
                 are those of the project's second world, dusk.cyscript's, which has the fog and the
                 lamps, and of its third, abbey.cyscript's, with its models and its stone; they cook,
                 and are not packaged. (smoke.packaged_materials draws the abbey.)
  3. PACKAGED    from that project, twice, and the two artefacts are the same bytes.
  4. THE SAME PLANTS. The artefact is unpacked outside the checkout and run. Every plant and patch
                 of grass it holds is the one the editor's evaluation placed, by the bits of its
                 position, turn and size, and it opens no file of the checkout or of the project.
  5. REFUSED     by name when the world or the plants beside it are not the ones cooked. (The signed
                 manifest's own refusals are smoke.ship_games's.)

`ctest -R smoke.packaged_world` runs it. `just author-sample-world` runs the first act and keeps what
it made as the sample, for a change to the script or to the export's layout.
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "samples" / "harness"))
sys.path.insert(0, str(ROOT / "tools" / "ship"))

import package  # noqa: E402
from artefact import Failed, Report, expect  # noqa: E402
from test_ship_games import clean_environment, executable_of, strace, unpack  # noqa: E402

SAMPLE = ROOT / "samples" / "17-authored-world" / "project"
WORLD = "worlds/wood.cyworld"
#: The second world of the project, and what its script writes beside it.
DUSK = "worlds/dusk.cyworld"
DUSK_PRIMITIVES = "assets/primitives"
#: The third, with models, an image and material graphs, which the editor imports.
ABBEY = "worlds/abbey.cyworld"
GAME = package.GAMES["world"]


def run(command: list, cwd: Path, **kwargs) -> subprocess.CompletedProcess:
    return subprocess.run([str(part) for part in command], cwd=cwd, capture_output=True, text=True,
                          timeout=240, **kwargs)


def built_editor(profile: str) -> Path:
    """Where `just build-editor --profile <profile>` put the editor, by the recipe that owns it."""
    name = package.exe("cyberdyne-editor", package.host_target())
    found = Path(package.run(["just", "_editor-binary", profile, name], cwd=ROOT).stdout.strip())
    expect(found.is_file(), f"no editor at {found}; build it with `just build-editor`")
    return found


def staged_editor(editor: Path, scratch: Path) -> Path:
    stage = scratch / "editor"
    package.release.stage_editor(stage, editor.parent)
    return stage / "bin" / editor.name


def author(editor: Path, project: Path, world: str, script_name: str) -> str:
    """Make `world` from nothing in a new project. What the editor said."""
    project.mkdir()
    for name in ("project.json", "types.cytypes"):
        shutil.copyfile(SAMPLE / name, project / name)
    (project / "worlds").mkdir()
    script = project.parent / f"{project.name}-{script_name}"
    script.write_text((SAMPLE / script_name).read_text() + "file.save\n")
    authored = run([editor, "--headless", "--project", project, "--open", world, "--script", script],
                   project.parent)
    expect(authored.returncode == 0, f"the packaged editor did not author {world}:\n"
           f"{authored.stdout[-1500:]}{authored.stderr[-1500:]}")
    return authored.stdout


def act_author(editor: Path, scratch: Path, report: Report) -> Path:
    project = scratch / "project"
    said = author(editor, project, WORLD, "author.cyscript")
    painted = len(re.findall(r"^Paint ", said, re.MULTILINE))
    expect(painted == 5, f"five species are painted, and the editor painted {painted}")
    report.did("a packaged editor paints a world with the plants it carries", f"{painted} species")
    return project


def act_current(project: Path, world: package.AuthoredWorld, report: Report) -> None:
    expect((project / WORLD).read_bytes() == (SAMPLE / WORLD).read_bytes(),
           "samples/17-authored-world/project's world is not the one its script makes; "
           "run `just author-sample-world`")
    expect(world.export.read_bytes() == package.SAMPLE_WORLD.export.read_bytes(),
           "samples/17-authored-world/project/export is not the export of its world; "
           "run `just author-sample-world`")
    report.did("the committed sample is the world its script makes, exported")


def dusk_files(project: Path, export: Path) -> dict[str, Path]:
    """What dusk.cyscript makes, by where the sample keeps it."""
    primitives = sorted((project / DUSK_PRIMITIVES).glob("*.cyprim"))
    return {DUSK: project / DUSK, "export/dusk.cyground": export,
            **{f"{DUSK_PRIMITIVES}/{each.name}": each for each in primitives}}


def author_dusk(editor: Path, scratch: Path) -> package.AuthoredWorld:
    project = scratch / "dusk"
    author(editor, project, DUSK, "dusk.cyscript")
    return package.export_world(editor, project, DUSK)


def act_dusk(editor: Path, build: package.Build, scratch: Path, report: Report) -> None:
    world = author_dusk(editor, scratch)
    for name, made in dusk_files(world.project, world.export).items():
        expect((SAMPLE / name).is_file() and made.read_bytes() == (SAMPLE / name).read_bytes(),
               f"samples/17-authored-world/project/{name} is not the one dusk.cyscript makes; "
               "run `just author-sample-world`")
    package.cook_world(build, world, scratch / "dusk-cooked", package.host_target())
    report.did("the committed world with fog and lamps is the one its script makes, and cooks")


def abbey_level(editor: Path, build_dir: Path, scratch: Path, report: Report) -> tuple:
    """The abbey as a level, and as the editor makes it."""
    import authored_level  # It imports this module.
    level = authored_level.Level(SAMPLE, ABBEY, "author-sample-world")
    work = scratch / "abbey"
    work.mkdir()
    return level, authored_level.act_author(level, editor, build_dir, work, report, ("abbey",))


def act_abbey(editor: Path, build: package.Build, scratch: Path, report: Report) -> None:
    from authored_level import act_current as current, packageable
    level, world = abbey_level(editor, build.directory, scratch, report)
    current(level, world, report)
    drawable = packageable(build, world, scratch / "abbey", report)
    package.cook_world(build, drawable, scratch / "abbey-cooked", package.host_target())
    report.did("the committed abbey cooks")


def keep_abbey(editor: Path, build_dir: Path, scratch: Path, report: Report) -> None:
    from authored_level import made_files
    level, world = abbey_level(editor, build_dir, scratch, report)
    shutil.rmtree(SAMPLE / ".cy", ignore_errors=True)
    for made, kept in made_files(level, world):
        kept.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(made, kept)


def act_package(build: package.Build, world: package.AuthoredWorld, scratch: Path,
                report: Report) -> Path:
    target = package.host_target()
    first, second = (package.package(GAME, target, build, scratch / name, None, world)
                     for name in ("first", "second"))
    expect(package.sha256(first) == package.sha256(second),
           "packaging the same world twice gave two different artefacts")
    report.did("packaging the world twice gives the same bytes", f"{first.stat().st_size} bytes")
    return first


def act_same_plants(build: package.Build, world: package.AuthoredWorld, artefact: Path,
                    scratch: Path, report: Report) -> None:
    placed = scratch / "editor-placements.txt"
    package.cook_world(build, world, scratch / "cooked", package.host_target(), placed)
    root = unpack(artefact, scratch / "unpacked")
    held, trace = scratch / "game-placements.txt", scratch / "trace.txt"
    command = [executable_of(root, package.carrying(GAME, world.project)), "--placements", held]
    if strace() is not None:
        command = ["strace", "-f", "-qq", "-e", "trace=open,openat,execve", "-o", trace, *command]
    result = run(command, root.parent,
                 env=clean_environment(scratch / "user", traced=strace() is not None))
    expect(result.returncode == 0, f"the packaged world did not load:\n{result.stderr[-1500:]}")
    ours, theirs = held.read_text().splitlines(), placed.read_text().splitlines()
    grass = sum(line.startswith("grass ") for line in theirs)
    expect(grass > 0 and len(theirs) > grass, "the world has no plants or no grass to compare")
    differs = next((at for at, pair in enumerate(zip(ours, theirs)) if pair[0] != pair[1]), None)
    expect(ours == theirs, f"the game holds {len(ours)} placements and the editor placed "
           f"{len(theirs)}; the first that differs is {differs}")
    report.did("the packaged game holds the plants the editor placed",
               f"{len(theirs) - grass} plants and {grass} patches of grass, bit for bit")
    if strace() is None:
        report.not_evaluated("the packaged world opens no file outside its installation",
                             "Linux's strace is not on this machine")
        return
    opened = re.findall(r'(?:open|openat|execve)\([^"]*"([^"]+)"', trace.read_text())
    reached = sorted({path for path in opened
                      if path.startswith((f"{ROOT}/", f"{world.project}/", f"{scratch}/cooked/"))})
    expect(not reached, "the packaged world opened files outside its installation:\n  "
           + "\n  ".join(reached[:10]))
    report.did("the packaged world opens no file of the checkout or the project",
               f"{len(opened)} opens traced")


def act_refused(build: package.Build, scratch: Path, report: Report) -> None:
    game = build.directory / "samples" / GAME.directory / package.exe(GAME.binary,
                                                                      package.host_target())
    for name in ("world.cypak", "vegetation.cyplants"):
        target = scratch / "cooked" / name
        whole = target.read_bytes()
        middle = len(whole) // 2
        target.write_bytes(whole[:middle] + bytes([whole[middle] ^ 1]) + whole[middle + 1:])
        altered = run([game, "--world", scratch / "cooked"], scratch)
        target.unlink()
        missing = run([game, "--world", scratch / "cooked"], scratch)
        target.write_bytes(whole)
        for what, result in (("altered", altered), ("missing", missing)):
            expect(result.returncode == 1 and name in result.stderr,
                   f"{name} {what}: exit {result.returncode}, {result.stderr!r}")
        report.did(f"an altered or a missing {name} is refused by name",
                   altered.stderr.strip().rsplit("/", 1)[-1])


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--build-dir")
    parser.add_argument("--profile", required=True, help="the profile the editor was built in")
    parser.add_argument("--update", action="store_true", help="rewrite the sample from its script")
    arguments = parser.parse_args(argv)
    report = Report()
    build_dir = Path(arguments.build_dir or ROOT / "build" / arguments.profile).resolve()
    try:
        with tempfile.TemporaryDirectory(prefix="cy-packaged-world-") as scratch_name:
            scratch = Path(scratch_name).resolve()
            editor = staged_editor(built_editor(arguments.profile), scratch)
            project = act_author(editor, scratch, report)
            world = package.export_world(editor, project, WORLD)
            if arguments.update:
                shutil.copyfile(project / WORLD, SAMPLE / WORLD)
                shutil.copyfile(world.export, package.SAMPLE_WORLD.export)
                dusk = author_dusk(editor, scratch)
                for name, made in dusk_files(dusk.project, dusk.export).items():
                    (SAMPLE / name).parent.mkdir(parents=True, exist_ok=True)
                    shutil.copyfile(made, SAMPLE / name)
                keep_abbey(editor, build_dir, scratch, report)
                return 0
            build = package.Build.of(build_dir)
            act_current(project, world, report)
            act_dusk(editor, build, scratch, report)
            act_abbey(editor, build, scratch, report)
            artefact = act_package(build, world, scratch, report)
            act_same_plants(build, world, artefact, scratch, report)
            act_refused(build, scratch, report)
    except (Failed, package.PackageError, package.release.ReleaseError,
            subprocess.TimeoutExpired) as failure:
        print(f"\nFAILED  {failure}")
        report.failed(str(failure))
    return report.summarise()


if __name__ == "__main__":
    raise SystemExit(main())
