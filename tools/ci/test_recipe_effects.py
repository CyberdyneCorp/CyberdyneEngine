#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""What a recipe does to the tree, to a failure and to a build, checked by running it.

`developer-workflow-and-just`: a destructive recipe names what it will remove and asks; a failing
tool's status reaches the caller; a local override is reported; a build made without `just` is the
same build; and each diagnostic is one command. `tools/workflow/check_patterns.py` reads the recipes
for the patterns that break these; this runs them.

Every case works in a copy of the recipes or in a scratch build tree, and never in the caller's own.
Run through `just ci-check`. Exits 0 when every case passes, 1 naming the ones that did not.
"""

from __future__ import annotations

import argparse
import hashlib
import os
import pathlib
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]


def environment(**overrides: str) -> dict[str, str]:
    """The caller's environment without its own CY_ settings."""
    kept = {key: value for key, value in os.environ.items() if not key.startswith("CY_")}
    return {**kept, **overrides}


def just(directory: pathlib.Path, *arguments: str, **overrides: str) -> subprocess.CompletedProcess:
    return subprocess.run(["just", *arguments], cwd=directory, env=environment(**overrides),
                          stdin=subprocess.DEVNULL, capture_output=True, text=True, check=False)


def said(result: subprocess.CompletedProcess) -> str:
    return result.stdout + result.stderr


def repository(directory: pathlib.Path) -> pathlib.Path:
    """A git repository holding this one's recipes and ignore rules."""
    shutil.copy2(ROOT / "justfile", directory / "justfile")
    shutil.copytree(ROOT / "just", directory / "just")
    shutil.copy2(ROOT / ".gitignore", directory / ".gitignore")
    for command in (["git", "init", "-q"], ["git", "add", "-A"]):
        subprocess.run(command, cwd=directory, check=True, capture_output=True)
    return directory


def fake_tool(directory: pathlib.Path, name: str, script: str) -> str:
    """Put a stand-in for `name` first on PATH, and return that PATH."""
    shim = directory / "bin"
    shim.mkdir(exist_ok=True)
    tool = shim / name
    tool.write_text(f"#!/bin/sh\n{script}\n", encoding="utf-8")
    tool.chmod(0o755)
    return f"{shim}{os.pathsep}{os.environ.get('PATH', '')}"


# --- Recipes are honest about their effects -------------------------------------------------------


def _cleans_only(tree: pathlib.Path, arguments: tuple[str, ...], target: str,
                 neighbours: tuple[str, ...]) -> list[str]:
    name = arguments[0]
    failures = []
    asked = just(tree, *arguments)
    if asked.returncode == 0 or not (tree / target).exists():
        failures.append(f"{name} removed {target} without anybody to confirm it")
    if target not in said(asked):
        failures.append(f"{name} did not name {target} before refusing")
    told = just(tree, *arguments, "--yes")
    if told.returncode != 0 or (tree / target).exists():
        failures.append(f"{name} --yes left {target}: {said(told).strip()}")
    return failures + [f"{name} also removed {other}" for other in neighbours
                       if not (tree / other).exists()]


def a_clean_names_what_it_removes_and_asks(scratch: pathlib.Path) -> list[str]:
    """`maintenance-clean` and `build-clean` name their target, refuse with nobody to ask, and
    remove that target alone once told to."""
    tree = repository(scratch)
    for kept in ("editor/target/a", "dist/b", "cooked/c", "build/dev/d", "build/release/e"):
        (tree / kept).parent.mkdir(parents=True, exist_ok=True)
        (tree / kept).write_text("x", encoding="utf-8")
    failures = []
    failures += _cleans_only(tree, ("maintenance-clean", "editor"), "editor/target",
                             ("dist/b", "cooked/c", "build/dev/d"))
    failures += _cleans_only(tree, ("build-clean", "--profile", "dev"), "build/dev",
                             ("build/release/e", "dist/b"))
    listing = just(tree, "maintenance-clean")
    if listing.returncode != 0 or "dist" not in listing.stdout or not (tree / "dist/b").exists():
        failures.append("maintenance-clean with no component did not only list them")
    if just(tree, "maintenance-clean", "everything", "--yes").returncode == 0:
        failures.append("maintenance-clean accepted a component it does not have")
    return failures


