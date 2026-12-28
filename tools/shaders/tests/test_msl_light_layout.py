#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The lights a Metal shader reads are laid out as the CPU writes them.

`GpuLight` keeps each float3 in 12 bytes beside a scalar. Metal's float3 takes 16, so a generated
`Light` that is not packed reads its range, kind and intensity from the wrong offsets, and its lights
go dark. Only a Metal device shows that, and this needs none: it lays out the committed text.

    python3 tools/shaders/tests/test_msl_light_layout.py
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
#: Size and alignment in Metal's storage layout.
TYPES = {"float": (4, 4), "uint": (4, 4), "float2": (8, 8), "float3": (16, 16),
         "packed_float3": (12, 4)}
#: `GpuLight`, rendering/lighting/lights.h: the offset of every field, then the stride.
EXPECTED = ([0, 12, 16, 28, 32, 44, 48, 56, 60], 64)
#: Unpacked when this check was written. A header leaves this list when it is fixed, and has to.
UNPACKED = {
    "src/rendering/lights_gpu/src/lights_gpu_msl.h",
    "src/rendering/particles/shaders/particle_msl.h",
    "src/rendering/particles/shaders/strip_msl.h",
    "src/rendering/selection/src/selection_msl.h",
}
LIGHT = re.compile(r"struct Light_\d+\s*\{(.*?)\};", re.DOTALL)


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
        right = all(layout(body) == EXPECTED for body in lights)
        if right and name in UNPACKED:
            failures.append(f"{name}: is packed now; take it off UNPACKED")
        if not right and name not in UNPACKED:
            failures.append(f"{name}: a light's fields are not where the CPU writes them; its "
                            "embed_msl.py must emit packed_float3")
    if seen <= len(UNPACKED):
        failures.append(f"only {seen} headers with lights were found")
    for failure in failures:
        print(f"FAIL {failure}")
    print(f"msl light layout: {seen} headers with lights, {len(failures)} failures")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
