# SPDX-License-Identifier: MIT
"""Render a shoreline dive and compare its authoritative digest with the ordinary camera."""

import argparse
import pathlib
import re
import struct
import subprocess
import tempfile
import zlib


def capture(binary, root, tag, flags):
    frames = root / tag
    frames.mkdir()
    completed = subprocess.run(
        [
            binary, "--frames", str(frames), "--water-shore-fixture",
            "--seconds", "2", "--fps", "16", "--regions", "8",
            "--seed", "20260913", "--width", "640", "--height", "360",
            *flags,
        ],
        text=True, capture_output=True, check=False, timeout=100,
    )
    output = completed.stdout + completed.stderr
    if "no graphics device answered" in output:
        return None
    if completed.returncode or "RHI validation errors: 0" not in output:
        raise RuntimeError(output)
    digest = re.search(r"authoritative take digest (0x[\dA-F]+)", output)
    images = sorted(frames.glob("frame_*.png"))
    if not digest or len(images) != 32:
        raise RuntimeError(output)
    return digest[1], images, output


def visible_rgb(path):
    """This sample writes RGB8 unfiltered PNG; do not count compressed framing as content."""
    data = path.read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise RuntimeError(f"{path}: not PNG")
    pos, idat = 8, []
    while pos + 12 <= len(data):
        size, tag = struct.unpack_from(">I4s", data, pos)
        if tag == b"IDAT":
            idat.append(data[pos + 8:pos + 8 + size])
        if tag == b"IEND":
            break
        pos += size + 12
    pixels = zlib.decompress(b"".join(idat))
    return max(pixels) > 24 and len(set(pixels)) > 12


def check_metal_pipeline_split():
    """Discard must stay out of the ordinary pipeline to preserve early-depth eligibility."""
    shaders = pathlib.Path(__file__).parent / "shaders"
    regular = (shaders / "world_msl.h").read_text(encoding="utf-8")
    dive = (shaders / "world_dive_msl.h").read_text(encoding="utf-8")
    if "discard_fragment(" in regular or "discard_fragment(" not in dive:
        raise RuntimeError("Expected discard only in the specialized world dive fragment")


def check_wet_dive(binary, root, expected):
    flags = ["--water-dive", "--water-detail", "--water-coastal-swash"]
    dry = capture(binary, root, "swash", flags)
    wet = capture(binary, root, "wet", [*flags, "--water-wet-sand"])
    if not dry or not wet or dry[0] != expected or wet[0] != expected:
        raise RuntimeError("Shore presentation changed the dive simulation")
    if all(a.read_bytes() == b.read_bytes() for a, b in zip(dry[1], wet[1])):
        raise RuntimeError("Wet shore had no visible effect during the dive")
    if not visible_rgb(wet[1][-1]):
        raise RuntimeError("Wet shore obscured the underwater view")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sample", required=True)
    args = parser.parse_args()
    check_metal_pipeline_split()
    with tempfile.TemporaryDirectory(prefix="cy-world-dive-") as scratch:
        root = pathlib.Path(scratch)
        ordinary = capture(args.sample, root, "ordinary", [])
        if ordinary is None:
            print("No graphics device available; dive smoke not evaluated")
            return 3
        dive = capture(args.sample, root, "dive", ["--water-dive"])
        if dive is None or ordinary[0] != dive[0]:
            raise RuntimeError("Dive changed the authoritative digest or failed to render")
        logs = re.findall(r"dive frame (\d+): depth (-?[\d.]+) m, submerged fraction ([\d.]+)", dive[2])
        fractions = [float(fraction) for _, _, fraction in logs]
        if (len(fractions) != 32 or fractions[0] != 0.0 or fractions[-1] != 1.0
                or not any(0.0 < f < 1.0 for f in fractions)):
            raise RuntimeError("Capture did not cross from above to below:\n" + dive[2])
        crossing = next(index for index, f in enumerate(fractions) if 0.0 < f < 1.0)
        below = next(index for index, f in enumerate(fractions) if f == 1.0) + 2
        if not all(visible_rgb(dive[1][k]) for k in (crossing - 2, crossing, below)):
            raise RuntimeError("The daylight above/crossing/below frames contain no visible detail")
        if ordinary[1][below].read_bytes() == dive[1][below].read_bytes():
            raise RuntimeError("The below-water frame did not differ from the ordinary view")
        check_wet_dive(args.sample, root, dive[0])
        print(f"Dive crossed the waterline in 32 frames; digest {dive[0]}, zero RHI errors")
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
