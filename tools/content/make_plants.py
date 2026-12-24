#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Prepare content/vegetation from Poly Haven's published plant models.

The originals are 1K glTF models released under CC0 1.0, of one to five million triangles each. A
real-time forest cannot draw those, so each becomes a `.plant` mesh in three levels and an atlas:

    level 0, 1   the wood, collapsed edge by edge to a budget; and the foliage as pairs of crossed
                 cards. The leaves are gathered into clusters, and every card shows a SPRAY: one of
                 the model's own clusters, photographed flat onto the atlas with its cut-out
    level 2      two crossed cards showing the whole plant, photographed from its sides

    <species>.plant         the mesh (samples/14-third-person/plants/plant_set.h reads it)
    <species>_leaf.png      colour, sRGB, and the cut-out in alpha
    <species>_detail.png    R, G the normal over the card, B how open the texel is to the sky
    <species>_<wood>.png    the wood's colour

    python3 tools/content/make_plants.py --originals DIR [--fetch] [--check]

`--originals` is where the downloads are kept (300 MB); `--fetch` gets the ones missing there. Each
is checked against content/vegetation/originals.json before it is read, so a changed upstream is an
error and not a silently different plant. `--check` compares with the committed files and writes
nothing. Needs numpy, scipy and Pillow; a build does not run this.
"""

from __future__ import annotations

import argparse
import hashlib
import heapq
import json
import struct
import sys
import urllib.request
from dataclasses import dataclass, field
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.cluster.vq import kmeans2
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "content" / "vegetation"
DIGESTS = OUT / "originals.json"
MODELS = "https://dl.polyhaven.org/file/ph-assets/Models/{kind}/{asset}/{file}"
AGENT = {"User-Agent": "asset-fetch/1.0"}
SPRAYS = 8
SPRAY = 256
SUPERSAMPLE = 3
MAGIC = b"CYPLANT1"


@dataclass
class Wood:
    """One material of the source's wood: what it is drawn with, and its triangles a level."""

    source: str
    texture: str
    budget: tuple[int, int]
    name: str = "bark"
    #: Pieces kept, largest first, a level.
    pieces: tuple[int, int] = (10_000, 10_000)
    edge: int = 512


@dataclass
class Species:
    asset: str
    shapes: tuple[str, ...]
    foliage: tuple[str, ...]
    leaf_texture: str
    alpha: str
    wood: tuple[Wood, ...]
    #: Clusters, and so pairs of cards, a level.
    clusters: tuple[int, int] = (0, 0)
    #: Metres a cluster's card overshoots the leaves it stands for, as a ratio.
    overshoot: float = 1.15
    #: The source's own mesh is level 0: it is already cards.
    keep_mesh: bool = False


SPECIES = {
    "fir": Species(
        "fir_sapling_medium", ("fir_sapling_medium_a_LOD0", "fir_sapling_medium_b_LOD0"),
        ("fir_sapling_medium_twigs",), "fir_sapling_medium_twigs_diff_1k.jpg",
        "fir_sapling_medium_twigs_alpha_1k.png",
        (Wood("fir_sapling_medium_branches", "fir_sapling_medium_branches_diff_1k.jpg",
              (2200, 500), pieces=(90, 30)),),
        clusters=(900, 220)),
    "broadleaf": Species(
        "tree_small_02", ("tree_small_02_LOD0",), ("tree_small_02_leaves",),
        "tree_small_02_leaves_diff_1k.jpg", "tree_small_02_leaves_alpha_1k.png",
        (Wood("tree_small_02_trunk", "tree_small_02_diff_1k.jpg", (2400, 600)),
         Wood("tree_small_02_branches", "tree_small_02_branch_diff_1k.jpg", (2400, 400),
              name="branch", pieces=(260, 60), edge=256)),
        clusters=(900, 240)),
    "shrub": Species(
        "searsia_burchellii",
        ("searsia_burchellii_medium_LOD0", "searsia_burchellii_small_LOD0"),
        ("searsia_burchellii_leaves", "searsia_burchellii_twigs"),
        "searsia_burchellii_diff_1k.jpg", "searsia_burchellii_alpha_1k.png",
        (Wood("searsia_burchellii", "searsia_burchellii_diff_1k.jpg", (1000, 250),
              pieces=(160, 40)),),
        clusters=(380, 100)),
    "fern": Species("fern_02", ("fern_02_b", "fern_02_c"), ("fern_02",), "fern_02_diff_1k.jpg",
                    "fern_02_alpha_1k.png", (), keep_mesh=True),
}


# --- The originals --------------------------------------------------------------------------------


def original(folder: Path, asset: str, name: str, fetch: bool, pins: dict[str, str]) -> Path:
    path = folder / asset / name
    if fetch and not path.exists():
        base = Path(name).name
        # The vertices are one file whatever the textures' size, published beside the largest.
        kind = {".jpg": "jpg/1k", ".png": "png/1k", ".gltf": "gltf/1k", ".bin": "gltf/8k"}[
            path.suffix]
        file = f"{asset}_1k.gltf" if path.suffix == ".gltf" else base
        request = urllib.request.Request(MODELS.format(kind=kind, asset=asset, file=file),
                                         headers=AGENT)
        path.parent.mkdir(parents=True, exist_ok=True)
        with urllib.request.urlopen(request, timeout=300) as reply:
            path.write_bytes(reply.read())
    if not path.exists():
        raise SystemExit(f"{path} is missing; --fetch downloads it")
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    key = f"{asset}/{name}"
    if pins.get(key) != digest:
        raise SystemExit(f"{key}: {digest} is not the digest {DIGESTS.name} records")
    return path


