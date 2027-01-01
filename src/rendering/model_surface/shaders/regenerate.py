#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Recompile the model surface's shaders and rewrite the committed header.

Run from anywhere; the paths are resolved from this file. `--slangc` is the compiler, normally the
one a Development build stages at <build>/Development/bin/slangc.

    python3 src/rendering/model_surface/shaders/regenerate.py \\
        --slangc build/dev/Development/bin/slangc

CHECKED IN RATHER THAN COMPILED BY THE BUILD, for the reason src/rendering/selection/shaders/
regenerate.py gives. slangc runs from the repository root, so the output is the same on every
machine.

EVERY ENTRY POINT IS COMPILED FOR METAL TOO, and the result thrown away: the source stays portable,
and no MSL is committed that no machine has drawn with.
"""

import argparse
import pathlib
import struct
import subprocess
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SOURCE = "src/rendering/model_surface/shaders/model_surface.slang"
HEADER = ROOT / "src/rendering/model_surface/src/model_surface_spirv.h"
METAL_DEFINES = ["-D", "CY_FRAME_METAL=1", "-D", "CY_MATERIAL_METAL_ARGUMENT_BUFFER=1"]
MODULES = (
    ("cyModelDepthVertex", "vertex"),
    ("cyModelShadowVertex", "vertex"),
    ("cyModelForwardVertex", "vertex"),
    ("cyModelSkinnedDepthVertex", "vertex"),
    ("cyModelSkinnedForwardVertex", "vertex"),
    ("cyModelDepthFragment", "fragment"),
    ("cyModelShadowFragment", "fragment"),
    ("cyModelForwardFragment", "fragment"),
    ("cyModelSeeThroughFragment", "fragment"),
    ("cyModelTintFragment", "fragment"),
)

PREAMBLE = """// SPDX-License-Identifier: MIT
#pragma once
// Compiled SPIR-V for imported models in the frame's passes. GENERATED — do not edit by hand.
//
// Produced by src/rendering/model_surface/shaders/regenerate.py from model_surface.slang.

#include <cy/core/base/types.h>

namespace cy::rendering::model {

"""


def array(entry: str, path: pathlib.Path) -> str:
    data = path.read_bytes()
    words = struct.unpack(f"<{len(data) // 4}I", data)
    rows = [f"/// {entry}, {len(words)} words.\n",
            f"inline constexpr u32 k{entry.removeprefix('cy')}Spirv[] = {{\n"]
    for start in range(0, len(words), 6):
        rows.append("    " + ", ".join(f"0x{word:08X}U" for word in words[start:start + 6]) + ",\n")
    rows.append("};\n\n")
    return "".join(rows)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--slangc", required=True)
    parser.add_argument("--clang-format", default="clang-format")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as scratch:
        out = pathlib.Path(scratch)
        body = [PREAMBLE]
        for entry, stage in MODULES:
            common = [args.slangc, SOURCE, "-I", "src/rendering/shaders", "-entry", entry, "-stage",
                      stage]
            spirv = out / f"{entry}.spv"
            subprocess.run([*common, "-target", "spirv", "-profile", "spirv_1_5", "-o", str(spirv)],
                           cwd=ROOT, check=True)
            subprocess.run([*common, *METAL_DEFINES, "-target", "metal", "-o",
                            str(out / f"{entry}.metal")], cwd=ROOT, check=True)
            body.append(array(entry, spirv))
        body.append("}  // namespace cy::rendering::model\n")
    HEADER.write_text("".join(body), encoding="utf-8")
    subprocess.run([args.clang_format, "-i", str(HEADER)], cwd=ROOT, check=True)
    print(f"wrote {HEADER.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
