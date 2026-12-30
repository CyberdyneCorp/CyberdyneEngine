#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The model that proves what a glTF's textures come out as: a wall of ten swatches.

    python3 tools/content/make_textured_model.py <directory>              the textured wall, three ways
    python3 tools/content/make_textured_model.py <directory> --expected   the wall without a texture too

Each swatch puts one thing on its texture: base colour, metallic and roughness, normals, normals on mirrored
coordinates at half their scale, occlusion at 0.7 of its strength, emission, a cut-out before a red board, a
quad turned away that has two sides, clamped and mirrored coordinates, and a texture transform. `wall.gltf`
has its images beside it, `embedded.gltf` in data URIs, and `packed.glb` in its buffer.

The expected walls are the same picture said without a map: a quad for each cell of a texture, with the
cell's value as a factor, or as the normal of its vertices. Occlusion has no factor, so it is the
strength's result in a texture of its own. There are several because a mesh has sixteen materials at most.

`panes` is a second model, which `smoke.gltf_textures` alone writes: a wall behind a blended pane, one
blended by its texture's alpha, and one of green glass.

It needs nothing but the standard library, a build does not run it, and two runs write the same bytes.
"""

from __future__ import annotations

import argparse
import base64
import json
import math
import struct
import sys
import zlib
from dataclasses import dataclass, field
from pathlib import Path

#: A texture's edge, and what a swatch and the gap after it measure in metres.
TEXELS, STEP = 32, 1.15
COLUMNS = 5
SWATCHES = ("base colour", "metallic and roughness", "normal", "normal mirrored", "occlusion",
            "emissive", "cut-out", "two-sided", "wrap", "transform")
#: Rows from the top, cells from the left, as sRGB bytes.
COLOURS = (((200, 60, 40), (60, 170, 70)), ((50, 80, 200), (220, 190, 60)))
FACTOR = (0.9, 0.8, 1.0)
#: Roughness, then metallic.
SURFACES = (((0.35, 0.0), (0.9, 0.0)), ((0.45, 1.0), (0.9, 1.0)))
#: Where each cell faces, before it is made of one length.
FACING = (((0.5, 0.0, 1.0), (-0.5, 0.0, 1.0)), ((0.0, 0.5, 1.0), (0.0, -0.5, 1.0)))
OPEN, STRENGTH = ((0.0, 0.35), (0.7, 1.0)), 0.7
#: In candela per square metre: a day's white wall is about 15000.
GLOW, GLOW_FACTOR = (((255, 0, 0), (0, 255, 0)), ((0, 0, 255), (255, 255, 0))), 9000.0
HOLES = ((255, 0), (0, 255))
GREY = (0.5, 0.5, 0.5)

Vector = tuple[float, float, float]


def linear(byte: int) -> float:
    value = byte / 255.0
    return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4


def unit(vector: Vector) -> Vector:
    length = math.sqrt(sum(lane * lane for lane in vector))
    return tuple(lane / length for lane in vector)


def byte(value: float) -> int:
    return max(0, min(255, round(value * 255.0)))


def png(cells) -> bytes:
    """A square image of equal cells, rows from the top, every lane 8 bits."""
    rows = len(cells)
    lanes = len(cells[0][0])
    raw = bytearray()
    for y in range(TEXELS):
        row = cells[y * rows // TEXELS]
        raw.append(0)
        for x in range(TEXELS):
            raw += bytes(row[x * len(row) // TEXELS])

    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    header = struct.pack(">IIBBBBB", TEXELS, TEXELS, 8, {3: 2, 4: 6}[lanes], 0, 0, 0)
    # Stored rather than deflated: a newer zlib must not change the file.
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(bytes(raw), 0)) +
            chunk(b"IEND", b""))


@dataclass
class Quad:
    """`corner` is its lower left as the viewer sees it, at one depth; the coordinates run from the
    upper left as glTF's do."""

    corner: Vector
    size: tuple[float, float]
    material: int
    normal: Vector = (0.0, 0.0, 1.0)
    #: u at the left and right, v at the top and bottom.
    uv: tuple[float, float, float, float] = (0.0, 1.0, 0.0, 1.0)
    #: Wound to face away from the viewer.
    away: bool = False