@dataclass
class Triangles:
    position: np.ndarray
    normal: np.ndarray
    uv: np.ndarray
    index: np.ndarray


COMPONENTS = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


class Model:
    def __init__(self, folder: Path, asset: str, fetch: bool, pins: dict[str, str]):
        self.document = json.loads(
            original(folder, asset, f"{asset}.gltf", fetch, pins).read_text())
        self.data = [original(folder, asset, buffer["uri"], fetch, pins).read_bytes()
                     for buffer in self.document["buffers"]]

    def accessor(self, which: int) -> np.ndarray:
        accessor = self.document["accessors"][which]
        view = self.document["bufferViews"][accessor["bufferView"]]
        kind, width = COMPONENTS[accessor["componentType"]], WIDTHS[accessor["type"]]
        if view.get("byteStride", width * kind().itemsize) != width * kind().itemsize:
            raise SystemExit("an original interleaves its vertices")
        start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        return np.frombuffer(self.data[view["buffer"]], kind, accessor["count"] * width,
                             start).reshape(-1, width)

    def triangles(self, shape: str, material: str) -> Triangles:
        node = next(n for n in self.document["nodes"] if n["name"] == shape)
        for primitive in self.document["meshes"][node["mesh"]]["primitives"]:
            found = self.document["materials"][primitive["material"]]
            if found["name"] != material:
                continue
            attributes = primitive["attributes"]
            base = found["pbrMetallicRoughness"]["baseColorTexture"]
            uv = self.accessor(attributes[f"TEXCOORD_{base.get('texCoord', 0)}"])
            place = base.get("extensions", {}).get("KHR_texture_transform")
            if place:
                uv = uv * place.get("scale", [1, 1]) + place.get("offset", [0, 0])
            return Triangles(self.accessor(attributes["POSITION"]).astype(np.float64),
                             self.accessor(attributes["NORMAL"]).astype(np.float64),
                             np.asarray(uv, np.float64),
                             self.accessor(primitive["indices"]).reshape(-1, 3).astype(np.int64))
        raise SystemExit(f"{shape} has no material {material}")


def joined(parts: list[Triangles]) -> Triangles:
    base, index = 0, []
    for part in parts:
        index.append(part.index + base)
        base += len(part.position)
    return Triangles(np.concatenate([p.position for p in parts]),
                     np.concatenate([p.normal for p in parts]),
                     np.concatenate([p.uv for p in parts]), np.concatenate(index))


# --- Pictures ------------------------------------------------------------------------------------


def to_linear(srgb: np.ndarray) -> np.ndarray:
    return np.where(srgb <= 0.04045, srgb / 12.92, ((srgb + 0.055) / 1.055) ** 2.4)


def to_srgb(linear: np.ndarray) -> np.ndarray:
    return np.where(linear <= 0.0031308, linear * 12.92,
                    1.055 * np.maximum(linear, 1e-9) ** (1 / 2.4) - 0.055)


def to_bytes(unit: np.ndarray) -> np.ndarray:
    return np.clip(np.rint(unit * 255.0), 0, 255).astype(np.uint8)


def load(path: Path, mode: str, edge: int | None = None) -> np.ndarray:
    with Image.open(path) as image:
        pixels = np.asarray(image.convert(mode), np.float64) / 255.0
    if edge is not None and pixels.shape[0] != edge:
        factor = pixels.shape[0] // edge
        linear = to_linear(pixels) if mode == "RGB" else pixels
        linear = linear.reshape(edge, factor, edge, factor, -1).mean(axis=(1, 3))
        pixels = to_srgb(linear) if mode == "RGB" else linear[..., 0]
    return pixels


def dilated(colour: np.ndarray, solid: np.ndarray) -> np.ndarray:
    """`colour` with every empty texel given the colour of the solid ones about it, so that a mip
    or a filter never blends the background into a leaf's edge."""
    filled, weight = colour * solid[..., None], solid.astype(np.float64)
    result, known = filled.copy(), solid.copy()
    while not known.all() and min(filled.shape[:2]) > 1:
        rows, columns = filled.shape[0] // 2, filled.shape[1] // 2
        filled = filled.reshape(rows, 2, columns, 2, 3).sum(axis=(1, 3))
        weight = weight.reshape(rows, 2, columns, 2).sum(axis=(1, 3))
        scale = colour.shape[0] // rows
        coarse = filled / np.maximum(weight, 1e-9)[..., None]
        up = coarse.repeat(scale, 0).repeat(scale, 1)
        fresh = (weight > 0).repeat(scale, 0).repeat(scale, 1) & ~known
        result[fresh] = up[fresh]
        known |= fresh
    return result


