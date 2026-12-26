#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""One digest of everything in the tree that decides what a scene material's graph compiles to.

A packaged world's material graphs are compiled when it is packaged, by a `cy_world_cook` that may
belong to another build than the game's. The digest is built into both, and into the shaders stored,
so that a cook older than the game, or shaders older than the game that reads them, can be told apart.

It covers whole files, so a changed comment counts as a change: a rebuild too many, and never one too
few. What it leaves out is listed in tools/shaders/README.md.

    python3 tools/shaders/source_digest.py                          the digest
    python3 tools/shaders/source_digest.py --header <h> --depfile <d>   as the build writes it
"""

from __future__ import annotations

import argparse
import hashlib
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = Path("deps/manifest.toml")
#: The engine's shader modules, and the C++ that turns a graph into Slang and Slang into SPIR-V.
SOURCES = (
    "src/rendering/shaders/**/*.slang",
    "src/graph/include/**/*.h",
    "src/graph/src/*",
    "src/graph/material/include/**/*.h",
    "src/graph/material/src/*",
    "src/rendering/material/include/**/*.h",
    "src/rendering/material/src/*",
    "src/backends/shader/include/**/*.h",
    "src/backends/shader/src/*",
    "src/backends/shader/slang/**/*.h",
    "src/backends/shader/slang/**/*.cpp",
    "samples/05b-editor-window/runtime/graph_surface.*",
    "samples/05b-editor-window/runtime/material_runtime.*",
    "samples/05b-editor-window/runtime/scene_materials.h",
    "samples/05b-editor-window/runtime/scene_program.cpp",
    "samples/05b-editor-window/runtime/stored_program.*",
)


def sources(root: Path) -> list[Path]:
    """The files read, sorted. A pattern that finds none has gone stale, and is refused."""
    found: set[Path] = set()
    for pattern in SOURCES:
        files = {path for path in root.glob(pattern) if path.is_file()}
        if not files:
            raise SystemExit(f"source_digest: nothing matches {pattern}; was it moved?")
        found |= files
    return sorted(found)


def compiler_pin(root: Path) -> str:
    """The version of Slang the build uses, as deps/manifest.toml pins it."""
    pin = re.search(r'^name = "slang"\nversion = "[^"]+"\ntag = "[^"]+"\ncommit = "[^"]+"$',
                    (root / MANIFEST).read_text(encoding="utf-8"), re.MULTILINE)
    if pin is None:
        raise SystemExit(f"source_digest: {MANIFEST} does not pin slang as expected")
    return pin.group(0)


def digest(root: Path = ROOT) -> str:
    whole = hashlib.sha256(compiler_pin(root).encode())
    for path in sources(root):
        name = path.relative_to(root).as_posix().encode()
        content = path.read_bytes()
        whole.update(b"%d %s %d " % (len(name), name, len(content)))
        whole.update(content)
    return whole.hexdigest()


def header(value: str) -> str:
    return ("// SPDX-License-Identifier: MIT\n"
            "// Written by tools/shaders/source_digest.py when the build runs.\n#pragma once\n\n"
            "namespace cy::sample::editor_window {\n\n"
            f'inline constexpr char kSceneShaderSources[] =\n    "{value}";\n\n'
            "}  // namespace cy::sample::editor_window\n")


def depfile(target: Path, root: Path) -> str:
    """The files read, and their directories, which change when a file is added or removed."""
    files = sources(root)
    read = [root / MANIFEST, *files, *sorted({path.parent for path in files})]
    names = " \\\n  ".join(str(path).replace(" ", "\\ ") for path in read)
    return f"{str(target).replace(' ', chr(92) + ' ')}: \\\n  {names}\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--header", type=Path)
    parser.add_argument("--depfile", type=Path)
    arguments = parser.parse_args(argv)
    value = digest()
    if arguments.header is None:
        print(value)
        return 0
    arguments.header.parent.mkdir(parents=True, exist_ok=True)
    arguments.header.write_text(header(value), encoding="utf-8")
    if arguments.depfile is not None:
        arguments.depfile.write_text(depfile(arguments.header, ROOT), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
