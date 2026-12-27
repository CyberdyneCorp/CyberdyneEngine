#!/usr/bin/env python3
"""Run a program that crashes, then read the artefact it left.

`diagnostics-profiling-and-crash` — "Crash artefacts": the scenarios are that a shipping build's
crash is diagnosable from the artefact alone, and that no editor, debugger or network is required to
write it. This test is the second scenario performed: a bare process, a real signal, and a file.

Task 3.5.8. Exit status is 0 when the artefact is complete.
"""

from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import tempfile
import zipfile

# What "contains no absolute path from the build machine" looks like as a pattern. The same three
# shapes the `m9:crash-artefact-paths` ledger criterion greps for, held here as well so the property
# is defended by `ctest -R diag_crash` and not only by a milestone recipe nobody runs on a branch.
ABSOLUTE_PATH = re.compile(r"(/home/|/Users/|[A-Za-z]:\\)")


# Printed by the probe when the mode it was asked for cannot run in this build. Two reasons, and
# both are the build being honest rather than the handler being broken: Profile and Shipping compile
# CY_ASSERT out, so the `assert` mode has nothing to fire; UndefinedBehaviorSanitizer diagnoses the
# `segv` mode's null store before the hardware faults, so no signal reaches the handler.
# `unallocated` needs an allocator the probe can come before: glibc's, with no sanitizer.
SKIPPED = ("assertions-compiled-out", "mode-not-available", "heap-not-watched")

SKIP_REASON = {
    "assertions-compiled-out": "assertions are compiled out in this configuration",
    "heap-not-watched": "the probe cannot watch this build's allocator",
    "mode-not-available": "UndefinedBehaviorSanitizer diagnoses the fault before the signal",
}

# The probe's status when its handler calls malloc() in the `unallocated` mode.
ALLOCATED = 77

PROBE_SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "crash_probe.cpp")

# Everything here is required with a trace open and without one: a shipped game opens none.
REQUIRED = (
    ("cyberdyne-crash-report", "the artefact identifies itself"),
    ("engine_version: 0.0.0-probe", "the build that produced it"),
    ("classifications:", "what the artefact may contain, declared"),
    ("[fault]", "the fault section"),
    ("last_frame: 4242", "the last frame the process reached"),
    ("[breadcrumbs]", "the breadcrumb ring"),
    ("level.transition", "a breadcrumb that survived the crash"),
    ("os: ", "the operating system it ran on"),
    ("processors: ", "the machine it ran on"),
    ("thread: ", "the thread that died"),
    ("[log]", "the log tail"),
    ("info probe probe.drained", "a log line the consumer had already taken"),
    ("error probe probe.save_failed", "a log line the consumer never reached"),
    ("warning probe diagnostic", "a warning that came through base's sink"),
    ("diagnostic_message=a warning from a layer above", "and what it said"),
    ("probe_message=cannot open slot1.sav", "its fields, with the player's path reduced to a name"),
    ("probe_retries=3", "its typed values"),
    ("probe_token=<redacted>", "the credential, withheld and said to be"),
    ("[trace]", "the trace tail"),
    ("frame.begin trace frame a=4242", "the frame it was in, by name"),
    ("instant probe probe.working", "the last trace event before the fault"),
    ("[modules]", "the module table captured when the handler installed"),
    ("[backtrace]", "the backtrace section"),
    ("[end]", "the report is complete, not truncated"),
)


def run(probe: str, directory: str, mode: str) -> tuple[int, str]:
    completed = subprocess.run([probe, directory, mode], capture_output=True, text=True,
                               timeout=60, check=False)
    lines = completed.stdout.strip().splitlines()
    if not lines:
        print(f"the probe printed no report path; stderr: {completed.stderr}", file=sys.stderr)
        return 1, ""
    # The probe prints the report path at installation, before it knows which mode it will take, so
    # a mode that cannot run says so on a later line rather than by withholding the path.
    for sentinel in SKIPPED:
        if sentinel in lines:
            return completed.returncode, sentinel
    return completed.returncode, lines[0]


def phrases_of(mode: str) -> list[str]:
    """What this way of dying must put in the report, beyond what every report carries."""
    if mode in ("segv", "untraced", "unallocated"):
        # The fault by the platform's own name for it: a signal on POSIX, a structured exception on
        # Windows, where the same store is an access violation and there is no SIGSEGV to name.
        fault = "EXCEPTION_ACCESS_VIOLATION" if sys.platform == "win32" else "SIGSEGV"
        return [fault, "\npc: 0x"]
    if mode == "fatal":
        # A shipped game opens no trace. Its fatal assertion still says what was false, where, and
        # what its author wrote about it, in the fault and as the last log line.
        return ["fatal assertion", "\ndetail: argc < 0\n", *site_of("CY_FATAL_ASSERT(argc"),
                "\nmessage: the save index is corrupt: index.db\n", "fatal assert assertion.failed at "]
    if mode == "assert":
        # A failed CY_ASSERT is a fault the engine detected itself, and it produces the same
        # artefact a signal does, naming the expression that was false.
        return ["fatal assertion", "resident < 0", *site_of("CY_ASSERT_MSG(resident")]
    return []