@dataclass
class View:
    """An orthographic camera: `right` and `up` span the picture and `toward` points at the eye."""

    centre: np.ndarray
    right: np.ndarray
    up: np.ndarray
    half: np.ndarray

    @property
    def toward(self) -> np.ndarray:
        return np.cross(self.right, self.up)


@dataclass
class Leaves:
    mesh: Triangles
    colour: np.ndarray
    alpha: np.ndarray


def photograph(leaves: Leaves, chosen: np.ndarray, view: View, width: int, height: int,
               random: np.random.Generator) -> tuple[np.ndarray, np.ndarray]:
    """The triangles `chosen`, photographed. (colour and coverage, normal and openness).

    Every triangle is sampled several times a texel of a supersampled picture and the nearest sample
    kept: a leaf of one texel and a trunk of a thousand go down one path.
    """
    mesh = leaves.mesh
    wide, high = width * SUPERSAMPLE, height * SUPERSAMPLE
    corners = mesh.position[mesh.index[chosen]] - view.centre
    x = (corners @ view.right / view.half[0] * 0.5 + 0.5) * wide
    y = (0.5 - corners @ view.up / view.half[1] * 0.5) * high
    depth = corners @ view.toward
    area = np.abs((x[:, 1] - x[:, 0]) * (y[:, 2] - y[:, 0])
                  - (x[:, 2] - x[:, 0]) * (y[:, 1] - y[:, 0])) * 0.5
    counts = np.minimum(np.ceil(area * 3.0) + 2, 60_000).astype(np.int64)
    which = np.repeat(np.arange(len(chosen)), counts)
    a, b = random.random(len(which)), random.random(len(which))
    over = a + b > 1.0
    a[over], b[over] = 1.0 - a[over], 1.0 - b[over]
    bary = np.stack([1.0 - a - b, a, b], axis=1)
    source = mesh.index[chosen][which]
    uv = (mesh.uv[source] * bary[..., None]).sum(axis=1)
    edge = leaves.alpha.shape[0]
    u = np.floor(uv[:, 0] * edge).astype(np.int64) % edge
    v = np.floor(uv[:, 1] * edge).astype(np.int64) % edge
    column = np.floor((x[which] * bary).sum(axis=1)).astype(np.int64)
    row = np.floor((y[which] * bary).sum(axis=1)).astype(np.int64)
    kept = ((leaves.alpha[v, u] > 0.5) & (column >= 0) & (column < wide) & (row >= 0)
            & (row < high))
    which, u, v, column, row = which[kept], u[kept], v[kept], column[kept], row[kept]
    far = (depth[which] * bary[kept]).sum(axis=1)
    order = np.argsort(far, kind="stable")
    cell = (row * wide + column)[order]
    colour = np.zeros((high * wide, 3))
    normal = np.zeros((high * wide, 3))
    nearest = np.full(high * wide, -np.inf)
    colour[cell] = leaves.colour[v[order], u[order]]
    facing = (mesh.normal[source[kept]] * bary[kept][..., None]).sum(axis=1)
    facing = np.stack([facing @ view.right, facing @ view.up, facing @ view.toward], axis=1)
    facing *= np.where(facing[:, 2:] < 0.0, -1.0, 1.0)
    normal[cell] = facing[order]
    nearest[cell] = far[order]
    solid = np.isfinite(nearest)
    # OPENNESS: how far behind the frontmost leaves of its neighbourhood a texel lies.
    front = nearest.reshape(high, wide)
    step = SUPERSAMPLE * 8
    padded = np.pad(front, ((0, -high % step), (0, -wide % step)), constant_values=-np.inf)
    blocks = padded.reshape(padded.shape[0] // step, step, -1, step).max(axis=(1, 3))
    hull = blocks.repeat(step, 0).repeat(step, 1)[:high, :wide]
    span = max(np.ptp(nearest[solid]) if solid.any() else 1.0, 1e-3)
    with np.errstate(invalid="ignore"):
        openness = np.where(np.isfinite(front), 1.0 - 0.75 * np.clip(
            (hull - front) / (0.5 * span), 0.0, 1.0), 0.0)

    def shrink(values: np.ndarray) -> np.ndarray:
        return values.reshape(height, SUPERSAMPLE, width, SUPERSAMPLE, -1).sum(axis=(1, 3))

    weight = shrink(solid.astype(np.float64))
    share = np.maximum(weight, 1e-9)
    picture = np.concatenate([shrink(colour) / share, weight / SUPERSAMPLE**2], axis=2)
    mean = shrink(normal) / share
    mean /= np.maximum(np.linalg.norm(mean, axis=2, keepdims=True), 1e-6)
    detail = np.concatenate([mean[..., :2], shrink(openness.reshape(-1)) / share], axis=2)
    return picture, detail


class Atlas:
    def __init__(self, width: int, height: int):
        self.colour = np.zeros((height, width, 4))
        self.detail = np.tile(np.array([0.0, 0.0, 1.0]), (height, width, 1))

    def put(self, x: int, y: int, picture: np.ndarray, detail: np.ndarray) -> np.ndarray:
        """The rectangle in texture coordinates: left, top, right, bottom."""
        high, wide = picture.shape[:2]
        alpha = picture[..., 3]
        solid = alpha > 0.2
        self.colour[y:y + high, x:x + wide, :3] = dilated(picture[..., :3], solid)
        self.colour[y:y + high, x:x + wide, 3] = np.clip(alpha * 1.25, 0.0, 1.0)
        spread = dilated(np.where(solid[..., None], detail, 0.0), solid)
        self.detail[y:y + high, x:x + wide] = spread
        # A border no filter reaches across.
        for edge in (np.s_[y, x:x + wide], np.s_[y + high - 1, x:x + wide],
                     np.s_[y:y + high, x], np.s_[y:y + high, x + wide - 1]):
            self.colour[edge][..., 3] = 0.0
        size = np.array([self.colour.shape[1], self.colour.shape[0]] * 2, np.float64)
        return np.array([x, y, x + wide, y + high]) / size

    def images(self) -> tuple[np.ndarray, np.ndarray]:
        colour = np.concatenate([to_srgb(self.colour[..., :3]), self.colour[..., 3:]], axis=2)
        detail = self.detail.copy()
        detail[..., :2] = detail[..., :2] * 0.5 + 0.5
        return to_bytes(colour), to_bytes(detail)


# --- Meshes --------------------------------------------------------------------------------------


@dataclass
class Mesh:
    position: list = field(default_factory=list)
    normal: list = field(default_factory=list)
    uv: list = field(default_factory=list)
    #: Height and distance from the axis as fractions, openness to the sky, wind phase.
    place: list = field(default_factory=list)
    index: list = field(default_factory=list)
    count: int = 0

    def add(self, position, normal, uv, place, index) -> None:
        self.position.append(np.asarray(position, np.float64))
        self.normal.append(np.asarray(normal, np.float64))
        self.uv.append(np.asarray(uv, np.float64))
        self.place.append(np.asarray(place, np.float64))
        self.index.append(np.asarray(index, np.int64) + self.count)
        self.count += len(position)


def components(mesh: Triangles) -> np.ndarray:
    """A piece number a triangle: triangles are one piece when they share a position."""
    _, welded = np.unique(np.round(mesh.position, 5), axis=0, return_inverse=True)
    corners = welded.reshape(-1)[mesh.index]
    size = int(corners.max()) + 1
    edges = coo_matrix((np.ones(2 * len(corners)),
                        (np.concatenate([corners[:, 0], corners[:, 1]]),
                         np.concatenate([corners[:, 1], corners[:, 2]]))), shape=(size, size))
    _, label = connected_components(edges, directed=False)
    return np.unique(label[corners[:, 0]], return_inverse=True)[1].reshape(-1)


def largest_pieces(mesh: Triangles, count: int) -> Triangles:
    piece = components(mesh)
    corners = mesh.position[mesh.index]
    area = np.linalg.norm(np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0]),
                          axis=1)
    total = np.bincount(piece, weights=area)
    kept = np.argsort(-total, kind="stable")[:count]
    return Triangles(mesh.position, mesh.normal, mesh.uv, mesh.index[np.isin(piece, kept)])


