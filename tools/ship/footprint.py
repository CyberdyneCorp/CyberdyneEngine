#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""No tool-time code is in a shipped executable. `cy_ships()` runs this after every link.

`thirdparty-dependencies`, "Runtime dependency footprint": Slang, SPIRV-Cross, texture encoders,
mesh processing, UV unwrapping, glTF and FBX parsers and Recast generation are tool-time only.
cmake/shipping.cmake refuses a TARGET that brings one; this reads the linked binary's symbols,
because a source file compiled into the game directly belongs to no such target.

    python3 tools/ship/footprint.py [--nm <nm>] <binary>

Read where `nm` can: ELF and Mach-O. Under MSVC the symbols are in the .pdb, and it says that it
read nothing rather than that it found nothing.
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

# Each names code by what defines it, and never by a word a game might use.
FORBIDDEN = [
    (re.compile(r"\b(slang|Slang)::|^_?sp(CreateSession|Compile)$|^_?slang_\w+$"), "Slang"),
    (re.compile(r"\bspirv_cross::|^_?spvc_\w+$"), "SPIRV-Cross"),
    (re.compile(r"\bglslang::|\bspvtools::"), "a GLSL or SPIR-V compiler"),
    (re.compile(r"\bcy::import::encode_(mip_chain|blocks?|bc\d)\b"), "the texture encoder"),
    (re.compile(r"\bcy::import::\w*(Gltf|Fbx)\w*|^_?(ufbx|cgltf)_\w+|\btinygltf::"),
     "a glTF or FBX parser"),
    (re.compile(r"\bxatlas::"), "xatlas's UV unwrapping"),
    (re.compile(r"\bcy::import::\w*Importer\b"),
     "an importer"),
    (re.compile(r"^_?rc[A-Z]\w+(\(|$)|\bbuild_tile_recast\b"), "Recast's navigation-mesh generator"),
]


def tool_time_code(names: list[str]) -> list[str]:
    """What is forbidden among demangled symbol names, one line for each kind."""
    problems = []
    for pattern, what in FORBIDDEN:
        found = [name for name in names if pattern.search(name)]
        if found:
            problems.append(f"{what}: {len(found)} symbol(s), e.g. {found[0]}")
    return problems


def defined_symbols(binary: Path, nm: str) -> list[str]:
    result = subprocess.run([nm, "-C", "--defined-only", str(binary)], capture_output=True,
                            text=True, errors="replace", check=False)
    if result.returncode != 0:
        raise SystemExit(f"footprint: {nm} cannot read {binary}: {result.stderr.strip()}")
    # "<address> <type> <name>", and a demangled name has spaces in it.
    return [fields[2] for line in result.stdout.splitlines()
            if len(fields := line.split(" ", 2)) == 3]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--nm", default="", help="the toolchain's nm (CMAKE_NM)")
    parser.add_argument("binary", type=Path)
    arguments = parser.parse_args()
    nm = arguments.nm if arguments.nm and "NOTFOUND" not in arguments.nm else shutil.which("nm")
    if sys.platform == "win32" or not nm:
        print(f"footprint: NOT READ on {sys.platform}: there is no nm for {arguments.binary.name}; "
              "the configure-time check of what it links still ran")
        return 0
    names = defined_symbols(arguments.binary, nm)
    if not names:
        # A stripped binary would otherwise pass by saying nothing.
        print(f"footprint: {arguments.binary} has no symbols to read", file=sys.stderr)
        return 1
    problems = tool_time_code(names)
    if problems:
        print(f"footprint: {arguments.binary.name} ships code only a tool may have:",
              file=sys.stderr)
        for problem in problems:
            print(f"  {problem}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