def site_of(statement: str) -> list[str]:
    """The `site:` line for the probe's statement: its file, and the line it is on today."""
    with open(PROBE_SOURCE, encoding="utf-8") as source:
        line = next(number for number, text in enumerate(source, 1) if statement in text)
    return ["\nsite: ", f"crash_probe.cpp:{line}\n"]


def check(report: str, mode: str) -> int:
    wanted = REQUIRED + tuple((phrase, f"what a {mode} says") for phrase in phrases_of(mode))
    missing = [(needle, why) for needle, why in wanted if needle not in report]
    for needle, why in missing:
        print(f"missing {needle!r}: {why}", file=sys.stderr)
    failures = len(missing)
    if "hunter2" in report:
        print("the report carries a field classified Secret", file=sys.stderr)
        failures += 1
    # One frame per line, each carrying an address; a report with none is valid only on a platform
    # that provides no backtrace, and says so.
    section = report.split("[backtrace]", 1)[-1]
    frames = [line for line in section.splitlines() if "0x" in line]
    if len(frames) < 3 and "<no backtrace available" not in section:
        print(f"the backtrace has {len(frames)} frames", file=sys.stderr)
        failures += 1
    return failures + check_no_paths(report, section)


def check_no_paths(report: str, backtrace: str) -> int:
    """`diagnostics-profiling-and-crash`: a produced artefact carries no absolute build-machine path.

    THIS IS THE REGRESSION TEST FOR `m9:crash-artefact-paths`, and it is written against the failure
    that actually happened rather than against the requirement's wording alone. The frames used to
    be written by `backtrace_symbols_fd()`, which emits each module exactly as the loader resolved
    it — an absolute path under the account's home for any binary that was not invoked by a relative
    one. So two checks, and the second is the one with teeth: the artefact as a whole carries no
    `/home/…`, `/Users/…` or `C:\…`, AND the backtrace section carries no directory separator at
    all, which fails the moment a frame goes back to being written as a path regardless of where
    this machine happens to keep its home directory.
    """
    failures = 0
    leaked = [line for line in report.splitlines() if ABSOLUTE_PATH.search(line)]
    if leaked:
        print(f"the artefact carries {len(leaked)} absolute build-machine path(s); the first is "
              f"{leaked[0].strip()!r}", file=sys.stderr)
        failures += 1
    pathy = [line for line in backtrace.splitlines() if "/" in line or "\\" in line]
    if pathy:
        print(f"a backtrace frame carries a path separator: {pathy[0].strip()!r}. Frames name a "
              f"module by BASENAME and an offset — see crash_handler_posix.cpp.", file=sys.stderr)
        failures += 1
    return failures


def check_reader(inspect: str, report: str) -> int:
    """The artefact is read back by the tool that ships to read it.

    `tools/trace/crash_inspect.py` is the whole of `just diagnose-crash`, and until M10 changed the
    frame format to close `m9:crash-artefact-paths` it was reachable from no test at all — so a
    reader that stopped parsing the artefact would have been found by a person with a crash on their
    hands. It is run here over the report this test just produced, and its own completeness check
    (every named section present, parsed) is what decides.
    """
    completed = subprocess.run([sys.executable, inspect, report], capture_output=True, text=True,
                               timeout=60, check=False)
    failures = 0
    if completed.returncode != 0:
        print(f"crash_inspect.py rejected the artefact it is meant to read: "
              f"{completed.stderr.strip()}", file=sys.stderr)
        failures += 1
    # It must have PARSED the frames, not merely not crashed: "0 frames" is what a reader that no
    # longer understands the format prints, and it prints it with status 0.
    for needle in ("backtrace  ", "modules  "):
        if needle not in completed.stdout:
            print(f"crash_inspect.py printed no {needle.strip()} line", file=sys.stderr)
            failures += 1
    if "backtrace            0 frames" in completed.stdout:
        print("crash_inspect.py parsed no frames out of a report that has them; the reader and the "
              "writer have gone out of step", file=sys.stderr)
        failures += 1
    return failures