class Collapser:
    """Edge collapse to a triangle budget, by quadric error, always onto an existing vertex.

    Texture seams survive: a vertex's texture coordinates move to the ones its neighbour has in the
    same triangle, and an edge that offers no such pair for every one of them does not collapse.
    """

    def __init__(self, mesh: Triangles):
        used, index = np.unique(mesh.index, return_inverse=True)
        index = index.reshape(-1, 3)
        self.position, welded = np.unique(np.round(mesh.position[used], 5), axis=0,
                                          return_inverse=True)
        welded = welded.reshape(-1)
        self.uv, self.normal = mesh.uv[used], mesh.normal[used]
        self.point = welded
        keep = np.array([len({welded[a], welded[b], welded[c]}) == 3 for a, b, c in index])
        self.faces = {number: tuple(int(v) for v in face)
                      for number, face in enumerate(index[keep])}
        self.around: list[set[int]] = [set() for _ in self.position]
        self.quadric = np.zeros((len(self.position), 4, 4))
        for number, face in self.faces.items():
            points = [int(welded[v]) for v in face]
            a, b, c = self.position[points]
            normal = np.cross(b - a, c - a)
            length = np.linalg.norm(normal)
            plane = np.append(normal, -normal @ a) / max(length, 1e-12)
            for point in points:
                self.around[point].add(number)
                self.quadric[point] += np.outer(plane, plane) * length
        self.heap: list[tuple[float, int, int, int, int]] = []
        self.version = [0] * len(self.position)
        for point in range(len(self.position)):
            self.offer(point)

    def points(self, number: int) -> list[int]:
        return [int(self.point[v]) for v in self.faces[number]]

    def neighbours(self, point: int) -> set[int]:
        return {p for number in self.around[point] for p in self.points(number)} - {point}

    def cost(self, source: int, target: int) -> float:
        place = np.append(self.position[target], 1.0)
        error = place @ (self.quadric[source] + self.quadric[target]) @ place
        length = np.linalg.norm(self.position[source] - self.position[target])
        return float(max(error, 0.0) + 1e-6 * length**3)

    def offer(self, point: int) -> None:
        for other in self.neighbours(point):
            heapq.heappush(self.heap, (self.cost(point, other), point, other, self.version[point],
                                       self.version[other]))

    def wedges(self, source: int, target: int) -> dict[int, int] | None:
        """Where each of `source`'s vertices goes, or None when one has nowhere."""
        moved: dict[int, int] = {}
        for number in self.around[source]:
            face = self.faces[number]
            points = self.points(number)
            if target in points:
                moved[face[points.index(source)]] = face[points.index(target)]
        own = {self.faces[n][self.points(n).index(source)] for n in self.around[source]}
        return moved if own <= moved.keys() else None

    def flips(self, source: int, target: int) -> bool:
        for number in self.around[source]:
            points = self.points(number)
            if target in points:
                continue
            before = self.position[points]
            after = self.position[[target if p == source else p for p in points]]
            old = np.cross(before[1] - before[0], before[2] - before[0])
            new = np.cross(after[1] - after[0], after[2] - after[0])
            if old @ new <= 0.2 * np.linalg.norm(old) * np.linalg.norm(new):
                return True
        return False

    def run(self, budget: int) -> None:
        while len(self.faces) > budget and self.heap:
            _, source, target, was, then = heapq.heappop(self.heap)
            if self.version[source] != was or self.version[target] != then:
                continue
            moved = self.wedges(source, target)
            if moved is None or self.flips(source, target):
                continue
            for number in list(self.around[source]):
                points = self.points(number)
                if target in points:
                    for point in points:
                        self.around[point].discard(number)
                    del self.faces[number]
                    continue
                self.faces[number] = tuple(moved.get(v, v) for v in self.faces[number])
                self.around[target].add(number)
            self.around[source].clear()
            self.quadric[target] += self.quadric[source]
            self.version[source] += 1
            self.version[target] += 1
            self.offer(target)
            for other in self.neighbours(target):
                heapq.heappush(self.heap, (self.cost(other, target), other, target,
                                           self.version[other], self.version[target]))

    def result(self) -> Triangles:
        faces = np.array(list(self.faces.values()), np.int64).reshape(-1, 3)
        used, index = np.unique(faces, return_inverse=True)
        return Triangles(self.position[self.point[used]], self.normal[used], self.uv[used],
                         index.reshape(-1, 3))


