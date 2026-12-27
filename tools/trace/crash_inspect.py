#!/usr/bin/env python3
"""Read a CyberdyneEngine crash report, and say how to symbolicate it.

`diagnostics-profiling-and-crash` — "Crash artefacts": the artefact is self-contained and
symbol-independent, usable on a machine with no symbols, and symbolication happens later against the
symbols the build archived. This reads the artefact, checks it is complete, and prints the
`addr2line` invocation that turns its offsets into source locations on a machine that has them.

Run by `just diagnose-crash`. Task 3.5.8.
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from collections.abc import Mapping
from pathlib import Path

SECTIONS = ("[fault]", "[breadcrumbs]", "[log]", "[trace]", "[modules]", "[backtrace]", "[end]")

# `  #3 libcy.so+0x000000000001b2c0 pc=0x00007f3c9a41b2c0`, and on a platform with no module table
# the same line without the module half. The engine stopped writing frames with backtrace_symbols_fd
# at M10 because that call emits the loader's absolute module path — `m9:crash-artefact-paths`; the
# offset here is what addr2line wants and the basename is all that is left of the path.
FRAME = re.compile(
    r"^#(?P<frame>\d+)\s+(?:(?P<module>[^\s+]+)\+(?P<offset>0x[0-9a-f]+)\s+)?"
    r"pc=(?P<address>0x[0-9a-f]+)$")

# `  libcy.so base=0x00007f3c9a400000 id=9f3c…`, one per loaded object, captured when the handler
# installed. The id is the linker's own stamp, and it is what `tools/build/symbols.py` archives a
# stripped binary's symbols under.
MODULE = re.compile(r"^(?P<module>\S+)\s+base=(?P<base>0x[0-9a-f]+)(?:\s+id=(?P<id>[0-9a-f]+))?$")


def section_of(report: str, heading: str) -> str:
    """The lines under `heading`, up to the next `[section]` line. The report gained sections between
    the breadcrumbs and the backtrace, so a reader that splits on a named later heading is a reader
    that breaks the next time one is added."""
    body = report.split(heading, 1)[-1]
    lines: list[str] = []
    for line in body.splitlines():
        if line.startswith("["):
            break
        lines.append(line)
    return "\n".join(lines).strip()


def read_fields(report: str) -> dict[str, str]:
    fields: dict[str, str] = {}
    for line in report.splitlines():
        if line.startswith("[") or ": " not in line or line.startswith("  "):
            continue
        key, _, value = line.partition(": ")
        fields.setdefault(key.strip(), value.strip())
    return fields


def frames_of(report: str) -> list[tuple[str, str]]:
    """(module basename, offset-or-address) per frame, in call order."""
    section = section_of(report, "[backtrace]")
    frames = []
    for line in section.splitlines():
        match = FRAME.match(line.strip())
        if match:
            frames.append((match.group("module") or "<unknown>",
                           match.group("offset") or match.group("address")))
    return frames


def modules_of(report: str) -> dict[str, str]:
    """Basename -> load base, from the table the handler captured at installation."""
    section = section_of(report, "[modules]")
    modules: dict[str, str] = {}
    for line in section.splitlines():
        match = MODULE.match(line.strip())
        if match:
            modules.setdefault(match.group("module"), match.group("base"))
    return modules


def module_ids_of(report: str) -> dict[str, str]:
    """Basename -> the linker's identifier, for the modules that carry one."""
    ids: dict[str, str] = {}
    for line in section_of(report, "[modules]").splitlines():
        match = MODULE.match(line.strip())
        if match and match.group("id"):
            ids.setdefault(match.group("module"), match.group("id"))
    return ids


def print_tail(report: str, heading: str, label: str, limit: int) -> None:
    """A bracketed section's lines, newest last, under the count its own heading carries."""
    lines = section_of(report, heading).splitlines()
    if len(lines) < 2:
        return
    print(f"  {label:<20} {lines[0].strip()}")
    for line in lines[1:][-limit:]:
        print(f"    {line.strip()}")


