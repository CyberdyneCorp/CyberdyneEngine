# SPDX-License-Identifier: MIT
"""Lay the structures a Metal shader reads from the CPU's buffers out as the CPU writes them.

`GpuLight`, `GpuClusterElement` and the frame block's cluster grid keep a vector of three in 12 bytes beside a scalar. Metal's
own takes 16, so every field after the first such vector is read from the wrong place. Slang emits the
unpacked types; an `embed_msl.py` passes its modules through `pack`.
"""

import re

PACKED = re.compile(r"struct (?:Light|ClusterGrid|CyClusterElement)_\d+\n\{.*?\n\};", re.DOTALL)


def pack(source: str) -> str:
    return PACKED.sub(lambda found: re.sub(r"(?<!packed_)\b(float3|uint3) ", r"packed_\1 ", found.group(0)),
                      source)
