#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The defect bundle: what it holds, what it says is absent, and what it refuses.

`diagnostics.crash` packs a bundle from the report a real crash left. This covers the parts a crash
of the probe does not have — a replay, a view state, a separate log — and every refusal. Needs no
build. Run through `just ci-check`.
"""

from __future__ import annotations

import os
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

from crash_inspect import default_directory

HERE = Path(__file__).resolve().parent

REPORT = """\
cyberdyne-crash-report 1
engine_version: 0.9.0
build_configuration: Shipping
build_identity: build-0042
os: Linux 6.8 x86_64

[log] 2 of last 32
  t=10 info save save.started
  t=20 error save save.failed reason=full

[trace] 1 of last 64
  t=20 thread=0 log save save.failed a=4 b=0

[end]
"""
QUIET_REPORT = REPORT.split("[log]")[0] + "[log] 0 of last 32\n\n[trace] 0 of last 64\n\n[end]\n"
REPRODUCTION = """\
cyberdyne-reproduction 1
build_identity: build-0042

[artefacts]
replay_log: session.cylog
capture:
crash_report: crash-1.txt

[end]
"""


def bundle(*arguments: object, **settings: object) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, str(HERE / "bundle.py"), *map(str, arguments)],
                          capture_output=True, text=True, check=False, **settings)


def manifest_of(path: Path) -> dict[str, str]:
    with zipfile.ZipFile(path) as archive:
        lines = archive.read("MANIFEST.txt").decode("utf-8").splitlines()[2:]
    return {part: rest for part, _, rest in (line.partition(": ") for line in lines)}


def repacked(source: Path, out: Path, drop: str = "", change: str = "") -> Path:
    """The same bundle with one member left out or altered."""
    with zipfile.ZipFile(source) as before, zipfile.ZipFile(out, "w") as after:
        for name in before.namelist():
            if name != drop:
                after.writestr(name, before.read(name) + (b"!" if name == change else b""))
    return out


def everything_is_packed(work: Path) -> list[str]:
    """Every part the requirement lists is in the bundle, the replay found through its artefact."""
    out = work / "full.zip"
    made = bundle("--crash", work / "crash-1.txt", "--log", work / "server.log",
                  "--reproduction", work / "session.repro", "--view-state", work / "view.txt",
                  "--build-dir", work / "tree", "--out", out)
    if made.returncode != 0:
        return [f"the bundle was not written: {made.stderr.strip()}"]
    manifest = manifest_of(out)
    failures = [f"{part} is {manifest.get(part, 'unmentioned')}"
                for part in ("identity", "configuration", "logs", "trace", "crash", "reproduction",
                             "replay", "view-state")
                if manifest.get(part, "absent, ").startswith("absent, ")]
    with zipfile.ZipFile(out) as archive:
        for name, needle in (("identity.txt", "build-0042"), ("configuration.txt", "checkout.CY_AI=ON"),
                             ("logs/session.log", "save.failed"), ("logs/server.log", "listening"),
                             ("replay/session.cylog", "commands")):
            if name not in archive.namelist() or needle not in archive.read(name).decode():
                failures.append(f"{name} does not carry {needle!r}")
        if "/home/" in archive.read("configuration.txt").decode():
            failures.append("the configuration carries a path from this machine")
    if bundle("--verify", out).returncode != 0:
        failures.append("the bundle does not verify")
    return failures


def files_with_one_name_are_all_packed(work: Path) -> list[str]:
    """A client's and a server's log often share a name, and either may share the session log's."""
    given = {"client/x.log": "from the client", "server/x.log": "from the server",
             "upper/X.LOG": "from a third", "client/session.log": "a log of my own"}
    arguments: list[object] = []
    for name, text in given.items():
        path = work / name
        path.parent.mkdir(exist_ok=True)
        path.write_text(text, encoding="utf-8")
        arguments += ["--log", path]
    out = work / "same-names.zip"
    made = bundle("--crash", work / "crash-1.txt", *arguments, "--build-dir", work / "tree",
                  "--out", out)
    if made.returncode != 0:
        return [f"the bundle was not written: {made.stderr.strip()}"]
    with zipfile.ZipFile(out) as archive:
        names = [name for name in archive.namelist() if name.startswith("logs/")]
        texts = [archive.read(name).decode() for name in names]
        listed = archive.read("MANIFEST.txt").decode()
    failures = [f"{text!r} is in no log of the bundle"
                for text in (*given.values(), "save.failed")
                if not any(text in packed for packed in texts)]
    if len({name.casefold() for name in names}) != 5:
        failures.append(f"five logs were packed as {names}")
    failures += [f"{name} is listed {listed.count(f': {name} ')} times" for name in names
                 if listed.count(f": {name} ") != 1]

    # What an earlier version wrote: one file under a name the manifest lists twice.
    doubled = work / "doubled.zip"
    line = next(line for line in listed.splitlines() if line.startswith("logs: "))
    with zipfile.ZipFile(out) as before, zipfile.ZipFile(doubled, "w") as after:
        for name in before.namelist():
            after.writestr(name, before.read(name) if name != "MANIFEST.txt" else
                           listed.replace(line, f"{line}\n{line}"))
    if bundle("--verify", doubled).returncode == 0:
        failures.append("a manifest that lists one file twice verified")
    return failures


