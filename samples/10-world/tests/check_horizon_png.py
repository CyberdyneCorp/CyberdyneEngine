# SPDX-License-Identifier: MIT
"""unit.world_horizon_png: the horizon measurement needs nothing beyond the standard library.

smoke.world_reference_clouds imports `measure_horizon`. It once came with Pillow, which CI runners
do not have, and the smoke test failed at import before it could even skip for want of a device.
"""

import struct
import sys
import tempfile
import zlib
from pathlib import Path

sys.modules["PIL"] = None  # Any Pillow import now fails, as it does on CI.
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import reference_clouds_test  # noqa: E402,F401  (the import itself is under test)
from horizon_capture_test import read_luma  # noqa: E402


def png(path, width, height, channels, rows):
    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))

    colour = {3: 2, 4: 6}[channels]
    header = struct.pack(">IIBBBBB", width, height, 8, colour, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
                     + chunk(b"IDAT", zlib.compress(b"".join(rows))) + chunk(b"IEND", b""))


def main():
    with tempfile.TemporaryDirectory() as scratch:
        still = Path(scratch) / "still.png"
        # Unfiltered RGB: white, then pure green (Pillow's "L" gives 255 and 150).
        png(still, 2, 1, 3, [b"\x00" + bytes([255, 255, 255, 0, 255, 0])])
        if read_luma(still) != (2, 1, [bytes([255, 150])]):
            raise SystemExit(f"unfiltered RGB luma: {read_luma(still)}")
        # RGBA with Sub on the first row and Up on the second: both rows decode to red.
        red_sub = b"\x01" + bytes([255, 0, 0, 255, 0, 0, 0, 0])
        red_up = b"\x02" + bytes(8)
        png(still, 2, 2, 4, [red_sub, red_up])
        if read_luma(still) != (2, 2, [bytes([76, 76]), bytes([76, 76])]):
            raise SystemExit(f"filtered RGBA luma: {read_luma(still)}")
    print("horizon PNG reader: standard library only, filters and Pillow's luma")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
