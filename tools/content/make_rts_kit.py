#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The models of samples/12-rts that nobody drew: what there is to gather and to carry, scaffolds and an arrow.

    python3 tools/content/make_rts_kit.py            write them
    python3 tools/content/make_rts_kit.py --check    compare them with what is committed

Its units and buildings are tools/content/make_rts_models.py's.

Every model is boxes, cylinders and broken stones, put together here, over two small images made here too.
Metres, +Y up, and the ground at y = 0. Each colour is one material, and each file one mesh.

It needs numpy and Pillow, and a build does not run it.
"""

from __future__ import annotations

import argparse
import io
import json
import struct
import sys
from collections.abc import Callable
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "samples" / "12-rts" / "project" / "models"
EDGE = 256


# --- Images ------------------------------------------------------------------------------------------


def noise(rng: np.random.Generator, across: int, down: int) -> np.ndarray:
    """Smooth noise from 0 to 1 that repeats at the edges, `across` by `down` cells."""
    cells = rng.random((down, across))
    x, y = np.arange(EDGE) * across / EDGE, np.arange(EDGE) * down / EDGE
    column, row = x.astype(int), y.astype(int)
    fx, fy = ((t - t.astype(int)) for t in (x, y))
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)

    def at(dy: int, dx: int) -> np.ndarray:
        return cells[np.ix_((row + dy) % down, (column + dx) % across)]

    top = at(0, 0) * (1 - fx) + at(0, 1) * fx
    bottom = at(1, 0) * (1 - fx) + at(1, 1) * fx
    return top * (1 - fy)[:, None] + bottom * fy[:, None]


def planks(rng: np.random.Generator) -> np.ndarray:
    """Four boards that run across the image."""
    grain = 0.55 * noise(rng, 4, 64) + 0.45 * noise(rng, 8, 128)
    board = np.arange(EDGE) * 4 // EDGE
    seam = np.arange(EDGE) % (EDGE // 4) < 4
    shade = 0.62 + 0.3 * grain + np.array([0.0, 0.07, -0.05, 0.03])[board][:, None]
    return np.where(seam[:, None], 0.3, shade)


def crags(rng: np.random.Generator) -> np.ndarray:
    return 0.55 + 0.25 * noise(rng, 6, 6) + 0.2 * noise(rng, 40, 40)


IMAGES: dict[str, Callable[[np.random.Generator], np.ndarray]] = {
    "planks": planks, "crags": crags}


def png(name: str) -> bytes:
    grey = IMAGES[name](np.random.default_rng(sorted(IMAGES).index(name) + 12))
    pixels = (np.clip(grey, 0, 1) * 255 + 0.5).astype(np.uint8)
    out = io.BytesIO()
    Image.fromarray(np.repeat(pixels[:, :, None], 3, axis=2)).save(out, "PNG", optimize=True)
    return out.getvalue()


#: Linear colour, roughness, how much a metal, and the image it is multiplied with.
MATERIALS: dict[str, tuple[tuple[float, float, float], float, float, str | None]] = {
    "boards": ((0.55, 0.36, 0.19), 0.85, 0.0, "planks"),
    "dark": ((0.025, 0.02, 0.018), 0.9, 0.0, None),
    "rock": ((0.36, 0.33, 0.3), 0.95, 0.0, "crags"),
    "gold": ((1.0, 0.62, 0.1), 0.35, 0.6, None),
    "bark": ((0.2, 0.12, 0.07), 0.95, 0.0, "crags"),
    "cut": ((0.78, 0.55, 0.3), 0.8, 0.0, None),
    "sack": ((0.5, 0.4, 0.24), 0.95, 0.0, None),
    "straw": ((0.82, 0.6, 0.22), 0.9, 0.0, "planks"),
    "feather": ((0.9, 0.88, 0.8), 0.9, 0.0, None),
    "refused": ((0.85, 0.05, 0.03), 0.8, 0.0, None),
}
#: What shines by itself, so that it reads the same in shadow, and how brightly.
SHINES = {"refused": 0.35, "feather": 0.3}
#: Metres an image covers.
REPEAT = {"planks": 1.6, "crags": 1.5}


# --- Shapes ------------------------------------------------------------------------------------------


def turn(about: str, degrees: float) -> np.ndarray:
    c, s = np.cos(np.radians(degrees)), np.sin(np.radians(degrees))
    return np.array({"x": [[1, 0, 0], [0, c, -s], [0, s, c]], "y": [[c, 0, s], [0, 1, 0], [-s, 0, c]],
                     "z": [[c, -s, 0], [s, c, 0], [0, 0, 1]]}[about])


class Kit:
    """One model: flat faces, sorted by material."""

    def __init__(self) -> None:
        self.parts: dict[str, list[tuple[np.ndarray, np.ndarray, np.ndarray]]] = {}

    def face(self, material: str, corners: list, along: np.ndarray | None = None) -> None:
        """A convex face, its corners anticlockwise from outside. Its image runs along `along`, or level."""
        points = np.array(corners, float)
        normal = np.cross(points[1] - points[0], points[2] - points[0])
        length = np.linalg.norm(normal)
        if length < 1e-9:
            return
        normal /= length
        right = np.cross([0.0, 1.0, 0.0], normal) if along is None else np.array(along, float)
        if np.linalg.norm(right) < 0.05:
            right = np.array([1.0, 0.0, 0.0])
        right /= np.linalg.norm(right)
        up = np.cross(normal, right)
        repeat = REPEAT.get(MATERIALS[material][3] or "", 1.0)
        uv = np.stack([points @ right, -(points @ up)], axis=1) / repeat
        fan = [(0, k, k + 1) for k in range(1, len(points) - 1)]
        index = np.array(fan).reshape(-1)
        self.parts.setdefault(material, []).append(
            (points[index], np.repeat(normal[None], len(index), axis=0), uv[index]))

    def box(self, material: str, low: tuple, high: tuple, about: np.ndarray | None = None) -> None:
        """From `low` to `high`, turned by `about` round its middle. Its image runs along its longest side."""
        a, b = np.array(low, float), np.array(high, float)
        middle, half = (a + b) / 2, (b - a) / 2
        spin = np.eye(3) if about is None else about
        longest = int(np.argmax(half))
        for axis in range(3):
            u, v = (axis + 1) % 3, (axis + 2) % 3
            for side in (-1, 1):
                corners = []
                for du, dv in ((-1, -1), (1, -1), (1, 1), (-1, 1))[::side]:
                    corner = np.zeros(3)
                    corner[axis], corner[u], corner[v] = side * half[axis], du * half[u], dv * half[v]
                    corners.append(middle + spin @ corner)
                grain = None
                if MATERIALS[material][3] == "planks" and axis != longest:
                    grain = spin @ np.eye(3)[longest]
                self.face(material, corners, grain)

    def rod(self, side: str, end: str, start: tuple, stop: tuple, radius: float, tip: float | None = None,
            sides: int = 10) -> None:
        """A round bar from `start` to `stop`, `tip` thick there."""
        a, b = np.array(start, float), np.array(stop, float)
        way = (b - a) / np.linalg.norm(b - a)
        across = np.cross(way, [0.0, 1.0, 0.0] if abs(way[1]) < 0.9 else [1.0, 0.0, 0.0])
        across /= np.linalg.norm(across)
        other = np.cross(way, across)
        angles = np.arange(sides) * 2 * np.pi / sides
        ring = np.cos(angles)[:, None] * across + np.sin(angles)[:, None] * other
        low, high = a + ring * radius, b + ring * (radius if tip is None else tip)
        for k in range(sides):
            n = (k + 1) % sides
            self.face(side, [low[k], low[n], high[n], high[k]], way)
        self.face(end, list(low[::-1]))
        self.face(end, list(high))

    def stone(self, material: str, at: tuple, size: tuple, seed: int, sides: int = 9) -> None:
        """A broken stone: a ball of `sides` sides, each point of it pushed in by chance."""
        rng = np.random.default_rng(seed)
        rings = 4
        points = np.zeros((rings + 1, sides, 3))
        for ring in range(rings + 1):
            height = np.pi * ring / rings
            push = rng.uniform(0.78, 1.0, sides) if 0 < ring < rings else np.full(sides, rng.uniform(0.85, 1))
            around = np.arange(sides) * 2 * np.pi / sides + rng.uniform(-0.2, 0.2) * (0 < ring < rings)
            points[ring] = np.stack([np.sin(height) * np.cos(around), np.cos(height) * np.ones(sides),
                                     np.sin(height) * np.sin(around)], axis=1) * push[:, None]
        points = points * np.array(size) + np.array(at)
        for ring in range(rings):
            for k in range(sides):
                n = (k + 1) % sides
                a, b, c, d = points[ring, k], points[ring, n], points[ring + 1, n], points[ring + 1, k]
                self.face(material, [a, b, c])
                self.face(material, [a, c, d])


# --- Models ------------------------------------------------------------------------------------------


def scaffold(width: float, depth: float, height: float) -> Kit:
    """Poles, rails and boards round a building of that size as it rises."""
    kit = Kit()
    x, z = width / 2, depth / 2
    along = np.linspace(-x, x, 4)
    aside = np.linspace(-z, z, 3)
    for px, pz in [(px, s * z) for px in along for s in (-1, 1)] + [(s * x, pz) for pz in aside[1:-1] for s in (-1, 1)]:
        kit.rod("cut", "cut", (px, -1.2, pz), (px, height + 0.4, pz), 0.07, sides=6)
    for y in np.arange(1.2, height + 0.1, 1.3):
        for s in (-1, 1):
            kit.rod("cut", "cut", (-x - 0.3, y, s * z), (x + 0.3, y, s * z), 0.055, sides=6)
            kit.rod("cut", "cut", (s * x, y, -z - 0.3), (s * x, y, z + 0.3), 0.055, sides=6)
            kit.box("boards", (-x, y + 0.05, s * (z - 0.25) - 0.22), (x, y + 0.11, s * (z - 0.25) + 0.22))
    for s in (-1, 1):
        kit.rod("cut", "cut", (-x, 0.1, s * z), (-x / 3, height, s * z), 0.05, sides=6)
        kit.rod("cut", "cut", (x, 0.1, s * z), (x / 3, height, s * z), 0.05, sides=6)
    return kit


def gold() -> Kit:
    """A vein of gold in broken rock, 3.4 metres across."""
    kit = Kit()
    for k, (at, size) in enumerate((((0.1, 0.35, -0.3), (1.15, 1.35, 1.0)), ((-0.95, 0.2, 0.25), (0.8, 0.85, 0.75)),
                                    ((0.95, 0.15, 0.45), (0.8, 0.7, 0.7)), ((-0.1, 0.05, 0.95), (0.75, 0.5, 0.6)),
                                    ((0.85, 0.2, -0.85), (0.65, 0.75, 0.6)), ((-0.8, 0.1, -0.85), (0.65, 0.6, 0.6)))):
        kit.stone("rock", at, size, 60 + k)
    for k, (at, size) in enumerate((((0.35, 1.25, 0.25), 0.36), ((-0.4, 1.05, 0.35), 0.3), ((0.9, 0.7, 0.75), 0.3),
                                    ((-1.05, 0.85, 0.6), 0.27), ((0.0, 0.5, 1.3), 0.26), ((-0.2, 1.5, -0.45), 0.28),
                                    ((1.15, 0.8, -0.6), 0.25), ((-1.0, 0.6, -0.7), 0.24), ((0.6, 0.35, 1.05), 0.2),
                                    ((-0.65, 0.4, 1.0), 0.22))):
        kit.stone("gold", at, (size, size * 1.15, size), 80 + k, sides=6)
    return kit


def timber() -> Kit:
    """Felled trunks in a pile, 3.6 by 2.4 metres, held by a stake on either side."""
    kit = Kit()
    rng = np.random.default_rng(7)
    for row, count in enumerate((4, 3, 2)):
        for k in range(count):
            z = (k - (count - 1) / 2) * 0.56
            y = 0.27 + row * 0.47
            slip = rng.uniform(-0.15, 0.15)
            kit.rod("bark", "cut", (-1.65 + slip, y, z), (1.65 + slip, y + rng.uniform(-0.02, 0.02), z),
                    0.28 + rng.uniform(-0.03, 0.01), 0.25)
    for x in (-1.0, 1.0):
        for z in (-1.16, 1.16):
            kit.rod("bark", "cut", (x, -0.3, z), (x, 1.05, z * 1.02), 0.07, sides=6)
    kit.rod("bark", "cut", (0.2, 0.12, 1.45), (1.5, 0.12, 1.6), 0.12, 0.09, sides=8)
    return kit


def arrow() -> Kit:
    """An arrow that flies toward -Z: three times as thick as one is, to be seen from as high as the game is."""
    kit = Kit()
    kit.rod("straw", "straw", (0, 0, 0.8), (0, 0, -0.7), 0.045, sides=5)
    kit.rod("dark", "dark", (0, 0, -0.7), (0, 0, -1.0), 0.1, 0.004, sides=5)
    kit.box("feather", (-0.15, -0.02, 0.4), (0.15, 0.02, 0.85))
    kit.box("feather", (-0.02, -0.15, 0.4), (0.02, 0.15, 0.85))
    return kit


def load_of_gold() -> Kit:
    """A sack on the back, open, with what is in it."""
    kit = Kit()
    kit.stone("sack", (0, 0.28, 0.36), (0.27, 0.34, 0.24), 90)
    for k, at in enumerate(((0.05, 0.58, 0.34), (-0.1, 0.55, 0.42), (0.06, 0.54, 0.46), (-0.05, 0.6, 0.28))):
        kit.stone("gold", at, (0.1, 0.1, 0.1), 95 + k, sides=6)
    return kit


def load_of_wood() -> Kit:
    """Three billets across the back."""
    kit = Kit()
    for y, z in ((0.18, 0.3), (0.18, 0.5), (0.35, 0.4)):
        kit.rod("bark", "cut", (-0.5, y, z), (0.5, y, z), 0.1, sides=8)
    return kit


def refusal() -> Kit:
    """Nothing to look at: the material a plan has where the building may not stand."""
    kit = Kit()
    kit.box("refused", (-0.5, 0, -0.5), (0.5, 1, 0.5))
    return kit


MODELS: dict[str, Callable[[], Kit]] = {
    "refused": refusal, "gold": gold, "timber": timber, "load-gold": load_of_gold, "load-wood": load_of_wood,
    "arrow": arrow,
    "scaffold-barracks": lambda: scaffold(8.4, 6.4, 5.2), "scaffold-storehouse": lambda: scaffold(6.4, 5.4, 3.9),
}


# --- Files -------------------------------------------------------------------------------------------


class Writer:
    def __init__(self) -> None:
        self.json: dict = {"asset": {"version": "2.0", "generator": "tools/content/make_rts_kit.py"}, "scene": 0,
                           "scenes": [{"nodes": [0]}], "nodes": [], "meshes": [], "materials": [],
                           "accessors": [], "bufferViews": []}
        self.binary = bytearray()

    def view(self, data: bytes) -> int:
        self.json["bufferViews"].append({"buffer": 0, "byteOffset": len(self.binary), "byteLength": len(data)})
        self.binary += data + bytes(-len(data) % 4)
        return len(self.json["bufferViews"]) - 1

    def accessor(self, values: np.ndarray, kind: str, component: int) -> int:
        about = {"bufferView": self.view(values.tobytes()), "componentType": component,
                 "count": len(values), "type": kind}
        if kind == "VEC3":
            about |= {"min": values.min(axis=0).tolist(), "max": values.max(axis=0).tolist()}
        self.json["accessors"].append(about)
        return len(self.json["accessors"]) - 1

    def material(self, name: str) -> int:
        colour, roughness, metal, image = MATERIALS[name]
        surface = {"baseColorFactor": [*colour, 1.0], "metallicFactor": metal, "roughnessFactor": roughness}
        if image is not None:
            surface["baseColorTexture"] = {"index": self.texture(image)}
        about = {"name": name, "pbrMetallicRoughness": surface}
        if name in SHINES:
            about["emissiveFactor"] = [lane * SHINES[name] for lane in colour]
        self.json["materials"].append(about)
        return len(self.json["materials"]) - 1

    def texture(self, name: str) -> int:
        images = self.json.setdefault("images", [])
        for index, image in enumerate(images):
            if image["name"] == name:
                return index
        images.append({"name": name, "mimeType": "image/png", "bufferView": self.view(png(name))})
        self.json.setdefault("samplers", [{"wrapS": 10497, "wrapT": 10497}])
        self.json.setdefault("textures", []).append({"source": len(images) - 1, "sampler": 0})
        return len(images) - 1

    def bytes(self) -> bytes:
        self.json["buffers"] = [{"byteLength": len(self.binary)}]
        text = json.dumps(self.json, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        chunks = struct.pack("<II", len(text), 0x4E4F534A) + text
        chunks += struct.pack("<II", len(self.binary), 0x004E4942) + bytes(self.binary)
        return struct.pack("<III", 0x46546C67, 2, 12 + len(chunks)) + chunks


def written(name: str, kit: Kit) -> bytes:
    out = Writer()
    primitives = []
    for material, faces in kit.parts.items():
        position, normal, uv = (np.concatenate([face[k] for face in faces]).astype("<f4") for k in range(3))
        primitives.append({"attributes": {"POSITION": out.accessor(position, "VEC3", 5126),
                                          "NORMAL": out.accessor(normal, "VEC3", 5126),
                                          "TEXCOORD_0": out.accessor(uv, "VEC2", 5126)},
                           "indices": out.accessor(np.arange(len(position), dtype="<u4"), "SCALAR", 5125),
                           "material": out.material(material)})
    out.json["meshes"] = [{"name": name, "primitives": primitives}]
    out.json["nodes"] = [{"name": name, "mesh": 0}]
    return out.bytes()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", action="store_true", help="compare with what is committed")
    check = parser.parse_args().check
    stale = []
    for name, model in MODELS.items():
        data, path = written(name, model()), OUT / f"{name}.glb"
        if check:
            stale += [] if path.is_file() and path.read_bytes() == data else [path.name]
            continue
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        print(f"{path.relative_to(ROOT)}: {len(data)} bytes")
    if stale:
        print(f"not what the script makes: {', '.join(stale)}", file=sys.stderr)
    return 1 if stale else 0


if __name__ == "__main__":
    sys.exit(main())
