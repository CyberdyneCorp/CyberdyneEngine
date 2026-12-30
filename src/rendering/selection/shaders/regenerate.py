#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Recompile the selection mask and outline shaders and rewrite the two committed headers.

Run from anywhere; the paths are resolved from this file. `--slangc` is the compiler, normally the
one a Development build stages at <build>/Development/bin/slangc.

    python3 src/rendering/selection/shaders/regenerate.py --slangc build/dev/Development/bin/slangc

CHECKED IN RATHER THAN COMPILED BY THE BUILD, for the reason src/rendering/contact_shadows/shaders/
regenerate.py gives: `CY_SHADER_SLANG` is off in Profile and Shipping, and the pass must exist in a
build with no shader compiler at all. slangc runs from the repository root so the #line directives
in the MSL name repository-relative paths and the committed text is the same on every machine.

The mask imports cy.frame, so its Metal build defines CY_FRAME_METAL and
CY_MATERIAL_METAL_ARGUMENT_BUFFER as cy/frame.slang's header asks of every module that imports it.
The MSL's buffer structures are packed as the particle renderer's are (tools/shaders/msl_layout.py), and the
mask reads the view block from the slot of its set: see `view_slot`.
"""

import argparse
import pathlib
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[4] / "tools" / "shaders"))
from msl_layout import pack  # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SHADERS = pathlib.Path("src/rendering/shaders")
NAMESPACE = "cy::rendering::selection"
METAL_DEFINES = ["-D", "CY_FRAME_METAL=1", "-D", "CY_MATERIAL_METAL_ARGUMENT_BUFFER=1"]
# (source stem, entry point, stage, C++ name stem, Metal needs the frame's defines)
MODULES = (
    ("selection_mask", "cyOutlineMaskVertex", "vertex", "kOutlineMaskVertex", True),
    ("selection_mask", "cyOutlineMaskFragment", "fragment", "kOutlineMaskFragment", True),
    ("selection_outline", "cyOutlineVertex", "vertex", "kOutlineVertex", False),
    ("selection_outline", "cyOutlineComposite", "fragment", "kOutlineComposite", False),
)

PREAMBLE = """// SPDX-License-Identifier: MIT
#pragma once
// Compiled {kind} for the selection mask and outline composite. GENERATED — do not edit by hand.
//
// Produced by src/rendering/selection/shaders/regenerate.py from selection_mask.slang and
// selection_outline.slang. Checked in rather than compiled by the build because the pass must exist
// in a build with no shader compiler at all.

#include <cy/core/base/types.h>

namespace {namespace} {{

"""


def spirv_header(modules: list[tuple[str, pathlib.Path]]) -> str:
    body = [PREAMBLE.format(kind="SPIR-V", namespace=NAMESPACE)]
    for name, path in modules:
        data = path.read_bytes()
        if len(data) % 4 != 0:
            raise ValueError(f"{path}: not a whole number of 32-bit words")
        words = struct.unpack(f"<{len(data) // 4}I", data)
        body.append(f"/// {path.name}, {len(words)} words.\n")
        body.append(f"inline constexpr u32 {name}[] = {{\n")
        for start in range(0, len(words), 6):
            row = ", ".join(f"0x{word:08X}U" for word in words[start:start + 6])
            body.append(f"    {row},\n")
        body.append("};\n\n")
    body.append(f"}}  // namespace {NAMESPACE}\n")
    return "".join(body)


def view_slot(source: str, name: str) -> str:
    """The view block at `buffer(1)`, where the RHI binds set 1. Slang numbers what an entry point reads from 0,
    and the mask does not read set 0."""
    if name != "kOutlineMaskVertexMsl":
        return source
    compacted = "cyFrameView_1 [[buffer(0)]]"
    if source.count(compacted) != 1:
        raise ValueError(f"{name}: expected the view block at Slang's compacted slot")
    return source.replace(compacted, "cyFrameView_1 [[buffer(1)]]")


def msl_header(modules: list[tuple[str, pathlib.Path]]) -> str:
    body = [PREAMBLE.format(kind="MSL", namespace=NAMESPACE)]
    for name, path in modules:
        source = view_slot(pack(path.read_text(encoding="utf-8")), name)
        if ")cy_msl\"" in source:
            raise ValueError(f"{path}: source contains the raw-string delimiter")
        body.append(f"/// {path.name}, {len(source.encode('utf-8'))} bytes.\n")
        body.append(f'inline constexpr char {name}[] = R"cy_msl({source})cy_msl";\n\n')
    body.append(f"}}  // namespace {NAMESPACE}\n")
    return "".join(body)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--slangc", required=True)
    parser.add_argument("--clang-format", default="clang-format")
    args = parser.parse_args()
    source_dir = HERE.relative_to(ROOT)
    with tempfile.TemporaryDirectory() as scratch:
        out = pathlib.Path(scratch)
        spirv, msl = [], []
        for stem, entry, stage, name, frame in MODULES:
            source = str(source_dir / f"{stem}.slang")
            common = [args.slangc, source, "-I", str(SHADERS), "-entry", entry, "-stage", stage]
            subprocess.run(common + ["-target", "spirv", "-profile", "spirv_1_5", "-o",
                                     str(out / f"{entry}.spv")], cwd=ROOT, check=True)
            metal = common + (METAL_DEFINES if frame else [])
            subprocess.run(metal + ["-target", "metal", "-o", str(out / f"{entry}.metal")],
                           cwd=ROOT, check=True)
            spirv.append((f"{name}Spirv", out / f"{entry}.spv"))
            msl.append((f"{name}Msl", out / f"{entry}.metal"))
        spirv_path = HERE.parent / "src" / "selection_spirv.h"
        msl_path = HERE.parent / "src" / "selection_msl.h"
        spirv_path.write_text(spirv_header(spirv), encoding="utf-8")
        msl_path.write_text(msl_header(msl), encoding="utf-8")
        subprocess.run([args.clang_format, "-i", str(spirv_path), str(msl_path)], cwd=ROOT,
                       check=True)
        print(f"wrote {spirv_path.relative_to(ROOT)} and {msl_path.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