def the_configuration_is_the_crashed_builds(work: Path) -> list[str]:
    """The options packed are of the report's configuration, from whichever tree has it, or none."""
    trees = work / "trees"
    for name, kind in (("dev", "Development"), ("release", "Shipping")):
        (trees / name).mkdir(parents=True)
        (trees / name / "CMakeCache.txt").write_text(
            f"CMAKE_BUILD_TYPE:STRING={kind}\nCY_PROFILE:STRING={name}\n", encoding="utf-8")
    out = work / "configured.zip"
    bundle("--crash", work / "crash-1.txt", "--build-dir", trees / "dev", "--out", out)
    with zipfile.ZipFile(out) as archive:
        packed = archive.read("configuration.txt").decode()
    failures = []
    if packed != "checkout.CMAKE_BUILD_TYPE=Shipping\ncheckout.CY_PROFILE=release\n":
        failures.append(f"a Shipping report was packed with {packed!r}")

    (trees / "release" / "CMakeCache.txt").unlink()
    bundle("--crash", work / "crash-1.txt", "--build-dir", trees / "dev", "--out", out)
    said = manifest_of(out).get("configuration", "")
    if not said.startswith("absent, ") or "Shipping" not in said:
        failures.append(f"with no Shipping tree the manifest says {said!r}")
    return failures


def reports_are_looked_for_where_the_engine_writes_them(work: Path) -> list[str]:
    """The engine's order, on both kinds of platform, and a bundle made from a report found by it.

    `diagnostics.crash` runs the engine and the reader under each variable of its own platform.
    """
    everything = {"CY_CRASH_DIR": "/c", "XDG_STATE_HOME": "/x", "HOME": "/h", "LOCALAPPDATA": "/l"}

    def without(*names: str) -> dict[str, str]:
        return {name: value for name, value in everything.items() if name not in names}

    failures = []
    for windows, environment, expected in (
        (False, everything, "/c"),
        (False, {**everything, "CY_CRASH_DIR": ""}, "/x/cyberdyne/crashes"),
        (False, without("CY_CRASH_DIR"), "/x/cyberdyne/crashes"),
        (False, without("CY_CRASH_DIR", "XDG_STATE_HOME"), "/h/.local/state/cyberdyne/crashes"),
        (False, {}, "."),
        (True, everything, "/c"),
        (True, without("CY_CRASH_DIR"), "/l/Cyberdyne/crashes"),
        (True, without("CY_CRASH_DIR", "LOCALAPPDATA"), "."),
    ):
        found = default_directory(environment, windows)
        if found != Path(expected):
            failures.append(f"windows={windows} {environment}: {found}, expected {expected}")

    reports = work / "reports"
    reports.mkdir()
    (reports / "crash-7.txt").write_text(REPORT, encoding="utf-8")
    out = work / "found.zip"
    made = bundle("--out", out, env={**os.environ, "CY_CRASH_DIR": str(reports)})
    if made.returncode != 0 or "crash/crash-7.txt" not in manifest_of(out).get("crash", ""):
        failures.append(f"the report in CY_CRASH_DIR was not found: {made.stderr.strip()}")
    return failures


