#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The log lines in a capture or a crash report, in time order.

`diagnostics-profiling-and-crash` puts logs on the trace's own timeline, so there is no separate log
file to collect: a capture holds the session's lines, and a crash report holds the last of them.

Run by `just diagnose-logs`. `bundle.py` uses it for the bundle's log.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

from crash_inspect import section_of
from trace_inspect import (
    KIND_NAMES,
    LOG_LEVELS,
    Capture,
    enum_name,
    format_field,
    location_or,
    name_or,
)

LOG = KIND_NAMES.index("log")


def _from_capture(path: Path) -> list[tuple[str, str]]:
    capture = Capture(path)
    capture.read_index()
    capture.read_metadata()
    capture.read_events()
    origin = capture.records[0].timestamp if capture.records else 0
    lines = []
    for record in capture.records:
        if record.kind != LOG:
            continue
        level = enum_name(LOG_LEVELS, record.a)
        fields = " ".join(format_field(capture, entry) for entry in record.fields)
        lines.append((level, f"{(record.timestamp - origin) / 1e6:12.3f}ms {level:<7} "
                             f"{name_or(capture.categories, record.category, '-')} "
                             f"{name_or(capture.names, record.name)} "
                             f"at {location_or(capture, record.b)} {fields}".rstrip()))
    return lines


def _from_report(text: str) -> list[tuple[str, str]]:
    lines = [line.strip() for line in section_of(text, "[log]").splitlines()[1:]]
    return [(line.split()[1] if len(line.split()) > 1 else "", line) for line in lines]


def read_logs(path: Path) -> list[tuple[str, str]]:
    """(level, line) for every log line in the artefact. Raises ValueError for any other file."""
    with path.open("rb") as stream:
        head = stream.read(22)
    if head == b"cyberdyne-crash-report":
        return _from_report(path.read_text(encoding="utf-8", errors="replace"))
    return _from_capture(path)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("artefact", type=Path, help="a .cytrace capture or a crash report")
    parser.add_argument("--level", choices=LOG_LEVELS[:6], default="trace",
                        help="the least severe level to print")
    arguments = parser.parse_args()
    if not arguments.artefact.is_file():
        print(f"{arguments.artefact}: no such file", file=sys.stderr)
        return 2
    try:
        lines = read_logs(arguments.artefact)
    except ValueError as error:
        print(error, file=sys.stderr)
        return 2
    floor = LOG_LEVELS.index(arguments.level)
    shown = [line for level, line in lines
             if level not in LOG_LEVELS or LOG_LEVELS.index(level) >= floor]
    for line in shown:
        print(line)
    print(f"{len(shown)} log line(s) of {len(lines)}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