@dataclass
class Frame:
    """The plant's own proportions, which a vertex's place on it is a fraction of."""

    axis: np.ndarray
    height: float
    radius: float
    crown: np.ndarray
    extent: np.ndarray

    def place(self, position: np.ndarray, phase: np.ndarray) -> np.ndarray:
        height = np.clip(position[:, 1] / self.height, 0.0, 1.0)
        radial = np.clip(np.hypot(position[:, 0] - self.axis[0], position[:, 2] - self.axis[1])
                         / self.radius, 0.0, 1.0)
        depth = np.linalg.norm((position - self.crown) / self.extent, axis=1)
        openness = 0.25 + 0.75 * np.clip((depth - 0.2) / 0.8, 0.0, 1.0) ** 1.5
        return np.stack([height, radial, openness, phase], axis=1)

    def outward(self, position: np.ndarray) -> np.ndarray:
        """The normal of the crown a leaf there belongs to: what makes a thousand flat cards shade
        as one round mass."""
        away = (position - self.crown) / self.extent**2
        away[:, 1] += 0.35 / self.extent[1]
        return away / np.maximum(np.linalg.norm(away, axis=1, keepdims=True), 1e-9)


def frame_of(leaves: np.ndarray, everything: np.ndarray) -> Frame:
    low, high = np.percentile(leaves, 1, axis=0), np.percentile(leaves, 99, axis=0)
    centre = (low + high) * 0.5
    axis = centre[[0, 2]]
    radius = np.percentile(np.hypot(leaves[:, 0] - axis[0], leaves[:, 2] - axis[1]), 99)
    return Frame(axis, float(everything[:, 1].max()), float(radius), centre,
                 np.maximum((high - low) * 0.5, 0.05))


@dataclass
class Cluster:
    centre: np.ndarray
    #: Along the spray away from the stem, across it, and out of its plane.
    axes: np.ndarray
    half: np.ndarray
    members: np.ndarray