def a_clean_refuses_what_git_tracks(scratch: pathlib.Path) -> list[str]:
    tree = repository(scratch)
    (tree / "dist").mkdir()
    (tree / "dist" / "kept").write_text("x", encoding="utf-8")
    subprocess.run(["git", "add", "-f", "dist/kept"], cwd=tree, check=True)
    refused = just(tree, "maintenance-clean", "dist", "--yes")
    if refused.returncode == 0 or not (tree / "dist" / "kept").exists():
        return ["maintenance-clean removed a directory holding a tracked file"]
    return []


def a_failing_tool_stops_the_recipe_with_its_status(scratch: pathlib.Path) -> list[str]:
    """The tool's own exit status comes back through `just`, and nothing runs after it."""
    failures = []
    log = scratch / "cmake.log"
    log.touch()
    for failing, status in (("--preset", 7), ("--build", 9)):
        log.write_text("", encoding="utf-8")
        path = fake_tool(scratch, "cmake",
                         f'echo "$*" >> "{log}"\ncase "$1" in {failing}) exit {status};; esac')
        result = just(ROOT, "build-engine", PATH=path, CY_BUILD_DIR=str(scratch / "tree"))
        calls = log.read_text(encoding="utf-8").splitlines()
        if result.returncode != status:
            failures.append(f"cmake {failing} exited {status} and build-engine {result.returncode}")
        if failing == "--preset" and any(call.startswith("--build") for call in calls):
            failures.append("build-engine went on to build after configuring failed")
    path = fake_tool(scratch, "cmake", "exit 0")
    fake_tool(scratch, "ctest", "exit 8")
    result = just(ROOT, "test-unit", PATH=path, CY_BUILD_DIR=str(scratch / "tree"))
    if result.returncode != 8:
        failures.append(f"ctest exited 8 and test-unit {result.returncode}")
    return failures


# --- just orchestrates and does not build ---------------------------------------------------------

PROJECT = """\
cmake_minimum_required(VERSION 3.28)
project(same_build CXX)
get_cmake_property(names CACHE_VARIABLES)
list(FILTER names INCLUDE REGEX "^CY_|^CMAKE_(BUILD_TYPE|CXX_FLAGS)")
list(SORT names)
set(settings "")
foreach(name IN LISTS names)
    string(APPEND settings "${name}=${${name}};")
endforeach()
file(WRITE "${CMAKE_BINARY_DIR}/settings.txt" "${settings}")
add_executable(demo main.cpp)
target_compile_definitions(demo PRIVATE CY_PROFILE_NAME="${CY_PROFILE}")
"""


def _stand_in_project(scratch: pathlib.Path) -> pathlib.Path:
    """A small project built by this repository's own recipes, presets and profile table."""
    tree = repository(scratch)
    shutil.copy2(ROOT / "CMakePresets.json", tree / "CMakePresets.json")
    shutil.copytree(ROOT / "tools" / "workflow", tree / "tools" / "workflow")
    shutil.copytree(ROOT / "tools" / "roadmap", tree / "tools" / "roadmap",
                    ignore=shutil.ignore_patterns("milestones", "probes"))
    shutil.copytree(ROOT / "cmake", tree / "cmake")
    (tree / "main.cpp").write_text(
        "#include <cstdio>\nint main() { std::puts(CY_PROFILE_NAME); }\n", encoding="utf-8")
    profiles = "include(cmake/profiles.cmake)\ncy_declare_build_configurations()\n"
    (tree / "CMakeLists.txt").write_text(
        PROJECT.replace("project(same_build CXX)\n",
                        "list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/cmake)\n" + profiles
                        + "project(same_build CXX)\n"), encoding="utf-8")
    return tree


