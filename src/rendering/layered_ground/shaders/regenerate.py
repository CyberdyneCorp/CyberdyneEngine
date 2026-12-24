#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Recompile layered_ground.slang and rewrite src/layered_ground_spirv.h.

    python3 src/rendering/layered_ground/shaders/regenerate.py \\
        --slangc build/dev/Development/bin/slangc

The ground is drawn on Vulkan only, so there is no MSL header, but the fragments are compiled for Metal
here all the same: a change that Metal refuses fails this script.
tools/shaders/embedded_headers.toml's `layered_ground` group runs it, and
`just quality-shader-headers` fails when the header is not what it produces.
"""

import argparse
import pathlib
import struct
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SOURCE = "layered_ground.slang"
ENTRIES = {
    "cyLayeredGroundFragment": "kLayeredGroundFragmentSpirv",
    "cyStandingMeshFragment": "kStandingMeshFragmentSpirv",
}
SHADERS = "src/rendering/shaders"
METAL_DEFINES = ["-D", "CY_FRAME_METAL=1", "-D", "CY_MATERIAL_METAL_ARGUMENT_BUFFER=1"]
PREAMBLE = f"""#pragma once
// SPDX-License-Identifier: MIT
// Compiled SPIR-V for {SOURCE}. GENERATED — do not edit by hand.
//
// Written by src/rendering/layered_ground/shaders/regenerate.py.

#include <cy/core/base/types.h>

namespace cy::rendering::layered {{

"""


def array(module: pathlib.Path) -> str:
    data = module.read_bytes()
    words = struct.unpack(f"<{len(data) // 4}I", data)
    rows = [", ".join(f"0x{word:08X}U" for word in words[start:start + 6])
            for start in range(0, len(words), 6)]
    return (f"/// {module.name}, {len(words)} words.\n"
            + f"inline constexpr u32 {ENTRIES[module.stem]}[] = {{\n    "
            + ",\n    ".join(rows) + ",\n};\n\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--slangc", required=True)
    parser.add_argument("--clang-format", default="clang-format")
    args = parser.parse_args()
    target = HERE.parent / "src" / "layered_ground_spirv.h"
    with tempfile.TemporaryDirectory() as scratch:
        out = pathlib.Path(scratch)
        arrays = []
        for entry in ENTRIES:
            common = [args.slangc, str(HERE.relative_to(ROOT) / SOURCE), "-I", SHADERS,
                      "-entry", entry, "-stage", "fragment"]
            module = out / f"{entry}.spv"
            subprocess.run(common + ["-target", "spirv", "-profile", "spirv_1_5", "-o", str(module)],
                           cwd=ROOT, check=True)
            subprocess.run(common + METAL_DEFINES + ["-target", "metal", "-o",
                                                     str(out / f"{entry}.metal")], cwd=ROOT, check=True)
            arrays.append(array(module))
        target.write_text(PREAMBLE + "".join(arrays) + "}  // namespace cy::rendering::layered\n",
                          encoding="utf-8")
    subprocess.run([args.clang_format, "-i", str(target)], cwd=ROOT, check=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
