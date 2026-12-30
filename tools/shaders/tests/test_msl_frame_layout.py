#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The frame's view block is laid out in every Metal shader as in the SPIR-V one.

`FrameViewData` is one block that the CPU writes for every backend, and its offsets are asserted in C++
and in the modules' tests against the SPIR-V. Metal states no offsets, so this lays out the committed
text and compares each member with the forward fragment's SPIR-V decoration.

    python3 tools/shaders/tests/test_msl_frame_layout.py
"""

from __future__ import annotations

import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SPIRV = ROOT / "src/rendering/pipeline/shaders/frame_spirv.h"
MODULE = "kFrameForwardFragmentSpirv"
MEMBER_NAME, MEMBER_DECORATE, OFFSET = 6, 72, 35
#: Size and alignment in Metal's constant address space.
TYPES = {"float": (4, 4), "uint": (4, 4), "float2": (8, 8), "uint2": (8, 8), "float3": (16, 16),
         "uint3": (16, 16), "float4": (16, 16), "uint4": (16, 16), "packed_float3": (12, 4),
         "packed_uint3": (12, 4)}
FIELD = re.compile(r"^\s*(?:array<(\w+), int\((\d+)\)>|(\w+)) (\w+?)_\d+;", re.MULTILINE)


def layout(source: str, name: str) -> tuple[dict[str, int], int, int]:
    """Each member's offset, then the size and the alignment."""
    body = re.search(rf"struct {name}\s*\{{(.*?)\}};", source, re.DOTALL).group(1)
    offsets, at, widest = {}, 0, 1
    for element, count, kind, member in FIELD.findall(body):
        kind = element or kind
        size, alignment = TYPES[kind] if kind in TYPES else layout(source, kind)[1:]
        at = (at + alignment - 1) // alignment * alignment
        offsets[member] = at
        at += size * int(count or 1)
        widest = max(widest, alignment)
    return offsets, (at + widest - 1) // widest * widest, widest


def spirv_offsets(module: str) -> dict[str, int]:
    """The offsets of the structure that holds `spotShadowToClip`, by member."""
    text = re.search(rf"{module}\[\] = \{{(.*?)\}};", SPIRV.read_text(encoding="utf-8"), re.DOTALL).group(1)
    words = [int(word, 16) for word in re.findall(r"0x([0-9A-Fa-f]{8})", text)]
    names: dict[int, dict[int, str]] = {}
    offsets: dict[tuple[int, int], int] = {}
    at = 5
    while at < len(words):
        count, opcode = words[at] >> 16, words[at] & 0xFFFF
        if opcode == MEMBER_NAME:
            raw = struct.pack(f"<{count - 3}I", *words[at + 3:at + count])
            names.setdefault(words[at + 1], {})[words[at + 2]] = raw.split(b"\0")[0].decode()
        elif opcode == MEMBER_DECORATE and words[at + 3] == OFFSET:
            offsets[words[at + 1], words[at + 2]] = words[at + 4]
        at += count
    for target, members in names.items():
        if "spotShadowToClip" in members.values() and (target, 0) in offsets:
            return {member: offsets[target, index] for index, member in members.items()}
    raise ValueError(f"{module} has no view block")


def wrong(source: str, expected: dict[str, int]) -> list[str]:
    """What is not where the SPIR-V has it, in every view block of a header."""
    found = []
    # A header is several modules, and each declares its own structures: take them one by one.
    for module in source.split("#include <metal_stdlib>")[1:]:
        for name in re.findall(r"struct (CyFrameData_\d+)\s*\{", module):
            offsets = layout(module, name)[0]
            found += [f"`{member}` is at {offsets.get(member)} and not {at}"
                      for member, at in expected.items() if offsets.get(member) != at]
    return found


def main() -> int:
    expected = spirv_offsets(MODULE)
    failures, blocks = [], 0
    for path in sorted(ROOT.glob("src/**/*_msl.h")):
        source = path.read_text(encoding="utf-8")
        here = len(re.findall(r"struct CyFrameData_\d+\s*\{", source))
        if here == 0:
            continue
        blocks += here
        misplaced = wrong(source, expected)
        if misplaced:
            failures.append(f"{path.relative_to(ROOT).as_posix()}: {misplaced[0]}, and "
                            f"{len(misplaced) - 1} more")
        if not wrong(source.replace("packed_uint3 dimensions", "uint3 dimensions"), expected):
            failures.append(f"{path.name}: the check cannot tell an unpacked grid from a packed one")
    if blocks < 14:
        failures.append(f"only {blocks} view blocks were found")
    for failure in failures:
        print(f"FAIL {failure}")
    print(f"msl frame layout: {blocks} view blocks of {len(expected)} members, {len(failures)} failures")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
