#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The icon of samples/17-authored-world/playable: its gate half open over the road, and the beacon.

    python3 tools/content/make_yard_icon.py        writes playable/icon.png, 256 pixels across

Drawn from shapes with the standard library alone, so it is this project's own and the same bytes from
the same zlib.
"""

from __future__ import annotations

import struct
import zlib
from pathlib import Path

ICON = Path(__file__).resolve().parents[2] / "samples" / "17-authored-world" / "playable" / "icon.png"
SIZE = 256
#: Samples across a pixel, for smooth edges.
SMOOTH = 4

SKY, GRASS, ROAD = (38, 56, 84), (74, 118, 66), (170, 158, 134)
POST, GATE, BEACON = (222, 214, 196), (198, 92, 48), (255, 206, 92)


def within(x: float, y: float, left: float, top: float, right: float, bottom: float) -> bool:
    return left <= x < right and top <= y < bottom


def colour(x: float, y: float) -> tuple[int, int, int]:
    """What is at (x, y), each from 0 to 1, the nearest shape first."""
    if within(x, y, 0.14, 0.24, 0.25, 0.80) or within(x, y, 0.75, 0.24, 0.86, 0.80):
        return POST
    if within(x, y, 0.10, 0.17, 0.90, 0.26):
        return POST
    if within(x, y, 0.25, 0.26, 0.75, 0.47):
        return GATE if (x - 0.25) % 0.10 > 0.02 else SKY
    if (x - 0.5) ** 2 + (y - 0.57) ** 2 < 0.055 ** 2:
        return BEACON
    if y > 0.62:
        return ROAD if abs(x - 0.5) < 0.08 + (y - 0.62) * 0.75 else GRASS
    return SKY


def opaque(x: float, y: float) -> bool:
    """Inside a square with rounded corners."""
    corner = 0.18
    across = max(corner - x, x - (1 - corner), 0.0)
    down = max(corner - y, y - (1 - corner), 0.0)
    return across ** 2 + down ** 2 <= corner ** 2


def pixel(column: int, row: int) -> bytes:
    total = [0, 0, 0, 0]
    for down in range(SMOOTH):
        for across in range(SMOOTH):
            x = (column + (across + 0.5) / SMOOTH) / SIZE
            y = (row + (down + 0.5) / SMOOTH) / SIZE
            if opaque(x, y):
                total = [value + add for value, add in zip(total, (*colour(x, y), 1))]
    covered = total[3]
    if covered == 0:
        return bytes(4)
    return bytes([*(value // covered for value in total[:3]), covered * 255 // SMOOTH ** 2])


def chunk(kind: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def main() -> None:
    rows = b"".join(b"\0" + b"".join(pixel(column, row) for column in range(SIZE))
                    for row in range(SIZE))
    ICON.write_bytes(b"\x89PNG\r\n\x1a\n" +
                     chunk(b"IHDR", struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))
    print(ICON)


if __name__ == "__main__":
    main()
