#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Package a game into a distributable artefact for a desktop target. Issue #87.

    package.py --game rts --target linux --build-dir build/release [--out dist/packages]
    package.py --game all --target host  --build-dir build/dev

`just package <game> <target>` is the recipe; this is what it runs. One artefact per game and
target, self-contained — the executable, the libraries it loads that the target does not provide,
the cooked content cut into chunks, a signed manifest listing every file, the licences, a version
and a changelog produced by tools/release/release.py:

    linux    <Name>-<version>-linux-<arch>.tar.gz   bin/, lib/ (RUNPATH $ORIGIN), content/;
                                                    stripped, its symbols in a -symbols.tar.gz;
                                                    a world also share/, its menu entry and icon
    windows  <Name>-<version>-windows-<arch>.zip    bin/ with the executable and its DLLs
    macos    <Name>-<version>-macos-<arch>.zip      <Name>.app, ad-hoc signed; the manifest in
                                                    Contents/Resources, the executable sealed by
                                                    the bundle's code signature

THE BINARIES COME FROM ONE BUILD TREE AND ONE HOST. Nothing here cross-compiles: a target is
packaged on the operating system it runs on, out of the tree `just build-engine` wrote there, and
asking for another is refused by name. Continuous integration packages each desktop target on its
own runner from the build it already made (.github/workflows/ci.yml, `package`).

A WORLD IS CALLED WHAT ITS PROJECT IS: identity.py reads the name, version and icon out of
project.json, and the artefact, the executable, the window, the menu entry and the player's folder
take them.

WHAT IT REFUSES. A game this tree did not build (no Swift toolchain, no renderer) is refused naming
the missing file rather than packaged without it. `--require-shipping` refuses a build tree that is
not the release profile, and an executable whose symbols show the editor or the Slang compiler
linked into it, which is how `just release-games` keeps a development build out of a
release: a development profile links assertions and the shader compiler, and says so in the
manifest's `profile` line either way.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from dataclasses import dataclass, field, replace
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "release"))
sys.path.insert(0, str(ROOT / "tools" / "build"))
sys.path.insert(0, str(ROOT / "tools" / "shaders"))

import identity  # noqa: E402  — tools/ship/identity.py: what a project calls its game
import release  # noqa: E402  — tools/release/release.py: the version and the changelog
import source_digest  # noqa: E402  — tools/shaders/source_digest.py: what a material compiles from
import symbols  # noqa: E402  — tools/build/symbols.py: stripping, and the symbols archived

MODULE = "libCyGame_g0.so"
#: The icon among a packaged world's content (samples/17-authored-world/game_icon.h).
ICON = "icon.png"
SYSTEM_LIBRARY_DIRS = ("/lib", "/lib64", "/usr/lib", "/usr/lib64", "/usr/local/lib")


class PackageError(RuntimeError):
    """A game cannot be packaged for this target, and why."""


@dataclass(frozen=True)
class Game:
    """What one game ships: its executable, whether it has a Swift module, and its content."""

    name: str
    title: str
    application: str
    executable: str
    directory: str
    binary: str
    swift: bool
    # Content entry name -> (where it is: "build" or "source", path below that root, required).
    content: dict[str, tuple[str, str, bool]] = field(default_factory=dict)
    blurb: str = ""
    # What a packaged project declares; the engine's version and no icon where it does not.
    version: str = ""
    icon: Path | None = None
    fast_cores: bool = True