@dataclass
class Model:
    materials: list[dict] = field(default_factory=list)
    quads: list[Quad] = field(default_factory=list)
    images: list[tuple[str, bytes]] = field(default_factory=list)
    samplers: list[dict] = field(default_factory=lambda: [{}])
    textures: list[dict] = field(default_factory=list)

    def material(self, name: str, colour=(1.0, 1.0, 1.0), rough: float = 1.0, metal: float = 0.0,
                 **rest) -> int:
        pbr = {"baseColorFactor": [*colour, 1.0], "metallicFactor": metal, "roughnessFactor": rough}
        pbr.update(rest.pop("pbr", {}))
        self.materials.append({"name": name, "pbrMetallicRoughness": pbr, **rest})
        return len(self.materials) - 1

    def texture(self, name: str, cells) -> dict:
        self.images.append((name, png(cells)))
        self.textures.append({"source": len(self.images) - 1, "sampler": 0})
        return {"index": len(self.textures) - 1}

    def sampled(self, texture: dict, **sampler) -> dict:
        """The image of `texture`, sampled otherwise."""
        self.samplers.append(sampler)
        self.textures.append({"source": self.textures[texture["index"]]["source"],
                              "sampler": len(self.samplers) - 1})
        return {"index": len(self.textures) - 1}

    def document(self) -> tuple[dict, bytes]:
        """The glTF without its images, and its buffer."""
        binary, views, accessors, primitives = bytearray(), [], [], []

        def put(values: list[tuple], kind: str, form: str, component: int, bounds: bool) -> int:
            views.append({"buffer": 0, "byteOffset": len(binary),
                          "byteLength": struct.calcsize(form) * len(values)})
            for value in values:
                binary.extend(struct.pack(form, *value))
            about = {"bufferView": len(views) - 1, "componentType": component, "count": len(values),
                     "type": kind}
            if bounds:
                about.update(min=[min(lane) for lane in zip(*values)],
                             max=[max(lane) for lane in zip(*values)])
            accessors.append(about)
            return len(accessors) - 1

        for material in range(len(self.materials)):
            quads = [quad for quad in self.quads if quad.material == material]
            points, normals, places, corners = [], [], [], []
            for quad in quads:
                x, y, z = (struct.unpack("<f", struct.pack("<f", lane))[0] for lane in quad.corner)
                wide, high = quad.size
                left, right, top, bottom = quad.uv
                first = len(points)
                points += [(x, y, z), (x + wide, y, z), (x + wide, y + high, z), (x, y + high, z)]
                normals += [unit(quad.normal)] * 4
                places += [(left, bottom), (right, bottom), (right, top), (left, top)]
                order = (0, 2, 1, 0, 3, 2) if quad.away else (0, 1, 2, 0, 2, 3)
                corners += [(first + corner,) for corner in order]
            primitives.append({"material": material,
                               "attributes": {"POSITION": put(points, "VEC3", "<3f", 5126, True),
                                              "NORMAL": put(normals, "VEC3", "<3f", 5126, False),
                                              "TEXCOORD_0": put(places, "VEC2", "<2f", 5126, False)},
                               "indices": put(corners, "SCALAR", "<I", 5125, False)})
        document = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
                    "nodes": [{"mesh": 0, "name": "Wall"}],
                    "meshes": [{"name": "Wall", "primitives": primitives}],
                    "materials": self.materials, "accessors": accessors, "bufferViews": views}
        used = [name for name in ("KHR_texture_transform", "KHR_materials_emissive_strength",
                                  "KHR_materials_transmission")
                if name in json.dumps(self.materials)]
        if used:
            document["extensionsUsed"] = used
        if self.images:
            document.update(samplers=self.samplers, textures=self.textures)
        return document, bytes(binary)

    def write_text(self, path: Path, embedded: bool) -> None:
        """A `.gltf`, with its files beside it or in data URIs."""
        document, binary = self.document()

        def placed(name: str, kind: str, data: bytes) -> str:
            if embedded:
                return f"data:{kind};base64,{base64.b64encode(data).decode()}"
            (path.parent / name).parent.mkdir(parents=True, exist_ok=True)
            (path.parent / name).write_bytes(data)
            return name
        document["buffers"] = [{"byteLength": len(binary), "uri": placed(
            f"{path.stem}.bin", "application/octet-stream", binary)}]
        if self.images:
            document["images"] = [{"name": name, "uri": placed(f"textures/{name}.png", "image/png", data)}
                                  for name, data in self.images]
        path.write_text(json.dumps(document, indent=1) + "\n")

    def write_binary(self, path: Path) -> None:
        document, binary = self.document()
        if self.images:
            document["images"] = []
        for name, data in self.images:
            binary += b"\0" * (-len(binary) % 4)
            document["bufferViews"].append(
                {"buffer": 0, "byteOffset": len(binary), "byteLength": len(data)})
            document["images"].append({"name": name, "mimeType": "image/png",
                                       "bufferView": len(document["bufferViews"]) - 1})
            binary += data
        binary += b"\0" * (-len(binary) % 4)
        document["buffers"] = [{"byteLength": len(binary)}]
        text = json.dumps(document).encode()
        text += b" " * (-len(text) % 4)
        path.write_bytes(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(binary)) +
                         struct.pack("<I4s", len(text), b"JSON") + text +
                         struct.pack("<I4s", len(binary), b"BIN\0") + binary)