def _outputs(tree: pathlib.Path) -> tuple[str, str]:
    build = tree / "build" / "release"
    demo = next(path for path in (build / "demo", build / "demo.exe", build / "bin" / "demo")
                if path.is_file())
    return (hashlib.sha256(demo.read_bytes()).hexdigest(),
            (build / "settings.txt").read_text(encoding="utf-8"))


def a_direct_build_is_the_recipes_build(scratch: pathlib.Path) -> list[str]:
    """`cmake --preset` and `cmake --build` give the bytes and the settings `build-engine` gives.

    The release profile, because it is the one whose configuration is not the default's. Both builds
    happen in one directory, one after the other, so a path cannot be what differs.
    """
    tree = _stand_in_project(scratch)
    recipe = just(tree, "build-engine", "--profile", "release", "--target", "demo", CY_JOBS="1")
    if recipe.returncode != 0:
        return [f"build-engine did not build the stand-in: {said(recipe)[-800:]}"]
    from_recipe = _outputs(tree)

    def cmake(*arguments: str) -> subprocess.CompletedProcess:
        return subprocess.run(["cmake", *arguments], cwd=tree, env=environment(),
                              capture_output=True, text=True, check=False)

    failures = []
    again = cmake("--build", "--preset", "release", "--target", "demo")
    if "no work to do" not in again.stdout:
        failures.append(f"CMake found work left after the recipe's build: {again.stdout[-400:]}")
    shutil.rmtree(tree / "build")
    direct = [cmake("--preset", "release"),
              cmake("--build", "--preset", "release", "--target", "demo")]
    if any(step.returncode != 0 for step in direct):
        return [f"the presets do not build directly: {said(direct[-1])[-800:]}"]
    from_cmake = _outputs(tree)
    if from_cmake[1] != from_recipe[1]:
        failures.append(f"the settings differ:\n  just  {from_recipe[1]}\n  cmake {from_cmake[1]}")
    if from_cmake[0] != from_recipe[0]:
        failures.append("the recipe and a direct build made different binaries")
    return failures


# --- Local overrides ------------------------------------------------------------------------------


def a_local_override_is_applied_and_reported(scratch: pathlib.Path) -> list[str]:
    """`.just.local` moves the build tree with no shared file edited, and the recipe says so."""
    tree = repository(scratch)
    shutil.copytree(ROOT / "tools" / "workflow", tree / "tools" / "workflow")
    elsewhere = tree / "elsewhere"
    elsewhere.mkdir()
    (tree / ".just.local").write_text(
        f"CY_BUILD_DIR={elsewhere}\nCY_RESERVED_CORES=5\n", encoding="utf-8")
    failures = []
    status = subprocess.run(["git", "status", "--porcelain"], cwd=tree, capture_output=True,
                            text=True, check=True)
    if ".just.local" in status.stdout:
        failures.append(".just.local is not ignored, so a local setting could be committed")
    clean = just(tree, "build-clean")
    if f"override: CY_BUILD_DIR={elsewhere}" not in clean.stderr:
        failures.append("build-clean did not report the overridden build directory")
    if f"remove {elsewhere}" not in said(clean):
        failures.append("build-clean did not act on the overridden build directory")
    path = fake_tool(tree, "cmake", "exit 0")
    fake_tool(tree, "ctest", "exit 0")
    for recipe in ("build-engine", "test-unit"):
        if f"override: CY_BUILD_DIR={elsewhere}" not in just(tree, recipe, PATH=path).stderr:
            failures.append(f"{recipe} did not report the overridden build directory")
    effect = just(tree, "env-overrides").stdout.partition("in effect:")[2]
    failures += [f"env-overrides does not report {name}"
                 for name in ("CY_BUILD_DIR", "CY_RESERVED_CORES") if name not in effect]
    exported = just(tree, "env-overrides", CY_RESERVED_CORES="3").stdout.partition("in effect:")[2]
    if "CY_RESERVED_CORES=3" not in exported:
        failures.append("an exported variable did not win over .just.local")
    return failures


# --- The workflow is documented by itself ---------------------------------------------------------