def an_absence_is_explained(work: Path) -> list[str]:
    """A part there is nothing for is in the manifest with its reason."""
    out = work / "quiet.zip"
    bundle("--crash", work / "quiet.txt", "--build-dir", work / "nowhere" / "none", "--out", out)
    manifest = manifest_of(out)
    return [f"{part} is not explained: {manifest.get(part)!r}"
            for part in ("configuration", "logs", "trace", "replay", "view-state")
            if not manifest.get(part, "").startswith("absent, ")]


def a_damaged_bundle_is_found(work: Path) -> list[str]:
    out = work / "whole.zip"
    bundle("--crash", work / "crash-1.txt", "--build-dir", work / "tree", "--out", out)
    failures = []
    for damage in ({"drop": "crash/crash-1.txt"}, {"change": "logs/session.log"},
                   {"drop": "MANIFEST.txt"}):
        if bundle("--verify", repacked(out, work / "damaged.zip", **damage)).returncode == 0:
            failures.append(f"a bundle damaged by {damage} verified")
    return failures


def what_cannot_be_reported_is_refused(work: Path) -> list[str]:
    failures = []
    for name, arguments in (
        ("a crash report that is not there", ("--crash", work / "nothing.txt")),
        ("a replay that is not there", ("--crash", work / "crash-1.txt", "--replay", work / "no")),
        ("a reproduction the engine did not write",
         ("--crash", work / "crash-1.txt", "--reproduction", work / "server.log")),
    ):
        out = work / "refused.zip"
        if bundle(*arguments, "--out", out).returncode == 0 or out.exists():
            failures.append(f"{name} was accepted")
    return failures


def logs_are_filtered_by_level(work: Path) -> list[str]:
    shown = subprocess.run([sys.executable, str(HERE / "logs.py"), str(work / "crash-1.txt"),
                            "--level", "warning"], capture_output=True, text=True, check=False)
    if "save.failed" not in shown.stdout or "save.started" in shown.stdout:
        return [f"--level warning printed: {shown.stdout!r}"]
    return []


CASES = (everything_is_packed, files_with_one_name_are_all_packed,
         the_configuration_is_the_crashed_builds,
         reports_are_looked_for_where_the_engine_writes_them, an_absence_is_explained, a_damaged_bundle_is_found,
         what_cannot_be_reported_is_refused, logs_are_filtered_by_level)


def main() -> int:
    failed = 0
    with tempfile.TemporaryDirectory(prefix="cy-bundle-") as directory:
        work = Path(directory)
        for name, text in {"crash-1.txt": REPORT, "quiet.txt": QUIET_REPORT,
                           "session.repro": REPRODUCTION, "session.cylog": "commands\n",
                           "server.log": "listening\n", "view.txt": "camera 0 0 0\n"}.items():
            (work / name).write_text(text, encoding="utf-8")
        (work / "tree").mkdir()
        (work / "tree" / "CMakeCache.txt").write_text(
            "CMAKE_BUILD_TYPE:STRING=Shipping\nCY_AI:BOOL=ON\nCY_DEPS_CACHE:PATH=/home/ada/cache\n", encoding="utf-8")
        for case in CASES:
            failures = case(work)
            failed += bool(failures)
            print(f"{'fail' if failures else 'ok  '} {case.__name__.replace('_', ' ')}")
            for failure in failures:
                print(f"       {failure}", file=sys.stderr)
    print(f"diagnostic bundle: {len(CASES) - failed}/{len(CASES)} passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
