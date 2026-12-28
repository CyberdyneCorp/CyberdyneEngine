#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Lose a graphics device, then read the report it left.

`diagnostics-profiling-and-crash`, "Graphics device diagnostics": the artefact names the last
executing pass and its pipeline rather than only that the device was removed. The probe draws whole
frames through the render graph and loses the device where CY_RHI_LOSE_DEVICE says; the loss is
simulated at the API and everything after it is what a real one runs. The report is read by
`crash_inspect.py`, the tool a person reads it with, and packed by `bundle.py`.
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

LOST = 3
NO_DEVICE = 4
SKIPPED = 77
ABSOLUTE_PATH = re.compile(r"(/home/|/Users/|[A-Za-z]:\\)")


class Probe:
    def __init__(self, arguments: argparse.Namespace, work: Path) -> None:
        self.arguments = arguments
        self.work = work

    def run(self, name: str, frames: int | str, **settings: str) -> tuple[int, str, str]:
        """(exit status, the report's text or nothing, its path) for one run of the probe."""
        directory = self.work / name
        environment = {key: value for key, value in os.environ.items()
                       if not key.startswith("CY_RHI_")}
        done = subprocess.run(
            [self.arguments.probe, str(directory), self.arguments.backend, str(frames)],
            env={**environment, **settings}, capture_output=True, text=True, timeout=60,
            check=False)
        reports = sorted(directory.glob("crash-*.txt")) if directory.is_dir() else []
        if len(reports) > 1:
            raise SystemExit(f"{name}: one loss wrote {len(reports)} reports")
        text = reports[0].read_text(encoding="utf-8") if reports else ""
        # By name: the program joins its path with a slash on every platform.
        if reports and f"{reports[0].name}\n" not in done.stdout:
            raise SystemExit(f"{name}: the program was not told where its report is:\n{done.stdout}")
        return done.returncode, text, str(reports[0]) if reports else ""

    def tool(self, name: str, *arguments: str) -> subprocess.CompletedProcess:
        return subprocess.run([sys.executable, str(Path(self.arguments.tools) / name), *arguments],
                              capture_output=True, text=True, timeout=60, check=False)


def missing(what: str, text: str, wanted: list[str]) -> list[str]:
    """Each phrase that is not in `text` after the one before it."""
    at = 0
    problems = []
    for phrase in wanted:
        found = text.find(phrase, at)
        if found < 0:
            problems.append(f"{what}: no {phrase!r} where it belongs")
        else:
            at = found + len(phrase)
    return problems


def a_loss_inside_a_pass(probe: Probe) -> list[str]:
    """Frame 5's, one pass done and the next in its second draw group."""
    queues = 2 if probe.arguments.async_compute else 1
    # The submission of frame 5 that holds "light": the graph makes one per queue it uses.
    at = 5 * queues + queues
    # On a queue of its own "cull" is not in that submission, so nothing completes before "light".
    completed = 1 if queues == 1 else 0
    status, report, path = probe.run("inside", 20, CY_RHI_LOSE_DEVICE=f"{at}:{completed}:2")
    if status != LOST or not report:
        return [f"inside: exit {status}, and {'a' if report else 'no'} report"]
    grouped = "draws" in probe.arguments.level
    pipeline = ('gpu_likely_pipeline: "foliage.slang"' if grouped
                else "gpu_likely_pipeline: <one of the pass's 2")
    problems = missing("inside", report, [
        "cyberdyne-crash-report 1", "engine_version: 0.0.0-probe", "[fault]",
        "graphics device lost", "[graphics]", "gpu_loss: SIMULATED", "gpu_reason: ",
        'gpu_likely_pass: "light" on graphics, frame 5, running\n', pipeline,
        "gpu_device: ", "gpu_driver: ", "gpu_frame: 5\n", "gpu_memory",
        "gpu_queues: ", "graphics submitted=", "running=1", 'last submitted pass: "resolve" frame=5',
        "gpu_passes: ", 'running       frame=5 graphics', '"light"',
        'not-begun     frame=5 graphics', '"resolve"',
        "gpu_graph: ", '"light" frame=5', 'draw group 1 pipeline "light opaque"',
        'shader="empty.slang"', 'reads "visible instances" as ComputeStorageRead 4096 bytes',
        'writes "lit" as ComputeStorageWrite 64x32 R32Uint',
        'barrier before it: "', "[breadcrumbs]", "[end]"])
    if ABSOLUTE_PATH.search(report) or "secret-game" in report:
        problems.append("inside: the report carries a path from a pipeline's name")
    # The log has the loss in one line, for whoever has the log alone.
    if 'pass "light"' not in report.partition("\n[log]")[2].partition("\n[trace]")[0]:
        problems.append("inside: the log does not name the pass")
    return problems + read_back(probe, path)