def check_bundle(bundle: str, build_dir: str, report: str) -> int:
    """`just diagnose-bundle` over a real crash holds everything the workflow promises.

    `developer-workflow-and-just`: build identity, configuration, logs, trace and crash artefact. A
    crash report alone supplies all five, because it carries the tails.
    """
    out = report + ".zip"
    for command in (["--crash", report, "--build-dir", build_dir, "--out", out],
                    ["--verify", out]):
        completed = subprocess.run([sys.executable, bundle, *command], capture_output=True,
                                   text=True, timeout=60, check=False)
        if completed.returncode != 0:
            print(f"bundle.py {command[0]} failed: {completed.stderr.strip()}", file=sys.stderr)
            return 1
    with zipfile.ZipFile(out) as archive:
        manifest = archive.read("MANIFEST.txt").decode("utf-8")
        logs = [archive.read(name).decode("utf-8") for name in archive.namelist()
                if name.startswith("logs/")]
    absent = [part for part in ("identity", "configuration", "logs", "trace", "crash")
              if f"\n{part}: absent" in manifest or f"\n{part}: " not in manifest]
    if absent:
        print(f"the bundle holds no {', '.join(absent)}:\n{manifest}", file=sys.stderr)
        return 1
    if not any("probe.save_failed" in text for text in logs):
        print("the bundle's log is not the crashed session's", file=sys.stderr)
        return 1
    return 0


def check_default_directory(args: argparse.Namespace, directory: str) -> int:
    """With no argument, the reader opens the report the engine wrote where the engine chose.

    The probe is told no directory, so it takes the engine's own default under each variable that
    moves it, and `crash_inspect.py` has to follow with the same environment.
    """
    names = ("CY_CRASH_DIR", "XDG_STATE_HOME", "HOME", "LOCALAPPDATA")
    tried = (("CY_CRASH_DIR", "LOCALAPPDATA") if sys.platform == "win32"
             else ("CY_CRASH_DIR", "XDG_STATE_HOME", "HOME"))
    inherited = {name: value for name, value in os.environ.items() if name not in names}
    failures = 0
    for index, name in enumerate(tried):
        # The variables that come after this one are set too, to somewhere there is no report.
        environment = dict(inherited)
        for later in tried[index:]:
            environment[later] = os.path.join(directory, f"by-{name}", later)
        probe = subprocess.run([args.probe, "", "report"], capture_output=True, text=True,
                               timeout=60, check=False, env=environment)
        written = probe.stdout.splitlines()[0] if probe.stdout else "<none>"
        read = subprocess.run([sys.executable, args.inspect], capture_output=True, text=True,
                              timeout=60, check=False, env=environment)
        found = read.stdout.splitlines()[0] if read.stdout else read.stderr.strip()
        if not os.path.isfile(written) or os.path.normpath(found) != os.path.normpath(written):
            print(f"default directory from {name}: the engine wrote {written!r} and the reader "
                  f"found {found!r}", file=sys.stderr)
            failures += 1
    return failures


def check_mode(args: argparse.Namespace, directory: str, mode: str) -> int:
    """Kill the probe one way and check what it left. A mode this build compiles out is skipped."""
    status, path = run(args.probe, directory, mode)
    if not path:
        return 1
    if mode == "unallocated" and status == ALLOCATED:
        # A process that died inside malloc() holds its lock, and would hang here with no report.
        print("the crash handler allocated memory", file=sys.stderr)
        return 1
    if path in SKIPPED:
        # Skipping is the honest result; every other mode still runs here, and an ordinary
        # development build runs them all.
        print(f"{mode}: skipped — {SKIP_REASON[path]}")
        return 0
    if not os.path.exists(path):
        print(f"{mode}: no report at {path}", file=sys.stderr)
        return 1
    with open(path, "r", encoding="utf-8", errors="replace") as handle:
        report = handle.read()
    problems = check(report, mode)
    if args.inspect:
        problems += check_reader(args.inspect, path)
    if args.bundle and mode in ("segv", "fatal"):
        problems += check_bundle(args.bundle, args.build_dir, path)
    if problems:
        print(f"--- {mode} report ---\n{report}", file=sys.stderr)
    print(f"{mode}: {os.path.basename(path)}, {len(report)} bytes, "
          f"{'complete' if problems == 0 else 'INCOMPLETE'}")
    return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--probe", required=True, help="the crash probe executable")
    parser.add_argument("--inspect", help="tools/trace/crash_inspect.py, run over what the probe "
                                          "wrote so the reader and the writer stay in step")
    parser.add_argument("--bundle", help="tools/trace/bundle.py, run over the same report")
    parser.add_argument("--build-dir", default="", help="the tree the probe was built in")
    args = parser.parse_args()

    with tempfile.TemporaryDirectory() as directory:
        failures = sum(check_mode(args, directory, mode)
                       for mode in ("segv", "abort", "report", "assert", "fatal", "untraced",
                                    "unallocated"))
        if args.inspect:
            failures += check_default_directory(args, directory)

    print("crash: PASS" if failures == 0 else f"crash: {failures} failures")
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
