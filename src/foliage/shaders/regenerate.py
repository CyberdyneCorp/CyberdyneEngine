#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Recompile the grass shaders and rewrite src/grass_spirv.h.

    python3 src/foliage/shaders/regenerate.py --slangc build/dev/Development/bin/slangc

compiles each entry point below to SPIR-V 1.5 from the repository root, against the engine's
standard library, then formats the header. The grass renderer runs on Vulkan only, so there is no
MSL header, but each entry point is compiled for Metal here all the same: a change that Metal
refuses fails this script. tools/shaders/embedded_headers.toml's `foliage_grass` group runs it, and
`just quality-shader-headers` fails when the header is not what it produces.
"""

import argparse
import pathlib
import struct
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
HEADER = HERE.parent / "src" / "grass_spirv.h"
INCLUDES = ["-I", "src/rendering/shaders", "-I", "src/foliage/shaders"]
METAL_DEFINES = ["-D", "CY_FRAME_METAL=1", "-D", "CY_MATERIAL_METAL_ARGUMENT_BUFFER=1"]
# (source, entry point, stage, array)
ENTRIES = (
    ("grass_expand.slang", "cyGrassExpand", "compute", "kGrassExpandSpirv"),
    ("grass_blade.slang", "cyGrassVertex", "vertex", "kGrassVertexSpirv"),
    ("grass_blade.slang", "cyGrassDepthFragment", "fragment", "kGrassDepthFragmentSpirv"),
    ("grass_blade.slang", "cyGrassForwardFragment", "fragment", "kGrassForwardFragmentSpirv"),
)
OP_DECORATE, BUILT_IN, POSITION, INVARIANT = 71, 11, 0, 18
PREAMBLE = """#pragma once
// SPDX-License-Identifier: MIT
// Compiled SPIR-V for the grass renderer. GENERATED — do not edit by hand.
//
// Written by src/foliage/shaders/regenerate.py from the .slang files beside it.

#include <cy/core/base/types.h>

namespace cy::foliage::detail {

"""


def hold_position(module: bytes) -> bytes:
    """`module` with its vertex position decorated Invariant.

    The prepass and the opaque pass draw one vertex shader in two pipelines, and the opaque pass
    keeps a fragment whose depth EQUALS the prepass's. A driver optimises each pipeline for what its
    fragment shader reads, so without the decoration the two may round one blade differently, and
    the blade is then in the depth and not in the picture: a black hole its own shape. Slang 2026.9
    has no spelling for it and emits nothing for `precise`.
    """
    words = list(struct.unpack(f"<{len(module) // 4}I", module))
    at = 5
    while at < len(words):
        count, opcode = words[at] >> 16, words[at] & 0xFFFF
        if opcode == OP_DECORATE and words[at + 2:at + count] == [BUILT_IN, POSITION]:
            words[at + count:at + count] = [3 << 16 | OP_DECORATE, words[at + 1], INVARIANT]
            return struct.pack(f"<{len(words)}I", *words)
        at += count
    raise ValueError("the vertex shader writes no position")


def compile_entry(slangc: str, out: pathlib.Path, source: str, entry: str, stage: str) -> bytes:
    path = str(HERE.relative_to(ROOT) / source)
    common = [slangc, path, *INCLUDES, "-entry", entry, "-stage", stage]
    module = out / f"{entry}.spv"
    subprocess.run([*common, "-target", "spirv", "-profile", "spirv_1_5", "-o", str(module)],
                   cwd=ROOT, check=True)
    subprocess.run([*common, *METAL_DEFINES, "-target", "metal", "-o",
                    str(out / f"{entry}.metal")], cwd=ROOT, check=True)
    data = module.read_bytes()
    return hold_position(data) if stage == "vertex" else data


def array(name: str, entry: str, data: bytes) -> str:
    words = struct.unpack(f"<{len(data) // 4}I", data)
    lines = [f"/// {entry}, {len(words)} words.\n", f"inline constexpr u32 {name}[] = {{\n"]
    for start in range(0, len(words), 6):
        lines.append("    " + ", ".join(f"0x{word:08X}U" for word in words[start:start + 6]) + ",\n")
    lines.append("};\n\n")
    return "".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--slangc", required=True)
    parser.add_argument("--clang-format", default="clang-format")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as scratch:
        body = [array(name, entry, compile_entry(args.slangc, pathlib.Path(scratch), source, entry,
                                                 stage))
                for source, entry, stage, name in ENTRIES]
    HEADER.write_text(PREAMBLE + "".join(body) + "}  // namespace cy::foliage::detail\n",
                      encoding="utf-8")
    subprocess.run([args.clang_format, "-i", str(HEADER)], cwd=ROOT, check=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
