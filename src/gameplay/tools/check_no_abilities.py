#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""A game that does not enable abilities carries no ability code: read it out of the binary.

`gameplay-framework` — "Scope and extension", scenario "A game without abilities pays nothing":

    WHEN a project does not use the ability module
    THEN no ability code or data SHALL be present in its build

`gameplay-abilities-and-effects` is a separate target (`cy_gameplay_abilities`) that `cy_gameplay`
does not link, and that is the mechanism. This is the observation: two executables built from one
source, `cy_gameplay_only_probe` (gameplay alone) and `cy_gameplay_abilities_probe` (gameplay plus
abilities), and their symbol tables read.

  --without   must hold NO symbol in `cy::gameplay::abilities`
  --with      must hold at least one — the control. Without it, a binary the reader cannot see into
              (stripped, a format it misreads, a tool that printed nothing) would pass as "no ability
              code", and the check would be measuring the reader.

How symbols are read: `nm -C` (or `llvm-nm -C`) for ELF and Mach-O; for a Windows PE, the linker map
MSVC writes beside the executable (`/MAP`, set on both probes), where the namespace appears in the
decorated form `@abilities@gameplay@cy@@`.
"""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

DEMANGLED = "cy::gameplay::abilities::"
DECORATED = "@abilities@gameplay@cy@@"


class ReadError(Exception):
    pass


def _is_pe(path: Path) -> bool:
    with path.open("rb") as handle:
        return handle.read(2) == b"MZ"


def _nm_lines(path: Path) -> list[str]:
    for tool in ("nm", "llvm-nm"):
        found = shutil.which(tool)
        if found is None:
            continue
        result = subprocess.run([found, "-C", str(path)], capture_output=True, text=True,
                                check=False)
        if result.returncode == 0:
            return result.stdout.splitlines()
    raise ReadError(f"no nm or llvm-nm could read {path}")


def _map_lines(path: Path) -> list[str]:
    mapped = path.with_suffix(".map")
    if not mapped.is_file():
        raise ReadError(f"{path} is a PE image and no linker map is beside it at {mapped}")
    return mapped.read_text(encoding="utf-8", errors="replace").splitlines()


def ability_symbols(path: Path) -> list[str]:
    if not path.is_file():
        raise ReadError(f"no executable at {path}")
    lines = _map_lines(path) if _is_pe(path) else _nm_lines(path)
    if not lines:
        raise ReadError(f"{path} lists no symbols at all; it cannot be judged")
    return [line.strip() for line in lines if DEMANGLED in line or DECORATED in line]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--without", type=Path, required=True,
                        help="an executable that links gameplay and not abilities")
    parser.add_argument("--with", dest="with_", type=Path, required=True,
                        help="the same program with the ability module linked")
    args = parser.parse_args(argv)
    try:
        leaked = ability_symbols(args.without)
        control = ability_symbols(args.with_)
    except ReadError as error:
        print(f"check_no_abilities: {error}", file=sys.stderr)
        return 2
    if not control:
        print(f"check_no_abilities: the control {args.with_} shows no ability symbol, so this "
              "reader cannot see one; the gameplay-only answer would mean nothing", file=sys.stderr)
        return 2
    if leaked:
        print(f"{args.without} links ability code it never asked for "
              f"({len(leaked)} symbol(s)):", file=sys.stderr)
        for line in leaked[:20]:
            print(f"  {line}", file=sys.stderr)
        return 1
    print(f"gameplay alone: 0 ability symbols; with abilities: {len(control)} — a game without "
          "abilities pays nothing")
    return 0


if __name__ == "__main__":
    sys.exit(main())