def clusters_of(mesh: Triangles, pieces: np.ndarray, count: int, frame: Frame,
                random: np.random.Generator) -> list[Cluster]:
    corners = mesh.position[mesh.index].mean(axis=1)
    sizes = np.bincount(pieces)
    middle = np.stack([np.bincount(pieces, corners[:, k]) / sizes for k in range(3)], axis=1)
    _, label = kmeans2(middle, middle[random.choice(len(middle), count, replace=False)], iter=12,
                       minit="matrix", missing="warn")
    of_triangle = label[pieces]
    order = np.argsort(of_triangle, kind="stable")
    bounds = np.searchsorted(of_triangle[order], np.arange(count + 1))
    out = []
    for number in range(count):
        members = order[bounds[number]:bounds[number + 1]]
        if len(members) < 2:
            continue
        points = mesh.position[mesh.index[members]].reshape(-1, 3)
        centre = points.mean(axis=0)
        _, vectors = np.linalg.eigh(np.cov((points - centre).T))
        along, across = vectors[:, 2], vectors[:, 1]
        away = np.array([centre[0] - frame.axis[0], 0.0, centre[2] - frame.axis[1]])
        away[1] = 0.3 * np.linalg.norm(away)
        if along @ away < 0.0:
            along = -along
        out_of = np.cross(along, across)
        if out_of[1] < 0.0:
            across, out_of = -across, -out_of
        axes = np.stack([along, across, out_of])
        local = (points - centre) @ axes.T
        low, high = np.percentile(local, 1, axis=0), np.percentile(local, 99, axis=0)
        out.append(Cluster(centre + ((low + high) * 0.5) @ axes, axes,
                           np.maximum((high - low) * 0.5, 0.01), members))
    return out


