#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""One file that holds a defect report: what was built, how, what it said, and how it died.

`developer-workflow-and-just`, "Diagnostics are one command away", asks for "a complete reproduction
bundle with one command — build identity, configuration, logs, trace, crash artefact, and where
applicable the captured viewport view state and replay", in the formats
`diagnostics-profiling-and-crash` defines. So the bundle converts nothing: it is a zip of the
engine's own artefacts, with a MANIFEST that names every part, its size and its SHA-256, or says why
the part is absent. A part is never silently missing.

    bundle.py                                    from the newest crash report
    bundle.py --crash <report> --trace <capture> --log <file> --replay <slice>
              --reproduction <artefact> --view-state <file> [--build-dir <dir>] [--out <zip>]
    bundle.py --verify <zip>                     every listed part is there and unchanged

A crash report alone is enough: it carries the log and trace tails. The configuration is this
checkout's, from the build tree of the same configuration as the crashed build, and is absent when
there is none. Two files with one name are both packed, the later one numbered. `--reproduction` takes the
artefact `cy::diag::write_reproduction()` wrote, and the replay slice and capture it names are packed
with it when they are beside it.

Run by `just diagnose-bundle`.
"""

from __future__ import annotations

import argparse
import hashlib
import re
import subprocess
import sys
import zipfile
from pathlib import Path, PurePosixPath

from crash_inspect import default_directory, newest_report, read_fields, section_of
from logs import read_logs
from trace_inspect import Capture

HEADING = "cyberdyne-diagnostic-bundle 1"
REQUIRED = ("identity", "configuration", "logs", "trace", "crash")
OPTIONAL = ("reproduction", "replay", "view-state")
CACHE_ENTRY = re.compile(r"^(CY_\w+|CMAKE_BUILD_TYPE|CMAKE_GENERATOR):\w+=(.*)$", re.MULTILINE)


class BundleError(Exception):
    """The bundle cannot be written or is not whole, with the reason."""


class Bundle:
    """The parts gathered so far: contents by archive name, and a manifest line for each part."""

    def __init__(self) -> None:
        self.contents: dict[str, bytes] = {}
        self.absent: dict[str, str] = {}
        self.parts: dict[str, list[str]] = {}

    def add(self, part: str, name: str, content: bytes) -> None:
        name = self._unused(name)
        self.contents[name] = content
        self.parts.setdefault(part, []).append(name)

    def _unused(self, name: str) -> str:
        """`name`, or `name` numbered when a part already has it. Case is ignored, because the
        bundle may be unpacked where the file system ignores it."""
        taken = {existing.casefold() for existing in self.contents}
        path = PurePosixPath(name)
        number = 2
        while name.casefold() in taken:
            name = str(path.with_name(f"{path.stem}-{number}{path.suffix}"))
            number += 1
        return name

    def add_file(self, part: str, path: Path) -> None:
        if not path.is_file():
            raise BundleError(f"{part}: {path} does not exist")
        self.add(part, f"{part}/{path.name}", path.read_bytes())

    def without(self, part: str, reason: str) -> None:
        self.absent[part] = reason

    def manifest(self) -> str:
        lines = [HEADING, ""]
        for part in (*REQUIRED, *OPTIONAL):
            for name in self.parts.get(part, []):
                content = self.contents[name]
                lines.append(f"{part}: {name} {len(content)} {hashlib.sha256(content).hexdigest()}")
            if part not in self.parts:
                lines.append(f"{part}: absent, {self.absent.get(part, 'nobody supplied one')}")
        return "\n".join(lines) + "\n"


# --- The parts ------------------------------------------------------------------------------------


def _git(root: Path, *arguments: str) -> str:
    finished = subprocess.run(["git", *arguments], cwd=root, capture_output=True, text=True,
                              check=False)
    return finished.stdout.strip() if finished.returncode == 0 else ""


def identity(root: Path, report: str, capture: Capture | None) -> bytes:
    """What was built: the artefacts' own identity first, then this checkout's, named as such.

    The two may differ, and saying both is the point: a report from a player is not from this tree.
    """
    lines = [f"{key}: {value}" for key, value in read_fields(report).items()
             if key in ("engine_version", "build_configuration", "build_identity", "os")]
    if capture is not None:
        lines += [f"capture.{key}: {value}" for key, value in sorted(capture.identity.items())]
    commit = _git(root, "rev-parse", "HEAD")
    if commit:
        changed = len(_git(root, "status", "--porcelain").splitlines())
        lines += [f"checkout.commit: {commit}", f"checkout.modified_files: {changed}"]
    return ("\n".join(lines) + "\n").encode()


def _options(build_dir: Path) -> dict[str, str]:
    """The CY_* options and the build type out of a build tree's cache; empty when there is none."""
    cache = build_dir / "CMakeCache.txt"
    if not cache.is_file():
        return {}
    return dict(CACHE_ENTRY.findall(cache.read_text(encoding="utf-8", errors="replace")))