GAMES = {
    "rts": Game(
        "rts", "CyberdyneEngine RTS", "CyberdyneRTS", "cyberdyne-rts", "13-rts-api",
        "cy_sample_rts-api", True,
        {"frontier.cypak": ("build", "samples/13-rts-api/frontier.cypak", True),
         "frontier.cyplants": ("build", "samples/plants/vegetation.cyplants", True),
         "module.toml": ("source", "samples/13-rts-api/module.toml", True)},
        "The RTS battle on The Frontier: blue's army is yours, red's is the opponent's."),
    "tps": Game(
        "tps", "CyberdyneEngine Third Person", "CyberdyneTPS", "cyberdyne-tps",
        "14-third-person", "cy_sample_third-person", True,
        {"hillside.cypak": ("build", "samples/14-third-person/hillside.cypak", True),
         "hero.cypak": ("build", "samples/14-third-person/hero.cypak", True),
         "hillside_wind.cyaudio": ("build", "samples/14-third-person/hillside_wind.cyaudio", False),
         "hillside.cyplants": ("build", "samples/plants/vegetation.cyplants", True),
         "module.toml": ("source", "samples/14-third-person/module.toml", True)},
        "The third-person hillside: run, jump and climb with a camera behind you."),
    "fps": Game(
        "fps", "CyberdyneEngine First Person", "CyberdyneFPS", "cyberdyne-fps",
        "15-first-person", "cy_sample_first-person", True,
        {"module.toml": ("source", "samples/15-first-person/module.toml", True),
         **{f"content/beauty/textures/{name}_albedo.png":
            ("source", f"content/beauty/textures/{name}_albedo.png", True)
            for name in ("stone", "gravel", "copper")}},
        "The first-person arena: targets to shoot down, a magazine to manage."),
    "ship": Game(
        "ship", "CyberdyneEngine Ship Card", "CyberdyneShip", "cyberdyne-ship", "11-ship",
        "cy_sample_ship", False, {},
        "samples/11-ship's card: a packaged project drawn in a window. Not a game."),
    "world": Game(
        "world", "CyberdyneEngine World", "CyberdyneWorld", "cyberdyne-world", "17-authored-world",
        "cy_sample_authored-world", False, {},
        "A world authored in the editor, with its ground, its plants, its bodies and its behaviours."),
}

TARGETS = {"linux": "Linux", "windows": "Windows", "macos": "Darwin"}


def host_target() -> str:
    for name, system in TARGETS.items():
        if platform.system() == system:
            return name
    raise PackageError(f"this host ({platform.system()}) is not a desktop target")


def architecture() -> str:
    machine = platform.machine().lower()
    return {"amd64": "x86_64", "aarch64": "arm64"}.get(machine, machine)


def exe(name: str, target: str) -> str:
    return f"{name}.exe" if target == "windows" else name


def run(command: list, **kwargs) -> subprocess.CompletedProcess:
    result = subprocess.run([str(part) for part in command], capture_output=True, text=True,
                            **kwargs)
    if result.returncode != 0:
        raise PackageError(f"{Path(str(command[0])).name} failed:\n{result.stdout}{result.stderr}")
    return result


def cmake_value(build_dir: Path, name: str) -> str:
    cache = build_dir / "CMakeCache.txt"
    if cache.is_file():
        match = re.search(rf"^{re.escape(name)}:[A-Z]+=(.*)$", cache.read_text(), re.MULTILINE)
        if match:
            return match.group(1)
    return ""


@dataclass(frozen=True)
class AuthoredWorld:
    """The world the `world` game carries: a project, and what the editor exported of the world."""

    project: Path
    export: Path


SAMPLE_WORLD = AuthoredWorld(ROOT / "samples" / "17-authored-world" / "project",
                             ROOT / "samples" / "17-authored-world" / "project" / "export" /
                             "wood.cyground")


def carrying(game: Game, project: Path) -> Game:
    """`game` under the name, version and icon `project` declares, and as it was where it does not."""
    try:
        own = identity.read(project)
    except identity.IdentityError as refusal:
        raise PackageError(str(refusal)) from refusal
    game = replace(game, version=own.version or "", icon=own.icon,
                   fast_cores=own.fast_cores)
    if own.name is None:
        return game
    return replace(game, title=own.name, application=own.name,
                   executable=identity.program_name(own.name))


def artefact_name(game: Game, build: Build, target: str) -> str:
    name = "-".join(game.application.split())
    return f"{name}-{game.version or build.version}-{target}-{architecture()}"