def typical(mesh: Triangles, clusters: list[Cluster]) -> list[Cluster]:
    """SPRAYS of them to photograph: the leafiest for their size, over the shapes they come in."""
    corners = mesh.position[mesh.index]
    area = np.linalg.norm(np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0]),
                          axis=1)
    cover = [area[c.members].sum() / (c.half[0] * c.half[1]) for c in clusters]
    good = [clusters[at] for at in np.argsort(cover, kind="stable")[-max(len(cover) // 4, SPRAYS):]]
    good.sort(key=lambda c: c.half[1] / c.half[0])
    picks = np.linspace(0.05, 0.95, SPRAYS) * (len(good) - 1)
    return [good[int(round(p))] for p in picks]


def add_cards(mesh: Mesh, clusters: list[Cluster], aspects: np.ndarray, tiles: list[np.ndarray],
              frame: Frame, overshoot: float, random: np.random.Generator) -> None:
    """Two crossed cards a cluster, each a spray of about its shape."""
    for cluster in clusters:
        phase = random.random()
        along, across, out_of = cluster.axes
        for turned in (False, True):
            side, half_side = (out_of, cluster.half[2]) if turned else (across, cluster.half[1])
            half_side = max(half_side, 0.45 * cluster.half[1])
            distance = np.abs(aspects - half_side / cluster.half[0])
            tile = tiles[int(random.choice(np.argsort(distance)[:3]))]
            reach = cluster.half[0] * overshoot * along
            spread = half_side * overshoot * side * (1.0 if random.random() < 0.5 else -1.0)
            corners = np.stack([cluster.centre - reach - spread, cluster.centre + reach - spread,
                                cluster.centre + reach + spread, cluster.centre - reach + spread])
            left, top, right, bottom = tile
            uv = np.array([[left, bottom], [right, bottom], [right, top], [left, top]])
            mesh.add(corners, frame.outward(corners), uv,
                     frame.place(corners, np.full(4, phase)), [[0, 1, 2], [0, 2, 3]])


def add_impostor(mesh: Mesh, views: list[tuple[View, np.ndarray]], frame: Frame) -> None:
    """The whole plant as crossed cards, each cut in three up its height so the sway bends it."""
    for view, (left, top, right, bottom) in views:
        rows = 4
        corners, uv = [], []
        for row in range(rows):
            t = row / (rows - 1)
            for side in (-1.0, 1.0):
                corners.append(view.centre + side * view.half[0] * view.right
                               + (2.0 * t - 1.0) * view.half[1] * view.up)
                uv.append([left if side < 0 else right, bottom + (top - bottom) * t])
        index = []
        for row in range(rows - 1):
            base = row * 2
            index += [[base, base + 1, base + 3], [base, base + 3, base + 2]]
        corners = np.array(corners)
        place = frame.place(corners, np.zeros(len(corners)))
        place[:, 2] = 1.0  # The photograph has its own openness.
        mesh.add(corners, frame.outward(corners), uv, place, index)


# --- One species ---------------------------------------------------------------------------------


def side_views(position: np.ndarray, count: int) -> list[View]:
    low, high = np.percentile(position, 0.05, axis=0), np.percentile(position, 99.95, axis=0)
    centre = (low + high) * 0.5
    views = []
    for number in range(count):
        angle = np.pi * number / count
        right = np.array([np.cos(angle), 0.0, -np.sin(angle)])
        reach = np.percentile(np.abs((position - centre) @ right), 99.9)
        views.append(View(centre, right, np.array([0.0, 1.0, 0.0]),
                          np.array([reach, (high[1] - low[1]) * 0.5]) * 1.03))
    return views


@dataclass
class Plant:
    """What a species becomes: `levels[shape][level]` maps a material to its mesh."""

    levels: list[list[dict[str, Mesh]]]
    heights: list[float]
    images: dict[str, np.ndarray]


def wood_mesh(source: Triangles, frame: Frame) -> Mesh:
    mesh = Mesh()
    mesh.add(source.position, source.normal, source.uv,
             frame.place(source.position, np.zeros(len(source.position))), source.index)
    return mesh


class Maker:
    """One species on its way from the original to a `Plant`.

    Every draw from `random` changes what follows it, so the order of the steps is the content's.
    """

    def __init__(self, name: str, species: Species, folder: Path, fetch: bool,
                 pins: dict[str, str]):
        self.species = species
        self.random = np.random.default_rng(
            int.from_bytes(hashlib.sha256(name.encode()).digest()[:4]))
        self.model = Model(folder, species.asset, fetch, pins)

        def texture(file: str, mode: str, edge: int | None = None) -> np.ndarray:
            return load(original(folder, species.asset, f"textures/{file}", fetch, pins), mode,
                        edge)

        self.colour = to_linear(texture(species.leaf_texture, "RGB"))
        self.alpha = texture(species.alpha, "L")
        # What a photograph of the whole plant shows: the leaves, then each wood under its texture.
        self.pictures = [(self.colour, self.alpha)]
        for wood in species.wood:
            bark = to_linear(texture(wood.texture, "RGB"))
            self.pictures.append((bark, np.ones(bark.shape[:2])))
        self.images = {wood.name: to_bytes(texture(wood.texture, "RGB", wood.edge))
                       for wood in species.wood}
        self.atlas = Atlas(1024, 512 if species.keep_mesh else 1024)
        if species.keep_mesh:
            self.keep_leaf_texture()
        self.sprays: tuple[np.ndarray, list[np.ndarray]] | None = None

    def keep_leaf_texture(self) -> None:
        half = self.colour.reshape(512, 2, 512, 2, 3).mean(axis=(1, 3))
        cover = self.alpha.reshape(512, 2, 512, 2).mean(axis=(1, 3))
        flat = np.concatenate([np.zeros((512, 512, 2)), np.ones((512, 512, 1))], axis=2)
        self.atlas.put(0, 0, np.concatenate([half, cover[..., None]], axis=2), flat)

    def make(self) -> Plant:
        levels, heights = [], []
        for number, shape in enumerate(self.species.shapes):
            foliage = joined([self.model.triangles(shape, material)
                              for material in self.species.foliage])
            wood = [self.model.triangles(shape, w.source) for w in self.species.wood]
            everything = np.concatenate([p.position for p in [foliage, *wood]])
            frame = frame_of(foliage.position, everything)
            near = ([self.kept_level(foliage, frame)] if self.species.keep_mesh
                    else self.card_levels(foliage, wood, frame))
            far = self.impostor(number, [foliage, *wood], side_views(everything, 2), frame)
            heights.append(frame.height)
            levels.append([*near, {"leaf": far}])
        self.images["leaf"], self.images["detail"] = self.atlas.images()
        return Plant(levels, heights, self.images)

    def kept_level(self, foliage: Triangles, frame: Frame) -> dict[str, Mesh]:
        """The source's own fronds, each with a wind phase of its own."""
        fronds = Mesh()
        stem = components(foliage)
        phase = self.random.random(stem.max() + 1)
        of_vertex = np.zeros(len(foliage.position))
        of_vertex[foliage.index.reshape(-1)] = phase[np.repeat(stem, 3)]
        fronds.add(foliage.position, foliage.normal, foliage.uv * [0.5, 1.0],
                   frame.place(foliage.position, of_vertex), foliage.index)
        return {"leaf": fronds}

    def card_levels(self, foliage: Triangles, wood: list[Triangles],
                    frame: Frame) -> list[dict[str, Mesh]]:
        species = self.species
        pieces = components(foliage)
        gathered = [clusters_of(foliage, pieces, count, frame, self.random)
                    for count in species.clusters]
        if self.sprays is None:
            # Of the larger clusters, so that a card near the eye is as leafy as one far off.
            self.sprays = self.photograph_sprays(foliage, gathered[1])
        levels = []
        for level, clusters in enumerate(gathered):
            cards = Mesh()
            add_cards(cards, clusters, *self.sprays, frame, species.overshoot, self.random)
            parts = {"leaf": cards}
            for source, declared in zip(wood, species.wood):
                collapser = Collapser(largest_pieces(source, declared.pieces[level]))
                collapser.run(declared.budget[level])
                parts[declared.name] = wood_mesh(collapser.result(), frame)
            levels.append(parts)
        return levels

    def photograph_sprays(self, foliage: Triangles,
                          clusters: list[Cluster]) -> tuple[np.ndarray, list[np.ndarray]]:
        leaves = Leaves(foliage, self.colour, self.alpha)
        tiles, aspects = [], []
        for tile, spray in enumerate(typical(foliage, clusters)):
            view = View(spray.centre, spray.axes[0], spray.axes[1],
                        spray.half[:2] * self.species.overshoot)
            picture = photograph(leaves, spray.members, view, SPRAY, SPRAY, self.random)
            tiles.append(self.atlas.put((tile % 4) * SPRAY, (tile // 4) * SPRAY, *picture))
            aspects.append(spray.half[1] / spray.half[0])
        return np.array(aspects), tiles

    def impostor(self, number: int, meshes: list[Triangles], sides: list[View],
                 frame: Frame) -> Mesh:
        """The whole plant photographed from its sides, on crossed cards."""
        keep = self.species.keep_mesh
        views = []
        for side, view in enumerate(sides):
            layers = [photograph(Leaves(mesh, *picture), np.arange(len(mesh.index)), view, 256,
                                 256 if keep else 512, self.random)
                      for mesh, picture in zip(meshes, self.pictures)]
            slot = number * 2 + side
            corner = (512 + (slot % 2) * 256, (slot // 2) * 256) if keep else (slot * 256, 512)
            views.append((view, self.atlas.put(*corner, *composite(layers))))
        far = Mesh()
        add_impostor(far, views, frame)
        return far


def composite(layers: list[tuple[np.ndarray, np.ndarray]]) -> tuple[np.ndarray, np.ndarray]:
    """Photographs over one another: the wood shows where the leaves leave a gap."""
    picture, detail = layers[0]
    for under, under_detail in layers[1:]:
        gap = np.clip(1.0 - picture[..., 3:], 0.0, 1.0) * under[..., 3:]
        total = np.maximum(picture[..., 3:] + gap, 1e-9)
        mixed = (picture[..., :3] * picture[..., 3:] + under[..., :3] * gap) / total
        detail = (detail * picture[..., 3:] + under_detail * gap) / total
        picture = np.concatenate([mixed, np.clip(total, 0.0, 1.0)], axis=2)
    return picture, detail


# --- The file ------------------------------------------------------------------------------------


def encode(plant: Plant, materials: list[str]) -> bytes:
    """`.plant`, little-endian: samples/14-third-person/plants/plant_set.h has the layout."""
    out = [MAGIC, struct.pack("<II", len(materials), len(plant.levels))]
    for name in materials:
        out.append(struct.pack("<16s", name.encode()))
    vertices: list[bytes] = []
    indices: list[np.ndarray] = []
    parts, vertex_total, index_total = [], 0, 0
    shapes = []
    for levels, height in zip(plant.levels, plant.heights):
        shapes.append(struct.pack("<fI", height, len(levels)))
        for level in levels:
            shapes.append(struct.pack("<I", len(level)))
            for material, mesh in level.items():
                position, normal = np.concatenate(mesh.position), np.concatenate(mesh.normal)
                uv, place = np.concatenate(mesh.uv), np.concatenate(mesh.place)
                index = np.concatenate(mesh.index).reshape(-1)
                normal = normal / np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-9)
                record = np.zeros(len(position), np.dtype([
                    ("position", "<f4", 3), ("uv", "<f4", 2), ("normal", "<i2", 3), ("pad", "<i2"),
                    ("place", "<u2", 4)]))
                record["position"], record["uv"] = position, uv
                record["normal"] = np.rint(np.clip(normal, -1, 1) * 32767)
                record["place"] = np.rint(np.clip(place, 0, 1) * 65535)
                shapes.append(struct.pack("<IIIII", materials.index(material), vertex_total,
                                          len(position), index_total, len(index)))
                vertices.append(record.tobytes())
                indices.append(index)
                vertex_total += len(position)
                index_total += len(index)
                parts.append(material)
    out += shapes
    out.append(struct.pack("<II", vertex_total, index_total))
    out += vertices
    out.append(np.concatenate(indices).astype("<u4").tobytes())
    return b"".join(out)


def same_image(path: Path, pixels: np.ndarray) -> bool:
    if not path.exists():
        return False
    with Image.open(path) as image:
        found = np.asarray(image).astype(int)
    # One step of eight bits apart is another numpy's rounding.
    return found.shape == pixels.shape and int(np.abs(found - pixels).max()) <= 1


def report(name: str, species: Species, plant: Plant) -> None:
    for shape, levels in zip(species.shapes, plant.levels):
        counts = [sum(len(np.concatenate(m.index)) for m in level.values()) for level in levels]
        print(f"{name}: {shape} triangles a level {counts}")


def differences(name: str, data: bytes, images: dict[str, np.ndarray]) -> list[str]:
    """The committed files that are not these."""
    mesh = OUT / f"{name}.plant"
    wrong = [] if mesh.exists() and mesh.read_bytes() == data else [mesh.name]
    paths = {OUT / f"{name}_{kind}.png": pixels for kind, pixels in images.items()}
    return wrong + [path.name for path, pixels in paths.items() if not same_image(path, pixels)]


def write(name: str, data: bytes, images: dict[str, np.ndarray]) -> None:
    (OUT / f"{name}.plant").write_bytes(data)
    for kind, pixels in images.items():
        Image.fromarray(pixels).save(OUT / f"{name}_{kind}.png", optimize=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--originals", type=Path, required=True)
    parser.add_argument("--fetch", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--only", choices=sorted(SPECIES))
    args = parser.parse_args()
    pins = json.loads(DIGESTS.read_text())["sha256"]
    wrong = []
    for name in [args.only] if args.only else SPECIES:
        species = SPECIES[name]
        plant = Maker(name, species, args.originals, args.fetch, pins).make()
        report(name, species, plant)
        data = encode(plant, ["leaf", *(wood.name for wood in species.wood)])
        if args.check:
            wrong += differences(name, data, plant.images)
        else:
            write(name, data, plant.images)
    for name in wrong:
        print(f"{name} is not what the originals make", file=sys.stderr)
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