def corner_of(swatch: int) -> Vector:
    column, row = swatch % COLUMNS, swatch // COLUMNS
    return ((column - COLUMNS / 2) * STEP + (STEP - 1.0) / 2, (0 if row else STEP) - STEP + 0.075, 0.0)


def cells_of(rows: int, columns: int):
    """(row from the top, column, corner within a swatch) of each cell."""
    for row in range(rows):
        for column in range(columns):
            yield row, column, (column / columns, 1.0 - (row + 1) / rows)


def opaque(cells):
    return [[(*colour, 255) for colour in row] for row in cells]


def facing(cells) -> list[list[tuple[int, int, int]]]:
    return [[tuple(byte(lane * 0.5 + 0.5) for lane in unit(cell)) for cell in row] for row in cells]


def textured() -> Model:
    model = Model()

    def swatch(number: int, material: int, **rest) -> None:
        model.quads.append(Quad(corner_of(number), (1.0, 1.0), material, **rest))

    colour = model.texture("colour", opaque(COLOURS))
    swatch(0, model.material("Colour", FACTOR, pbr={"baseColorTexture": colour}))
    # Red is another map's in glTF, and here says so: were it read as occlusion, the swatch would be black.
    surface = model.texture("surface", [[(0, byte(rough), byte(metal)) for rough, metal in row]
                                        for row in SURFACES])
    swatch(1, model.material("Surface", GREY, 1.0, 1.0, pbr={"metallicRoughnessTexture": surface}))
    normal = model.texture("normal", facing(FACING))
    swatch(2, model.material("Normal", GREY, normalTexture=normal))
    swatch(3, model.material("Mirrored", GREY, normalTexture={**normal, "scale": 0.5}),
           uv=(1.0, 0.0, 0.0, 1.0))
    hidden = model.texture("open", [[(byte(cell), 9, 9) for cell in row] for row in OPEN])
    swatch(4, model.material("Hidden", GREY, occlusionTexture={**hidden, "strength": STRENGTH}))
    glow = model.texture("glow", GLOW)
    swatch(5, model.material("Glow", (0.0, 0.0, 0.0), emissiveTexture=glow, emissiveFactor=[1.0] * 3, extensions={
        "KHR_materials_emissive_strength": {"emissiveStrength": GLOW_FACTOR}}))
    holes = model.texture("holes", [[(90, 160, 40, cell) for cell in row] for row in HOLES])
    swatch(6, model.material("Leaf", pbr={"baseColorTexture": holes}, alphaMode="MASK", alphaCutoff=0.4))
    swatch(7, model.material("Banner", pbr={"baseColorTexture": colour}, doubleSided=True),
           normal=(0.0, 0.0, -1.0), away=True)
    edges = model.sampled(model.texture("edges", opaque(COLOURS)), wrapS=33648, wrapT=33071)
    swatch(8, model.material("Edges", pbr={"baseColorTexture": edges}), uv=(0.0, 2.0, 0.0, 2.0))
    # Two turns of the image across, one down, and half of it along.
    moved = {**colour, "extensions": {"KHR_texture_transform": {"offset": [0.5, 0.0], "scale": [2.0, 1.0]}}}
    swatch(9, model.material("Moved", pbr={"baseColorTexture": moved}))
    model.quads.append(board(model))
    return model


def board(model: Model) -> Quad:
    """What is seen through the cut-out."""
    x, y, _ = corner_of(6)
    return Quad((x, y, -0.3), (1.0, 1.0), model.material("Board", (0.6, 0.05, 0.05)))


#: Which swatch's place each pane has.
BLENDED, BY_TEXTURE, GLASS = 1, 2, 3


