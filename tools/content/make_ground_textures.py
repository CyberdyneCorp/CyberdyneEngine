#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Prepare the terrain's photographed ground textures from their published originals.

The originals are Poly Haven's 1K JPEG map sets, released under CC0 1.0. Each set becomes the three
images a `.cymap`'s `art` statement names:

    <name>_albedo.png   1024 x 1024: colour, sRGB, its broad patches evened out
    <name>_normal.png   1024 x 1024: the tangent-space normal's x and y, y rising with the row as
                        the cook reads it. z is not stored: blue is 255, and a reader rebuilds it
    <name>_data.png     512 x 512: R roughness, G ambient occlusion, B metalness (none), A height

THE TWO LARGE ONES KEEP SEVEN BITS A CHANNEL. The eighth is camera noise that no compressor can
shorten: without it the set is a fifth smaller, and the block compression these are cooked into is
several times coarser.

    python3 tools/content/make_ground_textures.py --originals DIR [--fetch] [--check]

`--originals` is where the downloaded JPEGs are kept; `--fetch` downloads the ones missing there.
Every original is checked against the digest below before it is read, so a changed upstream is an
error and not a silently different texture. `--check` compares with the committed images and writes
nothing. Needs Pillow and numpy; a build does not run this.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
import urllib.request
import zlib
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "content" / "terrain" / "textures"
DIGESTS = OUT / "originals.json"
URL = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/{asset}/{asset}_{map}_1k.jpg"
MAPS = ("diff", "nor_gl", "rough", "ao", "disp")
#: Texels along an edge: the colour's and the normal's, and the data's.
DETAIL_EDGE = 1024
DATA_EDGE = 512
#: The blur `evened` divides out, as a share of the edge.
EVEN_SIGMA = 24.0 / 512.0
#: The step between two stored values of the seven-bit images.
COARSE_STEP = 2

#: The layer each asset is for; `paving` and `masonry` are for built stone.
SETS = {
    "grass": "leafy_grass",
    "dirt": "brown_mud_dry",
    "rock": "rock_face_03",
    "sand": "dense_sand",
    "gravel": "gravelly_sand",
    "meadow": "forrest_ground_01",
    "field": "farm_soil",
    "paving": "stone_floor",
    "masonry": "stone_brick_wall_001",
}

#: Linear means the built stones are graded to: both were photographed dark and brown, and a
#: material's own colour cannot lift them, since above one it would reflect more than it receives.
MEANS = {"paving": (0.30, 0.275, 0.235), "masonry": (0.27, 0.245, 0.21)}


def reduced(pixels: np.ndarray, edge: int) -> np.ndarray:
    """A box filter down to `edge`. The originals are exact multiples of it."""
    factor = pixels.shape[0] // edge
    if pixels.shape[0] != edge * factor or pixels.shape[1] != edge * factor:
        raise SystemExit(f"an original is {pixels.shape[:2]}, not a multiple of {edge}")
    return pixels.reshape(edge, factor, edge, factor, -1).mean(axis=(1, 3))


def to_linear(srgb: np.ndarray) -> np.ndarray:
    return np.where(srgb <= 0.04045, srgb / 12.92, ((srgb + 0.055) / 1.055) ** 2.4)


def to_srgb(linear: np.ndarray) -> np.ndarray:
    return np.where(linear <= 0.0031308, linear * 12.92, 1.055 * linear ** (1 / 2.4) - 0.055)


def to_bytes(unit: np.ndarray) -> np.ndarray:
    return np.clip(np.rint(unit * 255.0), 0, 255).astype(np.uint8)


def to_coarse_bytes(unit: np.ndarray) -> np.ndarray:
    steps = np.rint(unit * 255.0 / COARSE_STEP)
    return np.clip(steps * COARSE_STEP, 0, 256 - COARSE_STEP).astype(np.uint8)


def load(path: Path, mode: str) -> np.ndarray:
    with Image.open(path) as image:
        return np.asarray(image.convert(mode), dtype=np.float64) / 255.0


def stretched(height: np.ndarray) -> np.ndarray:
    """The height over its whole range, but for the outermost half percent either side."""
    low, high = np.percentile(height, (0.5, 99.5))
    return np.clip((height - low) / max(high - low, 1e-6), 0.0, 1.0)


def evened(pixels: np.ndarray) -> np.ndarray:
    """Each channel without its broad patches, its mean kept.

    A patch a quarter of the picture wide is what the eye finds again in the next repeat, so
    everything broader than about a tenth of the picture is divided out. The blur wraps, as the
    texture does.
    """
    edge = pixels.shape[0]
    frequency = np.fft.fftfreq(edge)
    falloff = np.exp(-2.0 * (np.pi * EVEN_SIGMA * edge) ** 2 * frequency**2)
    kernel = (falloff[:, None] * falloff[None, :])[..., None]
    broad = np.fft.ifft2(np.fft.fft2(pixels, axes=(0, 1)) * kernel, axes=(0, 1)).real
    mean = pixels.mean(axis=(0, 1), keepdims=True)
    result = pixels * mean / np.maximum(broad, 1e-3)
    return np.clip(result * mean / result.mean(axis=(0, 1), keepdims=True), 0.0, 1.0)