@dataclass
class Build:
    """The tree the binaries come from, and what it says about itself."""

    directory: Path
    profile: str
    version: str
    revision: str

    @staticmethod
    def of(directory: Path) -> "Build":
        if not (directory / "CMakeCache.txt").is_file():
            raise PackageError(f"{directory} is not a configured build tree")
        engine, _editor = release.source_versions()
        revision = release.git_value("rev-parse", "HEAD")
        return Build(directory, cmake_value(directory, "CY_PROFILE") or "unknown", engine,
                     revision)

    def tool(self, target: str) -> Path:
        found = self.directory / "tools" / "ship" / exe("cy_ship", target)
        if not found.is_file():
            raise PackageError(f"{found} was not built (CY_BUILD_TOOLS)")
        return found


@dataclass
class Staged:
    """Where a game is laid out: the installation root, and its content outside it."""

    root: Path
    content: Path
    manifest: str
    sealed: list[str]
    bundle: Path | None = None
    chunks: str = "content"


def notices_of(game: Game, build: Build) -> Path:
    """The notices of what this game links, which the build wrote beside its executable
    (`cy_ships`, cmake/shipping.cmake)."""
    found = build.directory / "samples" / game.directory / f"{game.binary}.licences.txt"
    if not found.is_file():
        raise PackageError(f"{game.name}: {found} was not built: cy_ships({game.binary}) writes it")
    return found


def stage_documents(game: Game, build: Build, target: str, documents: Path) -> None:
    documents.mkdir(parents=True, exist_ok=True)
    for name in ("LICENSE", "THIRD_PARTY.md"):
        shutil.copyfile(ROOT / name, documents / name)
    shutil.copyfile(notices_of(game, build), documents / "licences.txt")
    with tempfile.TemporaryDirectory(prefix="cy-changelog-") as scratch:
        written = release.changelog(argparse.Namespace(version=build.version, since=None,
                                                       output=scratch))
        shutil.copyfile(written, documents / "CHANGELOG.md")
    (documents / "README.txt").write_text(readme(game, build, target), encoding="utf-8")


def readme(game: Game, build: Build, target: str) -> str:
    run_line = {"linux": f"./bin/{game.executable}",
                "windows": f"bin\\{game.executable}.exe",
                "macos": f"open {game.application}.app"}[target]
    vulkan = {
        "linux": "It draws with Vulkan 1.3: it loads the system's Vulkan loader (libvulkan.so.1, "
                 "package `libvulkan1`) and your GPU driver's ICD, neither of which it carries. "
                 "`vulkaninfo --summary` says whether the machine has both.",
        "windows": "It draws with Vulkan 1.3 through the loader your GPU driver installs "
                   "(vulkan-1.dll). The Microsoft C++ runtime travels in bin/ when the packager "
                   "found it; otherwise install the Visual C++ Redistributable.",
        "macos": "This build has no Metal picture yet: it plays headless or reports the window "
                 "it could not draw.",
    }[target]
    menu = ("" if game.name != "world" else
            "To have it in your desktop's menu, unpack it where it will stay and, from this folder:\n"
            f"    mkdir -p ~/.local/bin && ln -sf \"$PWD/bin/{game.executable}\" ~/.local/bin/\n"
            "    cp -r share ~/.local/\n"
            "If ~/.local/bin is new, log out and in again for the menu to find it.\n\n")
    return (f"{game.title} {game.version or build.version} "
            f"({target}-{architecture()}, {build.profile} profile)\n"
            f"\n{game.blurb}\n\nRun it: {run_line}\n\n{menu}{vulkan}\n\n"
            "At start it verifies every file against the signed manifest (ship.manifest) and "
            "refuses to run, naming the file, if one is missing, modified or not listed. Its "
            "settings file, crash reports and unpacked content live in your user directories; "
            "the first line it prints names them.\n\nCHANGELOG.md is what changed in the engine. "
            "licences.txt is the licences of what this game is built from, which it also prints when run "
            "with --licences. LICENSE is the engine's own, and THIRD_PARTY.md is everything the engine "
            "can be built with.\n")


def find_editor(named: str | None) -> Path:
    """The editor that exports a project's world: the one named, or the newest one built."""
    if named is not None:
        candidates = [Path(named).resolve()]
    else:
        candidates = sorted((ROOT / "build" / "editor").glob(
            f"*/{exe('cyberdyne-editor', host_target())}"),
            key=lambda found: found.stat().st_mtime, reverse=True)
    found = next((path for path in candidates if path.is_file()), None)
    if found is None:
        raise PackageError("no editor to export the world with; run `just build-editor`, or name "
                           "one with --editor")
    return found