def tests_are_run_by_name_whatever_their_kind(scratch: pathlib.Path) -> list[str]:
    """`just test-named` hands ctest the expression whole, with no label and no empty pass."""
    log = scratch / "ctest.log"
    path = fake_tool(scratch, "cmake", "exit 0")
    fake_tool(scratch, "ctest", f'for word in "$@"; do echo "$word" >> "{log}"; done')
    result = just(ROOT, "test-named", "rts_map|cross_leg$", PATH=path,
                  CY_BUILD_DIR=str(scratch / "tree"))
    asked = log.read_text(encoding="utf-8").splitlines() if log.exists() else []
    failures = []
    if result.returncode != 0 or "rts_map|cross_leg$" not in asked:
        failures.append(f"the expression did not reach ctest: {asked} {result.stderr.strip()}")
    if "--no-tests=error" not in asked:
        failures.append("a name that matches nothing would pass")
    if "--label-regex" in asked:
        failures.append("only one kind of test would run")
    return failures


# --- Diagnostics are one command away -------------------------------------------------------------

# tools/trace/trace_inspect.py's FILE_HEADER: a capture with no chunk in it.
EMPTY_CAPTURE = struct.pack("<8sIIQQQIBBHQQ", b"CYTRACE\0", 1, 72, 1, 0, 0, 0, 1, 0, 0, 0, 0)


def a_profile_is_captured_by_one_command(scratch: pathlib.Path) -> list[str]:
    """`just diagnose-profile` runs the sample with its trace open and reads the capture it wrote;
    a sample that writes none is a failure, even with an old capture lying there."""
    sys.path.insert(0, str(ROOT / "tools" / "trace"))
    import trace_inspect  # noqa: E402

    source = scratch / "source.cytrace"
    source.write_bytes(trace_inspect.MAGIC + EMPTY_CAPTURE[8:] + bytes(64))
    tree = scratch / "tree"
    sample = tree / "samples" / "00-empty" / "cy_sample_empty"
    sample.parent.mkdir(parents=True)
    path = fake_tool(scratch, "cmake", "exit 0")

    def capture(script: str) -> subprocess.CompletedProcess:
        sample.write_text(f"#!/bin/sh\n{script}\n", encoding="utf-8")
        sample.chmod(0o755)
        return just(ROOT, "diagnose-profile", "empty", "--headless", PATH=path,
                    CY_BUILD_DIR=str(tree))

    failures = []
    written = capture(f'[ "$1" = --trace ] && [ "$3" = --headless ] && cp "{source}" "$2"')
    kept = tree / "captures" / "empty.cytrace"
    if written.returncode != 0 or not kept.is_file() or "empty.cytrace" not in written.stdout:
        failures.append(f"no capture was kept and read: {said(written)[-600:]}")
    if capture("exit 0").returncode == 0:
        failures.append("a sample that wrote no trace passed, on the capture from the run before")
    return failures


CASES = {
    "a clean names what it removes, and asks": a_clean_names_what_it_removes_and_asks,
    "a clean refuses what git tracks": a_clean_refuses_what_git_tracks,
    "a failing tool stops the recipe with its own status": (
        a_failing_tool_stops_the_recipe_with_its_status
    ),
    "a direct build is the recipe's build": a_direct_build_is_the_recipes_build,
    "a local override is applied and reported": a_local_override_is_applied_and_reported,
    "tests are run by name whatever their kind": tests_are_run_by_name_whatever_their_kind,
    "a profile is captured by one command": a_profile_is_captured_by_one_command,
}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.parse_args()
    failed = 0
    for name, case in CASES.items():
        with tempfile.TemporaryDirectory(prefix="cy-recipe-effects-") as scratch:
            failures = case(pathlib.Path(scratch).resolve())
        print(f"{'fail' if failures else 'ok  '} {name}", file=sys.stderr if failures else sys.stdout)
        for failure in failures:
            print(f"       {failure}", file=sys.stderr)
        failed += bool(failures)
    print(f"recipe effects: {len(CASES) - failed}/{len(CASES)} passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