def read_back(probe: Probe, path: str) -> list[str]:
    done = probe.tool("crash_inspect.py", path)
    problems = missing("reader", done.stdout, [
        "gpu_loss             SIMULATED", 'gpu_likely_pass      "light"', "gpu_likely_pipeline",
        "graphics submitted=", "gpu_passes           2 not completed", "running", '"light"',
        "log", "backtrace"])
    if done.returncode != 0:
        problems.append(f"reader: exit {done.returncode}: {done.stderr.strip()}")
    out = path + ".zip"
    packed = probe.tool("bundle.py", "--crash", path, "--build-dir", probe.arguments.build_dir,
                        "--out", out)
    if packed.returncode != 0:
        return [*problems, f"bundle: {packed.stderr.strip()}"]
    with zipfile.ZipFile(out) as archive:
        held = archive.read(f"crash/{Path(path).name}").decode("utf-8")
    return problems + missing("bundle", held, ["[graphics]", "gpu_likely_pass"])


def a_torn_marker(probe: Probe) -> list[str]:
    status, report, _ = probe.run("torn", 20, CY_RHI_LOSE_DEVICE="1:0:1:torn")
    problems = [] if status == LOST else [f"torn: exit {status}"]
    return problems + missing("torn", report, ["gpu_likely_pass: ", "unreadable\n", "half written"])


def marking_switched_off(probe: Probe) -> list[str]:
    status, report, _ = probe.run("off", 20, CY_RHI_LOSE_DEVICE="4", CY_RHI_MARKERS="off")
    problems = [] if status == LOST else [f"off: exit {status}"]
    return problems + missing("off", report, ["gpu_loss: ", "gpu_likely_pass: <none", "gpu_markers: off"])


def a_queue_that_never_moves(probe: Probe) -> list[str]:
    """Nothing injected: the waits themselves decide the device is gone, after a second here."""
    # A hung device is left as it is, because the driver still holds its work: a leak, on purpose.
    status, report, _ = probe.run("hang", "hang", ASAN_OPTIONS="detect_leaks=0")
    if status == NO_DEVICE:
        print("hang: not evaluated, only a software device is given a queue that never moves")
        return []
    problems = [] if status == LOST else [f"hang: exit {status}"]
    return problems + missing("hang", report, [
        "gpu_loss: the graphics device stopped making progress",
        "gpu_reason: no queue and no marker moved", " from vkWaitSemaphores",
        'gpu_likely_pass: "cull"', "not-begun", "gpu_likely_because: no pass was running"])


def no_loss_no_report(probe: Probe) -> list[str]:
    """Two hundred frames go once round the markers' ring, and end as they should."""
    status, report, _ = probe.run("healthy", 200)
    return [] if status == 0 and not report else [f"healthy: exit {status}, report: {report[:200]!r}"]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("probe", "tools", "build-dir", "backend"):
        parser.add_argument(f"--{name}", required=True)
    arguments = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="cy-device-loss-") as scratch:
        probe = Probe(arguments, Path(scratch))
        status, report, _ = probe.run("ask", 20, CY_RHI_LOSE_DEVICE="1")
        if status == NO_DEVICE:
            print(f"no {arguments.backend} device on this machine")
            return SKIPPED
        # What the device can do decides what its report can say, and the report states both.
        arguments.async_compute = "\n  async-compute submitted=" in report
        arguments.level = ("draws" if "gpu_markers: passes and draw groups" in report else "passes")
        problems = []
        for case in (a_loss_inside_a_pass, a_torn_marker, marking_switched_off,
                     a_queue_that_never_moves, no_loss_no_report):
            problems += case(probe)
    for problem in problems:
        print(problem, file=sys.stderr)
    print(f"{arguments.backend}: {'FAILED' if problems else 'ok'}, markers by "
          f"{arguments.level}, async compute {arguments.async_compute}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