def export_world(editor: Path, project: Path, world: str) -> AuthoredWorld:
    """Ask the editor for `world` as the engine is asked for it: what `world.ground.export` writes."""
    if not (project / world).is_file():
        raise PackageError(f"{project} has no world {world}")
    carrying(GAMES["world"], project)  # A name it cannot carry is refused before the work starts.
    with tempfile.TemporaryDirectory(prefix="cy-export-") as scratch:
        script = Path(scratch) / "export.cyscript"
        script.write_text("world.ground.export\n")
        run([editor, "--headless", "--project", project, "--open", world, "--script", script])
    export = project / ".cy" / "cooked" / "worlds" / f"{Path(world).stem}.cyground"
    if not export.is_file():
        raise PackageError(f"the editor exported {world} and wrote no {export}")
    return AuthoredWorld(project, export)


#: What `cy_world_cook` exits with, having written nothing, when a material needs a shader compiler
#: and it was built without one.
COOK_NEEDS_COMPILER = 3


def cook_in(directory: Path, target: str) -> Path:
    return directory / "samples" / "17-authored-world" / exe("cy_world_cook", target)


def cook_says(cook: Path) -> dict[str, str]:
    """Whether a cook has a shader compiler, and the digest of the sources it was built from."""
    told = subprocess.run([str(cook), "--compiler"], capture_output=True, text=True)
    return dict(re.findall(r"(\w+)=(\S+)", told.stdout)) if told.returncode == 0 else {}


def compiling_cook(own: Path, target: str, trees: Path = ROOT / "build") -> Path:
    """The newest cook of a development build that was built from the shader sources `own` was. The
    game that ships is still the release's, and holds no compiler."""
    sources = cook_says(own).get("shader_sources")
    outdated = []
    found = sorted((path for path in (cook_in(tree, target) for tree in trees.glob("*"))
                    if path.is_file()), key=lambda path: path.stat().st_mtime, reverse=True)
    for cook in found:
        says = cook_says(cook)
        if says.get("compiler", "none") == "none":
            continue
        if says.get("shader_sources") == sources:
            return cook
        outdated.append(cook)
    if outdated:
        raise PackageError(f"the world's materials have to be compiled, and {outdated[0]} was built "
                           "from other shader sources than the game; run `just build-engine --profile "
                           "dev`, and package again")
    raise PackageError("the world's materials have to be compiled, and no build here has a shader "
                       "compiler for them; run `just build-engine --profile dev` once, and package "
                       "again")


def cook_world(build: Build, world: AuthoredWorld, out: Path, target: str,
               placements: Path | None = None, trees: Path = ROOT / "build") -> str:
    """`world` evaluated once and stored in `out`, with the plants, images and shaders it uses."""
    cook = cook_in(build.directory, target)
    plants = build.directory / "samples" / "plants" / "vegetation.cyplants"
    for needed in (cook, plants):
        if not needed.is_file():
            raise PackageError(f"world: {needed} was not built")
    # A cook reads the engine's shader modules from the tree as it compiles.
    if cook_says(cook).get("shader_sources") != source_digest.digest(ROOT):
        raise PackageError(f"the engine's shader sources have changed since {cook} was built; run "
                           f"`just build-engine --profile {build.profile}`, and package again")
    out.mkdir(parents=True)
    arguments = ["--source", world.export, "--project", world.project, "--engine", ROOT,
                 "--plants", plants, "--out", out,
                 # Compressing the ground takes most of a cook, and it seldom changes.
                 "--kept-ground", build.directory / "kept-ground"]
    if placements is not None:
        arguments += ["--placements", placements]
    cooked = subprocess.run([str(part) for part in (cook, *arguments)], capture_output=True,
                            text=True)
    if cooked.returncode == COOK_NEEDS_COMPILER:
        return run([compiling_cook(cook, target, trees), *arguments]).stdout.strip()
    if cooked.returncode != 0:
        raise PackageError(f"{cook.name} failed:\n{cooked.stdout}{cooked.stderr}")
    return cooked.stdout.strip()