def graphics_of(report: str) -> dict[str, list[str]]:
    """The lost device's section: each of its fields, with the lines indented under it."""
    fields: dict[str, list[str]] = {}
    if "\n[graphics]" not in report:
        return fields
    current: list[str] = []
    for line in section_of(report, "\n[graphics]").splitlines():
        if line.startswith("gpu_"):
            key, _, value = line.partition(":")
            current = fields.setdefault(key, [])
            current.append(value.strip())
        elif line.strip():
            current.append(line.rstrip())
    return fields


def print_graphics(report: str, limit: int = 24) -> None:
    """What the device was doing when it was lost: the diagnosis, every queue, and the passes that
    had not completed. The whole of it, with each pass's resources and barriers, is in the report."""
    fields = graphics_of(report)
    for key, (value, *lines) in fields.items():
        if key in ("gpu_passes", "gpu_graph", "gpu_queues"):
            continue
        print(f"  {key:<20} {value}")
        for line in lines:
            print(f"  {line}")
    for line in fields.get("gpu_queues", [""])[1:]:
        print(f"  {line}")
    listed = fields.get("gpu_passes", [""])[1:]
    unfinished = [line for line in listed if not line.lstrip().startswith("completed")]
    if listed:
        print(f"  gpu_passes           {len(unfinished)} not completed, of {len(listed)}")
    for line in unfinished[:limit]:
        print(f"  {line}")
    if len(unfinished) > limit:
        print(f"    and {len(unfinished) - limit} more")


def print_report(path: Path, report: str) -> int:
    fields = read_fields(report)
    print(f"{path}")
    for key in ("engine_version", "build_configuration", "build_identity", "classifications",
                "os", "processors", "memory_bytes", "process", "thread", "description", "signal",
                "code", "address", "last_frame", "detail", "site", "message"):
        if key in fields:
            print(f"  {key:<20} {fields[key]}")

    print_graphics(report)

    # Up to the NEXT section rather than up to [backtrace]: [reproduction] and [modules] sit between
    # them, and splitting on the far one printed both of those as breadcrumbs.
    crumbs = section_of(report, "[breadcrumbs]").splitlines()
    if len(crumbs) > 1:
        print(f"  breadcrumbs          {crumbs[0].strip()}")
        for line in crumbs[1:]:
            print(f"    {line.strip()}")

    print_tail(report, "[log]", "log", limit=32)
    print_tail(report, "[trace]", "trace", limit=8)

    modules = modules_of(report)
    if modules:
        print(f"  modules              {len(modules)} loaded")

    frames = frames_of(report)
    print(f"  backtrace            {len(frames)} frames")
    for module, offset in frames[:16]:
        print(f"    {module} {offset}")

    missing = [section for section in SECTIONS if section not in report]
    if missing:
        print(f"  INCOMPLETE           missing {' '.join(missing)}", file=sys.stderr)
        return 1
    return 0


def locate(module: str, search: list[Path]) -> Path | None:
    """Find the binary a frame names.

    THE REPORT NO LONGER CARRIES A PATH, DELIBERATELY — it carries a basename, because the artefact
    is prepared to leave the machine and `diagnostics-profiling-and-crash` forbids an absolute build
    path in it. So the binary is looked for where the reader says it is: `--binaries`, then the
    working directory. That is the same trade the specification describes for symbols, which are
    archived by the build rather than shipped inside the artefact.
    """
    for directory in search:
        candidate = directory / module
        if candidate.is_file():
            return candidate
    return None


def archived_symbols(store: Path, build_id: str) -> Path | None:
    """The debug file `tools/build/symbols.py split` archived for this identifier."""
    candidate = store / ".build-id" / build_id[:2] / f"{build_id[2:]}.debug"
    return candidate if candidate.is_file() else None


def call_sites(report: str) -> dict[str, list[str]]:
    """Module -> the offsets to look up, in call order.

    Every frame but the faulting one records where execution would RETURN to, which is the
    instruction after the call and often the next source line, so those are looked up one byte back.
    """
    base = {module: int(value, 16) for module, value in modules_of(report).items()}
    fault = int(read_fields(report).get("pc", "0"), 16)
    by_module: dict[str, list[str]] = {}
    for module, offset in frames_of(report):
        if module == "<unknown>":
            continue
        at = int(offset, 16)
        if at != 0 and at + base.get(module, 0) != fault:
            at -= 1
        by_module.setdefault(module, []).append(hex(at))
    return by_module


