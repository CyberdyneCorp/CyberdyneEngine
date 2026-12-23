#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check frame 15 of the documented 1280x720 Metal ocean orbit.

Standard library only: smoke.world_reference_clouds imports `measure_horizon` on CI runners that
have no Pillow.
"""

from __future__ import annotations

import argparse
import struct
import zlib
from pathlib import Path


def _paeth(left: int, up: int, corner: int) -> int:
    estimate = left + up - corner
    near_left, near_up, near_corner = (abs(estimate - v) for v in (left, up, corner))
    if near_left <= near_up and near_left <= near_corner:
        return left
    return up if near_up <= near_corner else corner


def read_luma(still: Path) -> tuple[int, int, list[bytes]]:
    """Width, height and Rec. 601 luma rows of an 8-bit RGB or RGBA PNG (Pillow's "L")."""
    data = still.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{still}: not a PNG")
    pos, idat, width, height, channels = 8, [], 0, 0, 0
    while pos + 12 <= len(data):
        size, tag = struct.unpack_from(">I4s", data, pos)
        body = data[pos + 8:pos + 8 + size]
        if tag == b"IHDR":
            width, height, depth, colour = struct.unpack_from(">IIBB", body)
            channels = {2: 3, 6: 4}.get(colour, 0) if depth == 8 else 0
            if not channels or body[12]:
                raise ValueError(f"{still}: expected non-interlaced 8-bit RGB or RGBA")
        elif tag == b"IDAT":
            idat.append(body)
        elif tag == b"IEND":
            break
        pos += size + 12
    raw = zlib.decompress(b"".join(idat))
    stride = width * channels
    previous = bytearray(stride)
    rows = []
    for y in range(height):
        kind = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            left = line[i - channels] if i >= channels else 0
            corner = previous[i - channels] if i >= channels else 0
            up = previous[i]
            predictor = (0, left, up, (left + up) // 2, _paeth(left, up, corner))[kind]
            line[i] = (line[i] + predictor) & 0xFF
        previous = line
        rows.append(bytes((line[i] * 19595 + line[i + 1] * 38470 + line[i + 2] * 7471 + 0x8000)
                          >> 16 for i in range(0, stride, channels)))
    return width, height, rows


def measure_horizon(still: Path) -> tuple[float, float, float]:
    """Sky, distant water and the darkest row at the horizon, left of the island."""
    width, height, rows = read_luma(still)
    if (width, height) != (1280, 720):
        raise ValueError("expected the 1280x720 elevated ocean still")

    def mean(top: int, bottom: int) -> float:
        values = [value for row in rows[top:bottom] for value in row[10:110]]
        return sum(values) / len(values)

    # With no distant mesh this strip shows the grey underside of the dome. When the
    # mirrored dome is clipped at sea level the upper strip reflects the black clear.
    sky = mean(290, 298)
    sea = mean(328, 357)
    rim = min(mean(y, y + 1) for y in range(299, 312))
    return sky, sea, rim


def check_horizon(still: Path) -> None:
    """Sample the open water left of the island, away from foliage and shoreline."""
    sky, sea, rim = measure_horizon(still)
    print(f"sky {sky:.1f}, distant water {sea:.1f}, minimum at horizon {rim:.1f}")
    if sky - sea > 20:
        raise ValueError("distant water missing beyond the displaced patch")
    if min(sky, sea) - rim > 30:
        raise ValueError("dark band in the reflected sky at the ocean horizon")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("still", type=Path)
    check_horizon(parser.parse_args().still)