def stage_icon(build: Build, icon: Path, shipped: Path, target: str) -> None:
    """The window's icon, once the decoder the game reads it with has read it."""
    cook = build.directory / "samples" / "17-authored-world" / exe("cy_world_cook", target)
    run([cook, "--icon", icon])
    shutil.copyfile(icon, shipped)


def compile_behaviours(build: Build, world: AuthoredWorld, cooked: Path) -> Path | None:
    """The project's Swift, compiled for shipping with the Swift runtime inside it, and the world
    started once with it. None for a world that runs no behaviour (its cook wrote no manifest)."""
    if not (cooked / "module.toml").is_file():
        return None
    sources = world.project / "game"
    if not any(sources.glob("*.swift")):
        raise PackageError(f"the world runs behaviours, and {sources} holds no Swift")
    # One place for every world: a second package compiles only what the first did not.
    work = build.directory / "world-module"
    run([sys.executable, ROOT / "bindings" / "swift" / "tools" / "cy_swift_module.py",
         "--work", work, "--out", work / "out", "--generation", f"0={sources}",
         "--configuration", "release", "--static-stdlib"])
    module = work / "out" / MODULE
    # What a player would be told at launch, told to whoever packages it.
    print(run([build.directory / "samples" / "17-authored-world" / GAMES["world"].binary,
               "--world", cooked, "--module", module, "--check"]).stdout.strip())
    return module


def stage_content(game: Game, build: Build, content: Path, target: str,
                  world: AuthoredWorld = SAMPLE_WORLD) -> None:
    for name, (where, relative, required) in game.content.items():
        source = (build.directory if where == "build" else ROOT) / relative
        if not source.is_file():
            if required:
                raise PackageError(f"{game.name}: {source} was not built")
            continue
        (content / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, content / name)
    if game.name == "ship":
        install_ship_card(build, content / "install", target)
    if game.name == "world":
        if game.icon is not None:
            stage_icon(build, game.icon, content / ICON, target)
        print(cook_world(build, world, content / "world", target))


def install_ship_card(build: Build, out: Path, target: str) -> None:
    """samples/11-ship's card, built, packaged and installed by cy_build — its content."""
    cy_build = build.directory / "tools" / "build" / exe("cy_build", target)
    if not cy_build.is_file():
        raise PackageError(f"{cy_build} was not built")
    with tempfile.TemporaryDirectory(prefix="cy-ship-card-") as scratch:
        work = Path(scratch)
        project = work / "project"
        shutil.copytree(ROOT / "samples" / "11-ship" / "project", project)
        package = work / "base.cypackage"
        run([cy_build, "build", "--description", project / "build" / "ship.cybuild",
             "--project", project, "--out", work / "artefacts", "--cache", work / "cache",
             "--package", package, "--platform", "host", "--profile", "client",
             "--revision", build.revision, "--engine-revision", build.revision])
        run([cy_build, "install", "--package", package, "--artefacts", work / "artefacts",
             "--install", out])
    for path in out.rglob("*"):
        if path.is_file():
            path.chmod(0o644)


def strip_into(binary: Path, shipped: Path, symbol_store: Path, build: Build) -> None:
    """ELF: stripped, its symbols archived by build-id. Elsewhere: copied as built."""
    if symbols.binary_format(binary) == "ELF":
        try:
            symbols.split(binary, shipped, symbol_store, build.revision)
            return
        except symbols.SymbolError as refusal:
            print(f"package: {binary.name} is shipped unstripped: {refusal}")
    shipped.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(binary, shipped)


def linux_runtime_libraries(module: Path) -> list[Path]:
    """What the module needs that a Linux system does not provide: the Swift runtime."""
    listed = run(["ldd", module]).stdout
    found = []
    for line in listed.splitlines():
        match = re.match(r"\s*(\S+) => (/\S+)", line)
        if match and not match.group(2).startswith(SYSTEM_LIBRARY_DIRS):
            found.append(Path(match.group(2)))
        elif "not found" in line:
            raise PackageError(f"{module.name} needs {line.split()[0]}, which ldd cannot find")
    return found