def symbolicate(report: str, search: list[Path], store: Path | None = None) -> None:
    """Offsets into source lines, from the symbol archive or from a binary that has its own."""
    tool = shutil.which("addr2line")
    if not tool:
        print("\naddr2line is not installed; the offsets above symbolicate on a machine that has "
              "it, against the symbols the build archived.")
        return
    by_module = call_sites(report)
    ids = module_ids_of(report)
    print("\nsymbolication")
    if not by_module:
        print("  this report's frames carry no module, so there is nothing to resolve them "
              "against; see [modules].")
        return
    for module, offsets in by_module.items():
        binary = archived_symbols(store, ids[module]) if store and module in ids else None
        binary = binary or locate(module, search)
        if binary is None:
            searched = ", ".join(str(directory) for directory in search)
            print(f"  {module}: not found in {searched} — pass --symbols <archive> for the build "
                  f"that shipped, or --binaries <dir> where the build that produced this report is")
            continue
        completed = subprocess.run([tool, "-e", str(binary), "-f", "-C", "-p", *offsets],
                                   capture_output=True, text=True, check=False)
        for line in completed.stdout.strip().splitlines():
            print(f"  {line}")


def default_directory(environment: Mapping[str, str] = os.environ,
                      windows: bool = sys.platform == "win32") -> Path:
    """Where the engine writes reports when nobody tells it: `platform_default_crash_directory()`,
    in the same order. `diagnostics.crash` holds the two together by running both."""
    if environment.get("CY_CRASH_DIR"):
        return Path(environment["CY_CRASH_DIR"])
    places = ((("LOCALAPPDATA", "Cyberdyne/crashes"),) if windows else
              (("XDG_STATE_HOME", "cyberdyne/crashes"),
               ("HOME", ".local/state/cyberdyne/crashes")))
    for name, below in places:
        if environment.get(name):
            return Path(environment[name]) / below
    return Path(".")


def newest_report(directory: Path | None = None) -> Path | None:
    """The report the last crash wrote, in the engine's own crash directory unless told another."""
    directory = directory or default_directory()
    reports = sorted(directory.glob("crash-*.txt"), key=lambda item: item.stat().st_mtime)
    return reports[-1] if reports else None


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("report", type=Path, nargs="?",
                        help="the crash report; the newest in the crash directory when omitted")
    parser.add_argument("--directory", type=Path, help="where reports are, for the default choice")
    parser.add_argument("--symbolicate", action="store_true",
                        help="resolve offsets with addr2line where the binary is present")
    parser.add_argument("--binaries", type=Path, action="append", default=[],
                        help="a directory holding the build's binaries, for --symbolicate; "
                             "repeatable. The report names each module by basename only, because "
                             "it may not carry an absolute path from the build machine")
    parser.add_argument("--symbols", type=Path,
                        help="the symbol archive `tools/build/symbols.py split` wrote for a shipped "
                             "build; the report's module identifiers select the files. Implies "
                             "--symbolicate")
    args = parser.parse_args()

    path = args.report
    if path is None:
        path = newest_report(args.directory)
        if path is None:
            print(f"no crash reports in {args.directory or default_directory()}", file=sys.stderr)
            return 2
    if not path.exists():
        print(f"{path}: no such file", file=sys.stderr)
        return 2

    report = path.read_text(encoding="utf-8", errors="replace")
    if not report.startswith("cyberdyne-crash-report"):
        print(f"{path}: not a CyberdyneEngine crash report", file=sys.stderr)
        return 2
    status = print_report(path, report)
    if args.symbolicate or args.symbols:
        symbolicate(report, [*args.binaries, Path.cwd()], args.symbols)
    return status


if __name__ == "__main__":
    sys.exit(main())
