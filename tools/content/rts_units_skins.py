# SPDX-License-Identifier: MIT
"""The skins of samples/12-rts's units: the pack's painted parts in one picture, the cloth in a side's colour.

The pack has colour and nothing else. Roughness and metal are each tile's own, and what is painted as steel is
told from its straps by having no colour. A side's colour goes over what is painted and keeps its folds.
"""

from __future__ import annotations

import io

import numpy as np
from PIL import Image, PngImagePlugin
from rts_units_layout import BAND, GREEN, SHIRT, STEEL, SWATCH_TILE, SWATCHES, WOOD, Tile, Unit

# Two of the pack's pictures carry their editor's undo history as text, compressed.
PngImagePlugin.MAX_TEXT_CHUNK = 64 * 1024 * 1024
#: Texels of the roughness and metal map to one of the colours.
COARSER = 4


def picture(data: bytes) -> np.ndarray:
    with Image.open(io.BytesIO(data)) as image:
        return np.asarray(image.convert("RGB"), dtype=np.float32) / 255.0


def swatches() -> np.ndarray:
    row = np.array(list(SWATCHES.values()), dtype=np.float32) / 255.0
    return np.repeat(np.repeat(row[None, :, :], 32, axis=0), 32, axis=1)


def resized(pixels: np.ndarray, size: tuple[int, int]) -> np.ndarray:
    image = Image.fromarray(np.rint(pixels * 255.0).astype(np.uint8))
    return np.asarray(image.resize(size, Image.Resampling.LANCZOS), dtype=np.float32) / 255.0


def ramp(value: np.ndarray, low: float, high: float) -> np.ndarray:
    share = np.clip((value - low) / (high - low), 0.0, 1.0)
    return share * share * (3 - 2 * share)


def brightness(pixels: np.ndarray) -> np.ndarray:
    return pixels @ np.array([0.299, 0.587, 0.114], dtype=np.float32)


def greyness(pixels: np.ndarray) -> np.ndarray:
    return 1.0 - ramp(pixels.max(axis=2) - pixels.min(axis=2), 0.04, 0.12)


def cloth(tile: Tile, pixels: np.ndarray) -> np.ndarray:
    """How much of each texel takes the side's colour."""
    red, green, blue = pixels[..., 0], pixels[..., 1], pixels[..., 2]
    height, width = red.shape
    down, across = np.mgrid[0:height, 0:width] / np.array([height, width], dtype=np.float32)[:, None, None]
    if tile.dyed == GREEN:
        return ramp(green - red, 0.002, 0.014)
    if tile.dyed == STEEL:
        chest = (down < 0.495) & (across < 0.5)
        return ramp(brightness(pixels), 0.2, 0.4) * greyness(pixels) * chest
    if tile.dyed == WOOD:
        face = (down > 0.2) & (across < 0.505)
        return ramp(red - blue, 0.05, 0.14) * face
    if tile.dyed == SHIRT:
        return (down < 0.495) * (1.0 - ramp(brightness(pixels), 0.72, 0.82))
    if tile.dyed == BAND:
        first = list(SWATCHES).index("cloth") / len(SWATCHES)
        return ((across >= first) & (across < first + 1 / len(SWATCHES))).astype(np.float32)
    return np.zeros_like(red)


def dyed(tile: Tile, pixels: np.ndarray, colour: tuple[int, int, int]) -> np.ndarray:
    share = cloth(tile, pixels)
    if not share.any():
        return pixels
    light = brightness(pixels)
    # The brightest folds are the side's colour, and the rest darker.
    folds = (light / max(float(np.percentile(light[share > 0.5], 85)), 1e-3)) ** 0.9
    painted = np.clip(np.array(colour, dtype=np.float32) / 255.0 * folds[..., None], 0.0, 1.0)
    return pixels + (painted - pixels) * share[..., None]


def tile_pixels(tile: Tile, sources: dict[str, bytes]) -> np.ndarray:
    pixels = swatches() if tile.source == SWATCH_TILE else picture(sources[tile.source])
    height, width = pixels.shape[:2]
    left, top, right, bottom = tile.crop
    cut = pixels[int(top * height) : int(bottom * height), int(left * width) : int(right * width)]
    return resized(cut, tile.size)


def skins(unit: Unit, sources: dict[str, bytes], sides: dict[str, tuple[int, int, int]]) -> dict[str, np.ndarray]:
    """The unit's colours for each side, and one `orm` for all: green is roughness and blue metal."""
    width, height = unit.skin
    out = {side: np.full((height, width, 3), 0.2, dtype=np.float32) for side in sides}
    orm = np.zeros((height, width, 3), dtype=np.float32)
    orm[...] = (1.0, 0.9, 0.0)
    for tile in unit.tiles.values():
        pixels = tile_pixels(tile, sources)
        at = np.s_[tile.at[1] : tile.at[1] + tile.size[1], tile.at[0] : tile.at[0] + tile.size[0]]
        for side, colour in sides.items():
            out[side][at] = dyed(tile, pixels, colour)
        metal = greyness(pixels) * ramp(brightness(pixels), 0.15, 0.35) * (1.0 - cloth(tile, pixels))
        orm[at] = np.stack([np.ones_like(metal), 0.9 + (tile.rough - 0.9) * np.maximum(metal, tile.metal == 0),
                            metal * tile.metal], axis=2)
    small = orm.reshape(height // COARSER, COARSER, width // COARSER, COARSER, 3).mean(axis=(1, 3))
    return {name: np.rint(pixels * 255.0).astype(np.uint8) for name, pixels in {**out, "orm": small}.items()}
