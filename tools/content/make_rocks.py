#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Prepare content/rocks from Poly Haven's published boulder models.

The originals are 1K glTF scans released under CC0 1.0, of 59 000 to 109 000 triangles each. Every
one is collapsed to two levels, and what the collapse flattens is baked back as normals, so the
rocks keep their relief at a hundredth of the triangles. They share one atlas, so one material draws
them all:

    rocks.rockset       the meshes (samples/13-rts-api/map/map_rocks.h reads it)
    rocks_albedo.png    2048 x 1024: colour, sRGB, every rock graded to one stone
    rocks_normal.png    2048 x 1024: the normal over the near level's own, y rising with the row
    rocks_data.png      1024 x 512: R roughness, G ambient occlusion, B metalness (none)

    python3 tools/content/make_rocks.py --originals DIR [--fetch] [--check]

`--originals` is where the downloads are kept (26 MB); `--fetch` gets the ones missing there. Each is
checked against content/rocks/originals.json before it is read, so a changed upstream is an error and
not a silently different rock. `--check` compares with the committed files and writes nothing. Needs
numpy, scipy and Pillow; a build does not run this.
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
from dataclasses import dataclass
from pathlib import Path

import numpy as np

from make_ground_textures import to_coarse_bytes
from make_plants import (ROOT, Collapser, Model, Triangles, dilated, load, original, same_image,
                         to_bytes, to_linear, to_srgb)
from PIL import Image
from scipy.ndimage import gaussian_filter

OUT = ROOT / "content" / "rocks"
DIGESTS = OUT / "originals.json"
MAGIC = b"CYROCKS1"
#: The atlas, and the edge everything is baked at before it is reduced to a rock's tile.
WIDTH, HEIGHT = 2048, 1024
BAKE_EDGE = 1024
#: The linear mean every rock is graded to, and how much of its own hue it keeps: the scans run from
#: grey to orange, and side by side they have to be one kind of stone. The mean is high because a
#: map's material multiplies it by its own colour.
MEAN = np.array([0.47, 0.455, 0.43])
HUE_KEPT = 0.3
#: How much of a scan's broad light and dark patches goes, and how broad they are in texels.
PATCHES_REMOVED = 0.65
PATCH_TEXELS = 60.0


@dataclass
class Rock:
    asset: str
    #: The scan's own names for its mesh and its material.
    shape: str
    material: str
    #: The tile in the atlas: left, top and edge in texels.
    tile: tuple[int, int, int]
    #: Triangles of the near level and of the far one.
    budget: tuple[int, int]


ROCKS = {
    "crag": Rock("namaqualand_boulder_04", "boulder_04", "boulder_04", (0, 0, 1024), (1800, 260)),
    "block": Rock("namaqualand_boulder_03", "boulder_03_LOD0", "boulder_03", (1024, 0, 512),
                  (800, 200)),
    "ledge": Rock("namaqualand_boulder_02", "boulder_02", "boulder_02", (1536, 0, 512), (900, 220)),
    "slab": Rock("namaqualand_boulder_05", "namaqualand_boulder_05", "namaqualand_boulder_05",
                 (1024, 512, 512), (700, 180)),
    "round": Rock("namaqualand_boulder_06", "namaqualand_boulder_06", "namaqualand_boulder_06",
                  (1536, 512, 512), (700, 180)),
}


# --- Meshes --------------------------------------------------------------------------------------


def unit(vectors: np.ndarray) -> np.ndarray:
    return vectors / np.maximum(np.linalg.norm(vectors, axis=-1, keepdims=True), 1e-12)


def smooth_normals(mesh: Triangles) -> np.ndarray:
    """Area-weighted, across the texture's seams."""
    _, point = np.unique(np.round(mesh.position, 5), axis=0, return_inverse=True)
    corners = point.reshape(-1)[mesh.index]
    a, b, c = (mesh.position[mesh.index[:, k]] for k in range(3))
    face = np.cross(b - a, c - a)
    total = np.zeros((int(point.max()) + 1, 3))
    for corner in range(3):
        np.add.at(total, corners[:, corner], face)
    return unit(total)[point.reshape(-1)]


def levels_of(source: Triangles, budget: tuple[int, int]) -> list[Triangles]:
    """The near level with smooth normals, and the far one with the near one's at the vertices it
    keeps: both are lit through the same normal map."""
    collapser = Collapser(source)
    collapser.run(budget[0])
    near = collapser.result()
    near.normal = smooth_normals(near)
    collapser = Collapser(near)
    collapser.run(budget[1])
    return [near, collapser.result()]


# --- The bake ------------------------------------------------------------------------------------


@dataclass
class Baked:
    """What a mesh is at each texel of its own texture: which triangle, and where on it."""

    triangle: np.ndarray
    weight: np.ndarray

    @property
    def covered(self) -> np.ndarray:
        return self.triangle >= 0


