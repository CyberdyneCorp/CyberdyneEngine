#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Crash the build a player has, and place the crash on its source line from the archive alone.

`diagnostics-profiling-and-crash` — "Crash artefacts": "WHEN a shipping build crashes on a player's
machine THEN the artefact SHALL identify the build and carry offsets that symbolicate against
archived symbols", and "No editor required". `diagnostics.crash` covers what the report contains;
this covers what a player's copy is: stripped, moved somewhere else, and run with nothing beside it.

  1. `tools/build/symbols.py` strips the probe and archives its symbols, as packaging does.
  2. The stripped copy runs in an empty directory with an empty environment, and dies.
  3. The report names the module and the build-id the linker gave it. Neither it nor the stripped
     binary can say where the fault was.
  4. `crash_inspect.py --symbols <archive>` finds the symbols by that id and names the function, the
     file and the line that faulted.

Run in every profile; the `profiles` gate runs it in `release`, which is the configuration a
game ships. ELF only, as `symbols.py` is.
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

FUNCTION = "fault_at"
MODULE = re.compile(r"^\s+player-game base=0x[0-9a-f]+ id=(?P<id>[0-9a-f]{16,40})$", re.MULTILINE)


def run(command: list, **options) -> subprocess.CompletedProcess:
    return subprocess.run([str(part) for part in command], capture_output=True, text=True,
                          timeout=120, check=False, **options)


def fault_line(source: Path) -> int:
    """The line of the store that faults, read from the source so that editing it moves the test."""
    for number, line in enumerate(source.read_text(encoding="utf-8").splitlines(), start=1):
        if line.strip() == "*target = 1;":
            return number
    raise SystemExit(f"{source} has no faulting store; update this test with the probe")


def crash(binary: Path, work: Path) -> tuple[int, str, Path | None]:
    reports = work / "reports"
    # An empty environment: no debugger's, no editor's, and none of this build's own variables. Only a
    # sanitized build reads these: a player's dies of the fault, where a sanitizer takes it and exits.
    alone = {f"{name}_OPTIONS": "handle_segv=0" for name in ("ASAN", "TSAN")}
    finished = run([binary, reports, "segv"], cwd=work, env=alone)
    lines = finished.stdout.split()
    if "mode-not-available" in lines:
        return finished.returncode, "mode-not-available", None
    written = sorted(reports.glob("crash-*.txt"))
    return finished.returncode, finished.stderr, written[0] if written else None


def check(arguments: argparse.Namespace, work: Path) -> list[str]:
    archive = work / "archive"
    # Somewhere the build never was, under a name it never had.
    shipped = work / "installed" / "player-game"
    split = run([sys.executable, arguments.symbols_tool, "split", arguments.probe,
                 "--out", shipped, "--store", archive, "--build", "crash-probe"])
    if split.returncode != 0:
        return [f"the probe could not be stripped: {split.stderr.strip()}"]

    status, said, report = crash(shipped, work)
    if said == "mode-not-available":
        print("skipped: UndefinedBehaviorSanitizer diagnoses the fault before the signal")
        return []
    if report is None or status >= 0:
        return [f"the stripped build left no report (status {status}): {said}"]
    text = report.read_text(encoding="utf-8", errors="replace")

    failures = []
    module = MODULE.search(text)
    if "build_identity: crash-probe" not in text:
        failures.append("the report does not identify the build")
    if module is None:
        failures.append("the report names no build-id for the crashed module")
    if FUNCTION in text:
        failures.append("the report already names the function; the probe was not stripped")

    alone = run([sys.executable, arguments.inspect, report, "--symbolicate",
                 "--binaries", shipped.parent])
    if FUNCTION in alone.stdout:
        failures.append("the stripped binary symbolicated itself, so the archive proves nothing")

    placed = run([sys.executable, arguments.inspect, report, "--symbols", archive])
    expected = f"{arguments.source.name}:{fault_line(arguments.source)}"
    found = [line for line in placed.stdout.splitlines() if FUNCTION in line]
    if not found:
        failures.append(f"the archive did not name {FUNCTION}")
    elif not any(expected in line for line in found):
        failures.append(f"expected {FUNCTION} at {expected}, got: {found[0].strip()}")
    if failures:
        failures.append(f"--- report ---\n{text}\n--- reader ---\n{placed.stdout}{placed.stderr}")
    else:
        print(f"build-id {module.group('id')}: {found[0].strip()}")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", type=Path, required=True)
    parser.add_argument("--source", type=Path, required=True, help="the probe's source file")
    parser.add_argument("--inspect", type=Path, required=True, help="tools/trace/crash_inspect.py")
    parser.add_argument("--symbols-tool", type=Path, required=True, help="tools/build/symbols.py")
    arguments = parser.parse_args()
    for tool in ("objcopy", "addr2line"):
        if shutil.which(tool) is None:
            print(f"{tool} is not on PATH; binutils is what splits and reads symbols",
                  file=sys.stderr)
            return 1
    with tempfile.TemporaryDirectory() as directory:
        failures = check(arguments, Path(directory))
    for failure in failures:
        print(failure, file=sys.stderr)
    print("crash symbols: PASS" if not failures else "crash symbols: FAIL")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