def configuration(build_dir: Path, built_as: str) -> tuple[bytes, str]:
    """This checkout's options for the crashed build's configuration, or why there are none.

    The report names its configuration (`built_as`) and not its options, so they come from a build
    tree here: the given one when it is of that configuration, else one beside it that is. Another
    configuration's options are never packed, because they would be read as the crashed build's. Each
    line is marked `checkout.` as identity.txt marks this checkout's facts.
    """
    if not built_as:
        return b"", "the artefact does not name the configuration it was built in"
    beside = sorted(path.parent for path in build_dir.parent.glob("*/CMakeCache.txt"))
    for tree in (build_dir, *beside):
        entries = _options(tree)
        if entries.get("CMAKE_BUILD_TYPE") != built_as:
            continue
        # A cache holds this machine's paths, and a report carries none.
        kept = {key: value for key, value in entries.items()
                if not re.search(r"^(?:/|[A-Za-z]:[\\/])", value)}
        lines = [f"checkout.{key}={value}\n" for key, value in sorted(kept.items())]
        return "".join(lines).encode(), ""
    return b"", (f"the artefact is from a {built_as} build and this checkout has no {built_as} "
                 "build tree")


def _add_logs(bundle: Bundle, arguments: argparse.Namespace, report: str) -> None:
    sources = [path for path in (arguments.trace, arguments.crash) if path is not None]
    lines = [line for source in sources for _, line in read_logs(source)]
    if lines:
        bundle.add("logs", "logs/session.log", ("\n".join(lines) + "\n").encode())
    elif not arguments.log:
        bundle.without("logs", "the report's log tail is empty" if report
                       else "the capture holds no log line")
    for path in arguments.log:
        bundle.add_file("logs", path)


def _add_trace(bundle: Bundle, trace: Path | None, report: str) -> None:
    if trace is not None:
        bundle.add_file("trace", trace)
        return
    tail = section_of(report, "[trace]")
    if len(tail.splitlines()) > 1:
        bundle.add("trace", "trace/tail.txt", (tail + "\n").encode())
    else:
        bundle.without("trace", "no capture was given and the report's trace tail is empty")


def _add_reproduction(bundle: Bundle, arguments: argparse.Namespace) -> None:
    path = arguments.reproduction
    replay = arguments.replay
    if path is not None:
        bundle.add_file("reproduction", path)
        text = path.read_text(encoding="utf-8", errors="replace")
        if not text.startswith("cyberdyne-reproduction"):
            raise BundleError(f"reproduction: {path} is not a reproduction artefact")
        named = Path(read_fields(text).get("replay_log", "")).name
        beside = path.parent / named
        if replay is None and named and beside.is_file():
            replay = beside
        elif replay is None:
            bundle.without("replay", f"the reproduction names {named or 'none'}, which is not "
                                     "beside it; pass --replay")
    if replay is not None:
        bundle.add_file("replay", replay)


def _settle_inputs(arguments: argparse.Namespace) -> None:
    """The newest crash report when nothing was named, and a refusal when there is none."""
    if arguments.crash is None and arguments.trace is None:
        arguments.crash = newest_report()
    if arguments.crash is None and arguments.trace is None:
        raise BundleError(f"there is no crash report in {default_directory()}, and no --crash or "
                          "--trace was given; a bundle needs something the engine wrote")
    for path in (arguments.crash, arguments.trace):
        if path is not None and not path.is_file():
            raise BundleError(f"{path} does not exist")