def rasterised(mesh: Triangles, edge: int) -> Baked:
    triangle = np.full((edge, edge), -1, np.int64)
    weight = np.zeros((edge, edge, 3))
    corners = mesh.uv[mesh.index] * edge - 0.5
    for number, (a, b, c) in enumerate(corners):
        low = np.maximum(np.ceil(np.minimum(np.minimum(a, b), c) - 1e-6), 0).astype(int)
        high = np.minimum(np.floor(np.maximum(np.maximum(a, b), c) + 1e-6), edge - 1).astype(int)
        area = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
        if (high < low).any() or abs(area) < 1e-9:
            continue
        x = np.arange(low[0], high[0] + 1)[None, :]
        y = np.arange(low[1], high[1] + 1)[:, None]
        second = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / area
        third = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / area
        inside = (second >= -1e-6) & (third >= -1e-6) & (second + third <= 1.0 + 1e-6)
        region = np.s_[low[1]:high[1] + 1, low[0]:high[0] + 1]
        triangle[region][inside] = number
        weight[region][inside] = np.stack([1.0 - second - third, second, third], axis=2)[inside]
    return Baked(triangle, weight)


def frames(mesh: Triangles, baked: Baked) -> np.ndarray:
    """A matrix a covered texel, whose columns are what a tangent normal's x, y and z multiply.

    The frame shader's `surfaceNormalOf`: x along the way u grows over the surface and y against v,
    both scaled by the longer of the two, and z along the interpolated normal.
    """
    which = baked.triangle[baked.covered]
    corner = mesh.index[which]
    normal = unit((mesh.normal[corner] * baked.weight[baked.covered][..., None]).sum(axis=1))
    a, b, c = (mesh.position[mesh.index[:, k]] for k in range(3))
    along, across = b - a, c - a
    face = np.cross(along, across)
    area = np.maximum((face * face).sum(axis=1, keepdims=True), 1e-24)
    toward_b, toward_c = np.cross(across, face) / area, np.cross(face, along) / area
    uv = mesh.uv[mesh.index]
    u, v = (toward_b * (uv[:, 1, k] - uv[:, 0, k])[:, None]
            + toward_c * (uv[:, 2, k] - uv[:, 0, k])[:, None] for k in (0, 1))
    u, v = u[which], v[which]
    u = u - normal * (u * normal).sum(axis=1, keepdims=True)
    v = v - normal * (v * normal).sum(axis=1, keepdims=True)
    longest = np.maximum(np.linalg.norm(u, axis=1), np.linalg.norm(v, axis=1))
    scale = 1.0 / np.maximum(longest, 1e-12)[:, None]
    return np.stack([u * scale, -v * scale, normal], axis=2)


def filled(values: np.ndarray, covered: np.ndarray) -> np.ndarray:
    return dilated(np.where(covered[..., None], values, 0.0), covered)


def baked_normals(source: Triangles, detail: np.ndarray, near: Triangles) -> np.ndarray:
    """The scan's surface, its own normal map included, as a normal map over `near`."""
    fine = rasterised(source, BAKE_EDGE)
    facing = np.zeros((BAKE_EDGE, BAKE_EDGE, 3))
    texel = detail[fine.covered] * 2.0 - 1.0
    facing[fine.covered] = unit(np.einsum("nij,nj->ni", frames(source, fine), texel))
    facing = filled(facing, fine.covered)
    coarse = rasterised(near, BAKE_EDGE)
    basis = frames(near, coarse)
    solvable = np.abs(np.linalg.det(basis)) > 1e-3
    basis[~solvable] = np.eye(3)
    tangent = np.linalg.solve(basis, facing[coarse.covered][..., None])[..., 0]
    tangent[~solvable] = (0.0, 0.0, 1.0)
    # A normal behind the surface is a crevice the near level has closed: as steep as it can be.
    tangent[:, 2] = np.maximum(tangent[:, 2], 0.2)
    out = np.zeros((BAKE_EDGE, BAKE_EDGE, 3))
    out[coarse.covered] = unit(tangent)
    return unit(filled(out, coarse.covered))


def graded(colour: np.ndarray, covered: np.ndarray) -> np.ndarray:
    grey = (colour @ np.array([0.2126, 0.7152, 0.0722]))[..., None]
    patch = (gaussian_filter(np.where(covered, grey[..., 0], 0.0), PATCH_TEXELS)
             / np.maximum(gaussian_filter(covered.astype(float), PATCH_TEXELS), 1e-6))[..., None]
    even = np.maximum(patch / patch[covered].mean(), 1e-3) ** -PATCHES_REMOVED
    mixed = (grey + (colour - grey) * HUE_KEPT) * even
    return np.clip(mixed * MEAN / mixed[covered].mean(axis=0), 0.0, 1.0)


