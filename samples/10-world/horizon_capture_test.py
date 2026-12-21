#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check frame 15 of the documented 1280x720 Metal ocean orbit with Pillow."""

from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image, ImageStat


def measure_horizon(still: Path) -> tuple[float, float, float]:
    """Sky, distant water and the darkest row at the horizon, left of the island."""
    with Image.open(still) as image:
        if image.size != (1280, 720):
            raise ValueError("expected the 1280x720 elevated ocean still")
        luma = image.convert("L")

    def mean(top: int, bottom: int) -> float:
        return ImageStat.Stat(luma.crop((10, top, 110, bottom))).mean[0]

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
