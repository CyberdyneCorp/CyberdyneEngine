#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Editor iteration does not rebuild the engine.

`build-system-and-platforms`, Rust toolchain integration: "The Rust workspace SHALL be buildable
independently for editor-only work, using a prebuilt engine library", with the scenario "WHEN only
editor code changes THEN the build SHALL compile the Rust workspace against the existing engine
library". The editor reaches the engine at run time (`dlopen` of the runtime library, or the
runtime process over the session protocol), so its build needs none of the engine's.

This changes editor code only — it rewrites the modification time of the editor binary's entry
point — and runs `just build-editor` with `cmake` and `ninja` replaced on PATH by shims that record
their call and fail. It requires that:

  * the editor binary was rebuilt, so the change was compiled rather than ignored;
  * neither shim ran, so nothing in the Rust build (a build script, the recipe) built the engine;
  * when an engine tree exists (CY_BUILD_DIR, else build/dev), Ninja's log and every library in it
    are untouched, so the editor was built beside the engine library rather than by rebuilding it.

Run by `just build-editor-check`, so the `editor` CI job runs it on three platforms — on runners
that never build the engine at all.
"""

from __future__ import annotations

import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = pathlib.Path(__file__).resolve().parents[2]
ENTRY = ROOT / "editor/crates/cy-editor-app/src/main.rs"
SHIMMED = ("cmake", "ninja")
LIBRARY_SUFFIXES = (".so", ".dylib", ".dll", ".a", ".lib")


def target_dir() -> pathlib.Path:
    configured = subprocess.run(["just", "_editor-target-dir"], cwd=ROOT, capture_output=True,
                                text=True, check=True).stdout.strip()
    return (ROOT / configured).resolve()


def editor_binaries(directory: pathlib.Path) -> list[pathlib.Path]:
    names = ("cyberdyne-editor", "cyberdyne-editor.exe")
    return [path for path in directory.glob("*/*") if path.name in names and path.is_file()]


def engine_state(tree: pathlib.Path) -> dict[str, int]:
    """Ninja's log and the engine's libraries, by modification time; empty without a tree."""
    if not (tree / "build.ninja").is_file():
        return {}
    state = {".ninja_log": (tree / ".ninja_log").stat().st_mtime_ns
             if (tree / ".ninja_log").exists() else 0}
    for path in tree.rglob("*"):
        if path.suffix in LIBRARY_SUFFIXES and "_deps" not in path.parts and path.is_file():
            state[str(path.relative_to(tree))] = path.stat().st_mtime_ns
    return state


def write_shims(directory: pathlib.Path, record: pathlib.Path) -> None:
    for tool in SHIMMED:
        shim = directory / tool
        shim.write_text(f'#!/usr/bin/env bash\necho "{tool} $*" >> "{record.as_posix()}"\n'
                        "exit 1\n", encoding="utf-8")
        shim.chmod(0o755)


def main() -> int:
    targets = target_dir()
    tree = pathlib.Path(os.environ.get("CY_BUILD_DIR") or ROOT / "build/dev")
    before_engine = engine_state(tree)
    before_binaries = {path: path.stat().st_mtime_ns for path in editor_binaries(targets)}

    now = time.time()
    os.utime(ENTRY, (now, now))

    with tempfile.TemporaryDirectory() as scratch:
        shims = pathlib.Path(scratch) / "bin"
        shims.mkdir()
        record = pathlib.Path(scratch) / "calls.txt"
        write_shims(shims, record)
        environment = dict(os.environ)
        environment["PATH"] = os.pathsep.join([str(shims), environment.get("PATH", "")])
        result = subprocess.run(["just", "build-editor"], cwd=ROOT, env=environment)
        calls = record.read_text(encoding="utf-8").strip() if record.exists() else ""

    failures = []
    if result.returncode != 0:
        failures.append(f"`just build-editor` exited {result.returncode}")
    if calls:
        failures.append(f"the editor build ran the engine's build tools:\n{calls}")
    rebuilt = [path for path in editor_binaries(targets)
               if path.stat().st_mtime_ns != before_binaries.get(path)]
    if not rebuilt:
        failures.append(f"no editor binary under {targets} was rebuilt after {ENTRY.name} changed")
    after_engine = engine_state(tree)
    changed = sorted(name for name, stamp in before_engine.items()
                     if after_engine.get(name) != stamp)
    if changed:
        failures.append(f"the engine tree {tree} changed: {', '.join(changed[:5])}")

    if failures:
        print("editor isolation: FAILED\n  " + "\n  ".join(failures), file=sys.stderr)
        return 1
    engine = (f"the engine tree {tree} ({len(before_engine) - 1} libraries) untouched"
              if before_engine else f"no engine tree at {tree}: the editor built without one")
    print(f"editor isolation: {rebuilt[0].relative_to(targets)} rebuilt with no cmake or ninja "
          f"call, and {engine}")
    return 0


if __name__ == "__main__":
    if shutil.which("just") is None:
        print("editor isolation: `just` is not on PATH", file=sys.stderr)
        sys.exit(2)
    sys.exit(main())
