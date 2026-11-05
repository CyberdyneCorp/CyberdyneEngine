#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Film two windows of the first-person arena playing each other online (just capture-play-online).

Each window's captured frames are paired by the moment they were written — the two processes ran
side by side in real time, started a second apart — and composed side by side, the host on the
left, each with its name over it, then encoded at 30 frames a second. The stills named on the
command line are the composed frames at those moments of the host's film.

    collect_online.py <host frames> <client frames> --name first-person-online --still 240=duel
"""

from __future__ import annotations

import argparse
import bisect
import os
import pathlib
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw

REPOSITORY = pathlib.Path(__file__).resolve().parents[2]


def frames(directory: pathlib.Path) -> list[tuple[float, pathlib.Path]]:
    """The directory's frames, by the moment each was written."""
    found = [(os.stat(path).st_mtime, path) for path in sorted(directory.glob("frame-*.png"))]
    return sorted(found)


def compose(left: pathlib.Path, right: pathlib.Path, out: pathlib.Path) -> None:
    a = Image.open(left).convert("RGB")
    b = Image.open(right).convert("RGB").resize(a.size)
    canvas = Image.new("RGB", (a.width * 2 + 8, a.height), (12, 12, 14))
    canvas.paste(a, (0, 0))
    canvas.paste(b, (a.width + 8, 0))
    draw = ImageDraw.Draw(canvas)
    for x, text in ((12, "HOST  --host"), (a.width + 20, "CLIENT  --join 127.0.0.1")):
        # Under the controls line at the top, clear of the HUD's own corners.
        draw.rectangle((x - 4, 38, x + 210, 60), fill=(0, 0, 0))
        draw.text((x, 42), text, fill=(255, 211, 77))
    canvas.save(out)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=pathlib.Path)
    parser.add_argument("client", type=pathlib.Path)
    parser.add_argument("--name", required=True)
    parser.add_argument("--fps", type=int, default=30)
    parser.add_argument("--still", action="append", default=[],
                        help="<composed frame>=<name>: a still into docs/design/images")
    arguments = parser.parse_args()

    host = frames(arguments.host)
    client = frames(arguments.client)
    if not host or not client:
        print("collect_online: no frames captured", file=sys.stderr)
        return 1
    moments = [moment for moment, _ in client]
    images = REPOSITORY / "docs" / "design" / "images"
    videos = REPOSITORY / "docs" / "design" / "videos"
    images.mkdir(parents=True, exist_ok=True)
    videos.mkdir(parents=True, exist_ok=True)
    stills = dict(item.split("=", 1) for item in arguments.still)
    with tempfile.TemporaryDirectory() as scratch:
        work = pathlib.Path(scratch)
        written = 0
        for moment, left in host:
            # Only the stretch both windows were open for.
            if moment < client[0][0] or moment > client[-1][0]:
                continue
            index = min(bisect.bisect_left(moments, moment), len(client) - 1)
            out = work / f"pair-{written:05d}.png"
            compose(left, client[index][1], out)
            if str(written) in stills:
                Image.open(out).save(images / f"{arguments.name}-{stills[str(written)]}.png")
            written += 1
        film = videos / f"{arguments.name}.mp4"
        subprocess.run(
            ["ffmpeg", "-y", "-loglevel", "error", "-framerate", str(arguments.fps), "-i",
             str(work / "pair-%05d.png"), "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "26",
             "-preset", "slow", "-vf", "scale=1920:-2", str(film)],
            check=True)
        print(f"collect_online: {written} composed frames -> {film.relative_to(REPOSITORY)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