def gather(arguments: argparse.Namespace, root: Path) -> Bundle:
    _settle_inputs(arguments)
    report = (arguments.crash.read_text(encoding="utf-8", errors="replace")
              if arguments.crash else "")
    capture = Capture(arguments.trace) if arguments.trace else None
    if capture is not None:
        capture.read_index()
        capture.read_metadata()

    bundle = Bundle()
    bundle.add("identity", "identity.txt", identity(root, report, capture))
    built_as = read_fields(report).get("build_configuration", "")
    if not built_as and capture is not None:
        built_as = capture.identity.get("build_configuration", "")
    options, reason = configuration(arguments.build_dir, built_as)
    if options:
        bundle.add("configuration", "configuration.txt", options)
    else:
        bundle.without("configuration", reason)
    _add_logs(bundle, arguments, report)
    _add_trace(bundle, arguments.trace, report)
    if arguments.crash:
        bundle.add_file("crash", arguments.crash)
    else:
        bundle.without("crash", "the defect was not a crash")
    _add_reproduction(bundle, arguments)
    if arguments.view_state:
        bundle.add_file("view-state", arguments.view_state)
    return bundle


# --- The archive ----------------------------------------------------------------------------------


def write(bundle: Bundle, out: Path) -> None:
    out.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as archive:
        archive.writestr("MANIFEST.txt", bundle.manifest())
        for name, content in bundle.contents.items():
            archive.writestr(name, content)


def verify(path: Path) -> list[str]:
    """What is wrong with a bundle: a part unlisted, missing or changed. Empty when it is whole."""
    with zipfile.ZipFile(path) as archive:
        names = set(archive.namelist())
        if "MANIFEST.txt" not in names:
            return ["it has no MANIFEST.txt"]
        lines = archive.read("MANIFEST.txt").decode("utf-8").splitlines()
        if not lines or lines[0] != HEADING:
            return ["its manifest is not one this tool writes"]
        listed = [line.partition(": ") for line in lines[2:]]
        problems = [f"the manifest does not mention {part}" for part in (*REQUIRED, *OPTIONAL)
                    if part not in {entry[0] for entry in listed}]
        packed = [rest.rsplit(" ", 2)[0] for _, _, rest in listed
                  if not rest.startswith("absent, ")]
        problems += [f"{name} is listed more than once, so a file is missing"
                     for name in sorted(set(packed)) if packed.count(name) > 1]
        for part, _, rest in listed:
            if rest.startswith("absent, "):
                continue
            name, _, digest = rest.rsplit(" ", 2)
            if name not in names:
                problems.append(f"{part}: {name} is listed and missing")
            elif hashlib.sha256(archive.read(name)).hexdigest() != digest:
                problems.append(f"{part}: {name} is not the file that was packed")
        return problems


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--crash", type=Path, help="a crash report; the newest one when omitted")
    parser.add_argument("--trace", type=Path, help="a .cytrace capture of the session")
    parser.add_argument("--log", type=Path, action="append", default=[], help="another log file")
    parser.add_argument("--replay", type=Path, help="the session's recorded command log")
    parser.add_argument("--reproduction", type=Path, help="the engine's reproduction artefact")
    parser.add_argument("--view-state", type=Path, help="the viewport view state, as captured")
    parser.add_argument("--build-dir", type=Path, default=Path("build/dev"))
    parser.add_argument("--out", type=Path, default=Path("diagnostic-bundle.zip"))
    parser.add_argument("--verify", type=Path, metavar="BUNDLE")
    arguments = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    if arguments.verify:
        problems = verify(arguments.verify)
        for found in problems:
            print(f"{arguments.verify}: {found}", file=sys.stderr)
        print(f"{arguments.verify}: {'INCOMPLETE' if problems else 'every listed part is present'}")
        return 1 if problems else 0
    try:
        bundle = gather(arguments, root)
        write(bundle, arguments.out)
    except (BundleError, ValueError) as error:
        print(f"diagnostic bundle: {error}", file=sys.stderr)
        return 2
    print(bundle.manifest(), end="")
    print(f"\nwrote {arguments.out}. It holds a player's or a developer's session: read it before "
          "you send it.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