def stage_linux(game: Game, build: Build, root: Path, symbol_store: Path,
                module: Path | None = None) -> None:
    sample = build.directory / "samples" / game.directory
    strip_into(sample / game.binary, root / "bin" / game.executable, symbol_store, build)
    if game.swift:
        module = sample / "module" / MODULE
    if module is None:
        return
    if not module.is_file():
        raise PackageError(f"{game.name}: {module} was not built (it needs Swift)")
    lib = root / "lib"
    strip_into(module, lib / MODULE, symbol_store, build)
    # A Shipping module carries its Swift runtime (samples/CMakeLists.txt) and needs nothing here.
    # A development one loads the toolchain's, which travel with it and are found beside it.
    runtime = linux_runtime_libraries(module)
    if not runtime:
        return
    if shutil.which("patchelf") is None:
        raise PackageError(f"{module.name} loads the Swift runtime dynamically, and patchelf is "
                           "required to point it beside the module (apt install patchelf); a "
                           "release-profile module carries its runtime and needs neither")
    for library in runtime:
        shutil.copyfile(library, lib / library.name)
    for library in lib.iterdir():
        library.chmod(0o755)
        run(["patchelf", "--set-rpath", "$ORIGIN", library])


def copy_msvc_runtime(bin_dir: Path) -> None:
    """The engine links the dynamic MSVC runtime (cmake/profiles.cmake), and Microsoft permits it to
    travel beside the executable. Its DLLs are found where the developer command prompt says the
    redistributable is; without one the artefact needs the Visual C++ Redistributable installed."""
    redist = os.environ.get("VCToolsRedistDir")
    crt = sorted(Path(redist).glob(f"{architecture().replace('x86_64', 'x64')}/Microsoft.VC*.CRT")) \
        if redist else []
    if not crt:
        print("package: no VCToolsRedistDir; the artefact needs the Visual C++ Redistributable")
        return
    for library in crt[-1].glob("*.dll"):
        shutil.copy2(library, bin_dir / library.name)


def stage_windows(game: Game, build: Build, root: Path) -> None:
    sample = build.directory / "samples" / game.directory
    built = sample / exe(game.binary, "windows")
    if not built.is_file():
        raise PackageError(f"{game.name}: {built} was not built")
    bin_dir = root / "bin"
    bin_dir.mkdir(parents=True)
    shutil.copy2(built, bin_dir / exe(game.executable, "windows"))
    for library in sample.glob("*.dll"):
        shutil.copy2(library, bin_dir / library.name)
    copy_msvc_runtime(bin_dir)
    if game.swift:
        module = sample / "module" / MODULE
        if not module.is_file():
            raise PackageError(f"{game.name}: {module} was not built (it needs Swift)")
        shutil.copy2(module, bin_dir / MODULE)


INFO_PLIST = """<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key><string>{executable}</string>
  <key>CFBundleIdentifier</key><string>com.cyberdyne.engine.{game}</string>
  <key>CFBundleName</key><string>{application}</string>
  <key>CFBundleDisplayName</key><string>{title}</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>{version}</string>
  <key>CFBundleVersion</key><string>{version}</string>
  <key>LSMinimumSystemVersion</key><string>14.0</string>
  <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
"""


def codesign(path: Path) -> None:
    run(["codesign", "--force", "--sign", "-", "--timestamp=none", path])


def stage_macos(game: Game, build: Build, bundle: Path) -> None:
    sample = build.directory / "samples" / game.directory
    contents = bundle / "Contents"
    built = sample / game.binary
    if not built.is_file():
        raise PackageError(f"{game.name}: {built} was not built")
    (contents / "MacOS").mkdir(parents=True)
    shutil.copy2(built, contents / "MacOS" / game.executable)
    (contents / "Info.plist").write_text(INFO_PLIST.format(
        executable=game.executable, game=game.name, application=game.application,
        title=game.title, version=build.version))
    if game.swift:
        module = sample / "module" / MODULE
        if not module.is_file():
            raise PackageError(f"{game.name}: {module} was not built (it needs Swift)")
        (contents / "Frameworks").mkdir()
        shutil.copy2(module, contents / "Frameworks" / MODULE)
        # Signed BEFORE the manifest is written: signing rewrites the file, and the manifest pins
        # the bytes that ship. The bundle's own seal comes after (package_macos).
        codesign(contents / "Frameworks" / MODULE)