def graded(colour: np.ndarray, mean: tuple[float, float, float] | None) -> np.ndarray:
    """The colour brought to `mean`, its brightest texels rolled off below one.

    The lift is largest in blue, and turned the photographs' few cool texels into violet specks, so
    no texel is left bluer than it is green.
    """
    if mean is None:
        return colour
    lifted = colour * np.array(mean) / colour.mean(axis=(0, 1))
    lifted[..., 2] = np.minimum(lifted[..., 2], lifted[..., 1])
    return np.where(lifted < 0.5, lifted, 0.5 + 0.4 * (1.0 - np.exp((0.5 - lifted) / 0.4)))


def prepare(name: str, paths: dict[str, Path]) -> dict[str, np.ndarray]:
    colour = evened(reduced(to_linear(load(paths["diff"], "RGB")), DETAIL_EDGE))
    albedo = to_srgb(graded(colour, MEANS.get(name)))
    normal = reduced(load(paths["nor_gl"], "RGB") * 2.0 - 1.0, DETAIL_EDGE)
    # The original's green rises up the picture. The cook's rises with the row, down it.
    normal[..., 1] = -normal[..., 1]
    normal /= np.maximum(np.linalg.norm(normal, axis=2, keepdims=True), 1e-6)
    rough = reduced(load(paths["rough"], "L"), DATA_EDGE)
    occlusion = reduced(load(paths["ao"], "L"), DATA_EDGE)
    height = stretched(evened(reduced(load(paths["disp"], "L"), DATA_EDGE)))
    data = np.concatenate([rough, occlusion, np.zeros_like(rough), height], axis=2)
    stored = to_coarse_bytes(normal * 0.5 + 0.5)
    stored[..., 2] = 255
    return {
        "albedo": to_coarse_bytes(albedo),
        "normal": stored,
        "data": to_bytes(data),
    }


def filtered(pixels: np.ndarray, kind: int) -> bytes:
    """An image's rows after PNG filter `kind`: 1 left, 2 above, 4 Paeth."""
    here = pixels.astype(np.int16)
    left = np.pad(here, ((0, 0), (1, 0), (0, 0)))[:, :-1]
    above = np.pad(here, ((1, 0), (0, 0), (0, 0)))[:-1]
    corner = np.pad(here, ((1, 0), (1, 0), (0, 0)))[:-1, :-1]
    guess = left + above - corner
    to_left, to_above, to_corner = (np.abs(guess - side) for side in (left, above, corner))
    nearest = np.where(to_above <= to_corner, above, corner)
    paeth = np.where((to_left <= to_above) & (to_left <= to_corner), left, nearest)
    predicted = {1: left, 2: above, 4: paeth}[kind]
    rows = ((here - predicted) & 255).astype(np.uint8).reshape(pixels.shape[0], -1)
    return np.pad(rows, ((0, 0), (1, 0)), constant_values=kind).tobytes()


def write_coarse(target: Path, pixels: np.ndarray) -> None:
    """Write an RGB image whose bytes are all even, or 255, with one filter for every row.

    Those three filters keep an even image even, which is what makes the dropped bit free. The
    averaging filter does not, and an encoder that chooses a filter a row chooses it often.
    """

    def compressed(kind: int) -> bytes:
        packer = zlib.compressobj(9, zlib.DEFLATED, 15, 9, zlib.Z_FILTERED)
        return packer.compress(filtered(pixels, kind)) + packer.flush()

    def chunk(name: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

    head = struct.pack(">IIBBBBB", pixels.shape[1], pixels.shape[0], 8, 2, 0, 0, 0)
    body = min((compressed(kind) for kind in (1, 2, 4)), key=len)
    target.write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", body) + chunk(b"IEND", b"")
    )


def originals(asset: str, folder: Path, fetch: bool, digests: dict[str, str]) -> dict[str, Path]:
    paths = {}
    for kind in MAPS:
        path = folder / f"{asset}_{kind}.jpg"
        if fetch and not path.exists():
            request = urllib.request.Request(
                URL.format(asset=asset, map=kind), headers={"User-Agent": "texture-fetch/1.0"}
            )
            with urllib.request.urlopen(request, timeout=60) as reply:
                path.write_bytes(reply.read())
        if not path.exists():
            raise SystemExit(f"{path} is missing; --fetch downloads it")
        found = hashlib.sha256(path.read_bytes()).hexdigest()
        if digests.get(path.name) != found:
            raise SystemExit(f"{path.name}: {found} is not the digest {DIGESTS.name} records")
        paths[kind] = path
    return paths


def same(path: Path, pixels: np.ndarray, step: int) -> bool:
    if not path.exists():
        return False
    with Image.open(path) as image:
        found = np.asarray(image).astype(int)
    # One stored step apart is another numpy's rounding.
    return found.shape == pixels.shape and int(np.abs(found - pixels).max()) <= step


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--originals", type=Path, required=True)
    parser.add_argument("--out", type=Path, default=OUT)
    parser.add_argument("--fetch", action="store_true")
    parser.add_argument("--check", action="store_true")
    options = parser.parse_args()
    options.originals.mkdir(parents=True, exist_ok=True)
    digests = json.loads(DIGESTS.read_text(encoding="utf-8"))
    stale = []
    for name, asset in SETS.items():
        paths = originals(asset, options.originals, options.fetch, digests)
        for kind, pixels in prepare(name, paths).items():
            target = options.out / f"{name}_{kind}.png"
            coarse = kind != "data"
            if options.check:
                if not same(target, pixels, COARSE_STEP if coarse else 1):
                    stale.append(target.name)
            elif coarse:
                write_coarse(target, pixels)
            else:
                Image.fromarray(pixels).save(target, optimize=True)
    if stale:
        print("not what the originals produce: " + ", ".join(stale), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
