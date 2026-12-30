#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The lights, cluster elements and fog words a Metal shader reads are laid out as the CPU writes them.

`GpuLight` keeps each float3 in 12 bytes beside a scalar. Metal's float3 takes 16, so a generated
`Light` that is not packed reads its range, kind and intensity from the wrong offsets, and its lights
go dark. Only a Metal device shows that, and this needs none: it lays out the committed text. The
fog's block, and the grid of indirect light after it, are `Vec4`s to the CPU.

    python3 tools/shaders/tests/test_msl_light_layout.py
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
#: Size and alignment in Metal's storage layout.
TYPES = {"float": (4, 4), "uint": (4, 4), "float2": (8, 8), "uint2": (8, 8), "float3": (16, 16),
         "packed_float3": (12, 4)}
#: `GpuLight`, rendering/lighting/lights.h: the offset of every field, then the stride.
EXPECTED = ([0, 12, 16, 28, 32, 44, 48, 56, 60], 64)
#: `GpuClusterElement`, rendering/lights_gpu/light_assignment.h.
EXPECTED_ELEMENT = ([0, 12, 16, 28, 32, 36, 40], 48)
LIGHT = re.compile(r"struct Light_\d+\s*\{(.*?)\};", re.DOTALL)
FOG_WORDS = re.compile(r"^\s*(\w+) device\* words_\d+;", re.MULTILINE)
ELEMENT = re.compile(r"struct CyClusterElement_\d+\s*\{(.*?)\};", re.DOTALL)


def layout(body: str) -> tuple[list[int], int]:
    offsets, at, widest = [], 0, 1
    for kind in re.findall(r"^\s*(\w+)\s+\w+;", body, re.MULTILINE):
        size, alignment = TYPES[kind]
        at = (at + alignment - 1) // alignment * alignment
        offsets.append(at)
        at += size
        widest = max(widest, alignment)
    return offsets, (at + widest - 1) // widest * widest


def main() -> int:
    failures, seen = [], 0
    unpacked = "float3 a;\nfloat b;\nfloat3 c;\nfloat d;\nfloat3 e;\nuint f;\nfloat2 g;\nuint h;\nuint i;"
    if layout(unpacked) == EXPECTED or layout(unpacked.replace("float3", "packed_float3")) != EXPECTED:
        failures.append("the check cannot tell a packed light from an unpacked one")
    for path in sorted(ROOT.glob("src/**/*_msl.h")):
        name = path.relative_to(ROOT).as_posix()
        lights = LIGHT.findall(path.read_text(encoding="utf-8"))
        if not lights:
            continue
        seen += 1
        if not all(layout(body) == EXPECTED for body in lights):
            failures.append(f"{name}: a light's fields are not where the CPU writes them; its "
                            "embed_msl.py must emit packed_float3")
    assignment = ROOT / "src/rendering/lights_gpu/src/lights_gpu_msl.h"
    elements = ELEMENT.findall(assignment.read_text(encoding="utf-8"))
    if not elements or any(layout(body) != EXPECTED_ELEMENT for body in elements):
        failures.append(f"{assignment.name}: a cluster element's fields are not where the CPU writes them")
    marches = FOG_WORDS.findall((ROOT / "src/rendering/fog/src/fog_msl.h").read_text(encoding="utf-8"))
    if len(marches) < 4 or set(marches) != {"float4"}:
        failures.append(f"fog_msl.h: the fog's words are {marches}, and the CPU writes four floats each")
    if seen < 6:
        failures.append(f"only {seen} headers with lights were found")
    for failure in failures:
        print(f"FAIL {failure}")
    print(f"msl light layout: {seen} headers with lights, {len(failures)} failures")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