def reduced(pixels: np.ndarray, edge: int) -> np.ndarray:
    factor = pixels.shape[0] // edge
    return pixels.reshape(edge, factor, edge, factor, -1).mean(axis=(1, 3))


# --- The set -------------------------------------------------------------------------------------


class Atlas:
    def __init__(self) -> None:
        self.colour = np.zeros((HEIGHT, WIDTH, 3))
        self.normal = np.zeros((HEIGHT, WIDTH, 3))
        self.data = np.zeros((HEIGHT // 2, WIDTH // 2, 3))

    def put(self, tile: tuple[int, int, int], colour: np.ndarray, normal: np.ndarray,
            data: np.ndarray) -> None:
        left, top, edge = tile
        place = np.s_[top:top + edge, left:left + edge]
        self.colour[place] = reduced(colour, edge)
        self.normal[place] = unit(reduced(normal, edge))
        half = np.s_[top // 2:(top + edge) // 2, left // 2:(left + edge) // 2]
        self.data[half] = reduced(data, edge // 2)

    def images(self) -> dict[str, np.ndarray]:
        # The terrain's own convention: green rises with the row, and z is left to the reader.
        normal = np.stack([self.normal[..., 0], -self.normal[..., 1]], axis=2) * 0.5 + 0.5
        blue = np.full((HEIGHT, WIDTH, 1), 255, np.uint8)
        return {"albedo": to_coarse_bytes(to_srgb(self.colour)),
                "normal": np.concatenate([to_coarse_bytes(normal), blue], axis=2),
                "data": to_bytes(self.data)}


def make(rock: Rock, folder: Path, fetch: bool, pins: dict[str, str],
         atlas: Atlas) -> list[Triangles]:
    def texture(kind: str) -> np.ndarray:
        name = f"textures/{rock.asset}_{kind}_1k.jpg"
        return load(original(folder, rock.asset, name, fetch, pins), "RGB")

    source = Model(folder, rock.asset, fetch, pins).triangles(rock.shape, rock.material)
    source.uv = np.clip(source.uv, 0.0, 1.0)
    levels = levels_of(source, rock.budget)
    normal = baked_normals(source, texture("nor_gl"), levels[0])
    covered = rasterised(levels[0], BAKE_EDGE).covered
    occlusion, roughness, _ = np.moveaxis(texture("arm"), 2, 0)
    data = np.stack([roughness, occlusion, np.zeros_like(roughness)], axis=2)
    atlas.put(rock.tile, filled(graded(to_linear(texture("diff")), covered), covered), normal,
              filled(data, covered))
    left, top, edge = rock.tile
    for level in levels:
        level.uv = (level.uv * edge + [left, top]) / [WIDTH, HEIGHT]
    return levels


def encode(rocks: dict[str, list[Triangles]]) -> bytes:
    """`.rockset`, little-endian: samples/13-rts-api/map/map_rocks.h has the layout."""
    header, vertices, indices = [MAGIC, struct.pack("<I", len(rocks))], [], []
    vertex_total = index_total = 0
    for name, levels in rocks.items():
        header.append(struct.pack("<16sI", name.encode(), len(levels)))
        for level in levels:
            index = level.index.reshape(-1)
            header.append(struct.pack("<IIII", vertex_total, len(level.position), index_total,
                                      len(index)))
            record = np.zeros(len(level.position), np.dtype([
                ("position", "<f4", 3), ("uv", "<f4", 2), ("normal", "<i2", 4)]))
            record["position"], record["uv"] = level.position, level.uv
            record["normal"][:, :3] = np.rint(np.clip(unit(level.normal), -1, 1) * 32767)
            vertices.append(record.tobytes())
            indices.append(index.astype("<u2").tobytes())
            vertex_total += len(level.position)
            index_total += len(index)
    header.append(struct.pack("<II", vertex_total, index_total))
    return b"".join([*header, *vertices, *indices])


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--originals", type=Path, required=True)
    parser.add_argument("--fetch", action="store_true")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    pins = json.loads(DIGESTS.read_text())["sha256"]
    atlas, rocks = Atlas(), {}
    for name, rock in ROCKS.items():
        rocks[name] = make(rock, args.originals, args.fetch, pins, atlas)
        print(f"{name}: triangles a level {[len(level.index) for level in rocks[name]]}")
    mesh, images = encode(rocks), atlas.images()
    paths = {OUT / f"rocks_{kind}.png": pixels for kind, pixels in images.items()}
    if not args.check:
        (OUT / "rocks.rockset").write_bytes(mesh)
        for path, pixels in paths.items():
            Image.fromarray(pixels).save(path, optimize=True)
        return 0
    committed = OUT / "rocks.rockset"
    wrong = [] if committed.exists() and committed.read_bytes() == mesh else [committed.name]
    wrong += [path.name for path, pixels in paths.items() if not same_image(path, pixels)]
    for name in wrong:
        print(f"{name} is not what the originals make", file=sys.stderr)
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