def panes(shown: bool) -> Model:
    """A wall, and what it is seen through where `shown`."""
    model = Model()
    model.quads.append(Quad((-3.0, -1.2, -0.06), (6.0, 2.5), model.material("Behind", GREY)))
    if not shown:
        return model

    def pane(number: int, material: int) -> None:
        model.quads.append(Quad(corner_of(number), (1.0, 1.0), material))

    pane(BLENDED, model.material("Blended", pbr={"baseColorFactor": [0.9, 0.02, 0.02, 0.4]}, alphaMode="BLEND"))
    leaf = model.texture("leaf", [[(90, 160, 40, cell) for cell in row] for row in HOLES])
    pane(BY_TEXTURE, model.material("Leaf", pbr={"baseColorTexture": leaf}, alphaMode="BLEND"))
    pane(GLASS, model.material("Green glass", (0.1, 1.0, 0.1), 0.0, extensions={
        "KHR_materials_transmission": {"transmissionFactor": 1.0}}))
    return model


def expected() -> list[Model]:
    """The swatches in order, five to a model."""
    first, second = Model(), Model()

    def cell(model: Model, number: int, at: tuple[float, float], size: tuple[float, float], material: int,
             **rest) -> None:
        x, y, z = corner_of(number)
        model.quads.append(Quad((x + at[0], y + at[1], z), size, material, **rest))

    def painted(model: Model, rows: int, columns: int, number: int, cells, factor=(1.0, 1.0, 1.0),
                **rest) -> None:
        made: dict[tuple, int] = {}
        for row, column, at in cells_of(rows, columns):
            colour = cells(row, column)
            if colour not in made:
                made[colour] = model.material(f"{SWATCHES[number]} {len(made)}", tuple(
                    linear(lane) * by for lane, by in zip(colour, factor)), **rest)
            cell(model, number, at, (1.0 / columns, 1.0 / rows), made[colour])

    half = (0.5, 0.5)
    painted(first, 2, 2, 0, lambda row, column: COLOURS[row][column], FACTOR)
    plain = first.material("Plain", GREY)
    for row, column, at in cells_of(2, 2):
        rough, metal = SURFACES[row][column]
        cell(first, 1, at, half, first.material(f"Surface {row}{column}", GREY, rough, metal))
        cell(first, 2, at, half, plain, normal=FACING[row][column])
        # Mirrored: the image's right is on the left, and its x points there.
        x, y, z = unit(FACING[row][1 - column])
        cell(first, 3, at, half, plain, normal=(-x * 0.5, y * 0.5, z))
    hidden = first.texture("result", [[(byte(1.0 + STRENGTH * (open_ - 1.0)), 0, 0) for open_ in row]
                                      for row in OPEN])
    cell(first, 4, (0.0, 0.0), (1.0, 1.0), first.material("Hidden", GREY, occlusionTexture=hidden))

    leaf = second.material("Leaf", tuple(linear(lane) for lane in (90, 160, 40)))
    for row, column, at in cells_of(2, 2):
        glow = [linear(lane) for lane in GLOW[row][column]]
        cell(second, 5, at, half, second.material(f"Glow {row}{column}", (0.0, 0.0, 0.0), emissiveFactor=glow,
             extensions={"KHR_materials_emissive_strength": {"emissiveStrength": GLOW_FACTOR}}))
        if HOLES[row][column]:
            cell(second, 6, at, half, leaf)
    second.quads.append(board(second))
    third = Model()
    # With two sides as well: like the banner it throws a shadow, on the board beside it.
    painted(third, 2, 2, 7, lambda row, column: COLOURS[row][column], doubleSided=True)
    # Mirrored across, and the last row held downwards.
    painted(third, 4, 4, 8, lambda row, column: COLOURS[min(row, 1)][(0, 1, 1, 0)[column]])
    painted(third, 2, 4, 9, lambda row, column: COLOURS[row][(column + 1) % 2])
    return [first, second, third]


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--expected", action="store_true")
    arguments = parser.parse_args(argv)
    arguments.directory.mkdir(parents=True, exist_ok=True)
    model = textured()
    model.write_text(arguments.directory / "wall.gltf", embedded=False)
    model.write_text(arguments.directory / "embedded.gltf", embedded=True)
    model.write_binary(arguments.directory / "packed.glb")
    if arguments.expected:
        for number, wall in enumerate(expected()):
            wall.write_binary(arguments.directory / f"expected-{number}.glb")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