def stage(game: Game, build: Build, target: str, work: Path, name: str,
          symbol_store: Path, world: AuthoredWorld) -> Staged:
    content = work / "content"
    content.mkdir(parents=True)
    stage_content(game, build, content, target, world)
    if target == "macos":
        bundle = work / f"{game.application}.app"
        stage_macos(game, build, bundle)
        root = bundle / "Contents"
        stage_documents(game, build, target, root / "Resources")
        # Everything that is not code under Resources/: codesign seals it there and refuses loose
        # files anywhere else in the bundle.
        return Staged(root, content, "Resources/ship.manifest",
                      [f"MacOS/{game.executable}"], bundle, "Resources/content")
    root = work / name
    if target == "windows":
        stage_windows(game, build, root)
    else:
        module = (compile_behaviours(build, world, content / "world")
                  if game.name == "world" else None)
        stage_linux(game, build, root, symbol_store, module)
        if game.name == "world":
            identity.stage_desktop(root, game.title, game.executable, game.blurb, game.icon)
    stage_documents(game, build, target, root)
    return Staged(root, content, "ship.manifest", [])


def pack(staged: Staged, game: Game, build: Build, target: str, key: str | None) -> str:
    command = [build.tool(host_target()), "pack", "--root", staged.root,
               "--content", staged.content, "--manifest", staged.manifest,
               "--chunk-dir", staged.chunks,
               "--game", game.name, "--title", game.title,
               "--application", game.application, "--version", game.version or build.version,
               "--revision", build.revision, "--target", f"{target}-{architecture()}",
               "--profile", build.profile]
    if not game.fast_cores:
        command += ["--cores", "any"]
    for sealed in staged.sealed:
        command += ["--sealed", sealed]
    if key is not None:
        command += ["--key", key]
    return run(command).stdout.strip()


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        for block in iter(lambda: source.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def deterministic_zip(source: Path, destination: Path, root_name: str) -> None:
    with zipfile.ZipFile(destination, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(source.rglob("*")):
            if path.is_file():
                info = zipfile.ZipInfo(f"{root_name}/{path.relative_to(source).as_posix()}",
                                       date_time=(1980, 1, 1, 0, 0, 0))
                info.external_attr = (0o755 if os.access(path, os.X_OK) else 0o644) << 16
                info.compress_type = zipfile.ZIP_DEFLATED
                archive.writestr(info, path.read_bytes())


def archive(staged: Staged, target: str, out: Path, name: str) -> Path:
    out.mkdir(parents=True, exist_ok=True)
    if target == "linux":
        artefact = out / f"{name}.tar.gz"
        release.deterministic_archive(staged.root, artefact, name)
    elif target == "windows":
        artefact = out / f"{name}.zip"
        deterministic_zip(staged.root, artefact, name)
    else:
        assert staged.bundle is not None
        codesign(staged.bundle)
        run(["codesign", "--verify", "--deep", "--strict", staged.bundle])
        artefact = out / f"{name}.zip"
        artefact.unlink(missing_ok=True)
        run(["ditto", "-c", "-k", "--keepParent", staged.bundle, artefact])
    return artefact


def package(game: Game, target: str, build: Build, out: Path, key: str | None,
            world: AuthoredWorld = SAMPLE_WORLD) -> Path:
    if game.name == "world":
        game = carrying(game, world.project)
    name = artefact_name(game, build, target)
    with tempfile.TemporaryDirectory(prefix=f"cy-package-{game.name}-") as scratch:
        work = Path(scratch)
        symbol_store = work / "symbols"
        staged = stage(game, build, target, work, name, symbol_store, world)
        packed = pack(staged, game, build, target, key)
        artefact = archive(staged, target, out, name)
        if symbol_store.is_dir():
            release.deterministic_archive(symbol_store, out / f"{name}-symbols.tar.gz",
                                          f"{name}-symbols")
    (out / f"{artefact.name}.sha256").write_text(f"{sha256(artefact)}  {artefact.name}\n")
    print(f"package {game.name} {target}-{architecture()} profile={build.profile} "
          f"bytes={artefact.stat().st_size} {packed.removeprefix('cy_ship pack ')} "
          f"artefact={artefact}")
    return artefact


#: What a shipping binary must not link, by the namespace its symbols carry: the editor's backend
#: and the Slang shader compiler (`shader-system` requires a shipping build to contain none).
DEVELOPMENT_ONLY = (re.compile(r"\bcy::editor"), re.compile(r"\bslang::|\bspCreateSession\b"))


def development_code(binary: Path) -> str | None:
    """The first editor or development-only symbol `binary` links, or None."""
    if shutil.which("nm") is None:
        raise PackageError("nm is required to check a shipping binary links no development code")
    symbols_text = run(["nm", "-C", binary]).stdout
    for pattern in DEVELOPMENT_ONLY:
        found = pattern.search(symbols_text)
        if found:
            return found.group(0)
    return None


def check_shipping_binary(game: Game, build: Build) -> None:
    """Refuse a release whose executable links editor or development-only code, by symbol."""
    binary = build.directory / "samples" / game.directory / exe(game.binary, host_target())
    found = development_code(binary)
    if found is not None:
        raise PackageError(f"{binary.name} links development-only code: a symbol in {found!r}; "
                           "a shipping build must not")


def games_for(name: str, build: Build) -> list[Game]:
    """`all` is every game this tree built; a named one must have been."""
    if name != "all":
        if name not in GAMES:
            raise PackageError(f"no game '{name}'; the games are {', '.join(GAMES)} and all")
        return [GAMES[name]]
    built = [game for game in GAMES.values()
             if (build.directory / "samples" / game.directory /
                 exe(game.binary, host_target())).is_file()]
    if not built:
        raise PackageError(f"{build.directory} built none of the games")
    return built


def named_world(arguments: argparse.Namespace) -> AuthoredWorld:
    """The world the arguments name, exported; the sample's when they name none."""
    if arguments.project is None and arguments.world is None:
        return SAMPLE_WORLD
    if arguments.game != "world" or arguments.project is None or arguments.world is None:
        raise PackageError("--project and --world go together, and with --game world")
    return export_world(find_editor(arguments.editor), Path(arguments.project).resolve(),
                        arguments.world)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game", required=True, help=f"{', '.join(GAMES)} or all")
    parser.add_argument("--target", default="host", help="linux, windows, macos or host")
    parser.add_argument("--build-dir", default="build/release")
    parser.add_argument("--out", default="dist/packages")
    parser.add_argument("--key", help="the secret key file; default CY_SHIP_SIGNING_KEY or the "
                                      "development key")
    parser.add_argument("--require-shipping", action="store_true",
                        help="refuse a build tree that is not the release profile")
    parser.add_argument("--project", help="with --game world: the editor project to package")
    parser.add_argument("--world", help="with --project: its world, e.g. worlds/wood.cyworld")
    parser.add_argument("--editor", help="with --project: the editor that exports the world; "
                                         "default the newest under build/editor")
    arguments = parser.parse_args(argv)
    try:
        target = host_target() if arguments.target == "host" else arguments.target
        if target not in TARGETS:
            raise PackageError(f"no target '{target}'; the targets are {', '.join(TARGETS)}")
        if target != host_target():
            raise PackageError(f"a {target} artefact is packaged on {target}: this host is "
                               f"{host_target()}, and its binaries are {host_target()} binaries")
        build = Build.of((ROOT / arguments.build_dir).resolve())
        if arguments.require_shipping and build.profile != "release":
            raise PackageError(f"{build.directory} is the {build.profile} profile, and a release "
                               "ships the release profile")
        world = named_world(arguments)
        for game in games_for(arguments.game, build):
            if arguments.require_shipping and target != "windows":
                check_shipping_binary(game, build)
            package(game, target, build, (ROOT / arguments.out).resolve(), arguments.key,
                    world)
    except (PackageError, release.ReleaseError) as refusal:
        print(f"package: {refusal}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
