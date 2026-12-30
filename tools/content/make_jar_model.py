#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The model of docs/guides/importing-models.md: a copper jar on a stone pillar, as a textured glTF.

    python3 tools/content/make_jar_model.py <directory>                 jar.gltf, its buffer and textures/
    python3 tools/content/make_jar_model.py <directory> --tiles 4       with six images of 1024x1024
    python3 tools/content/make_jar_model.py <directory> --plain         with factors and no image
    python3 tools/content/make_jar_model.py <directory> --two-sided     drawn from both sides

The images are the engine's own, content/beauty/textures (its PROVENANCE.md says whose they are): a colour, a
normal and, with the channels where glTF has them, occlusion, roughness and metallic. The guide's figures are
of `--tiles 4`, plain, as it is and two-sided. It needs Pillow, and a build does not run it.
"""

from __future__ import annotations

import argparse
import json
import math
import struct
import sys
from pathlib import Path

IMAGES = Path(__file__).resolve().parents[2] / "content" / "beauty" / "textures"
SEGMENTS = 64
#: How often an image goes round, and how often along a metre of the outline.
AROUND, ALONG = 3, 1.3

Outline = list[tuple[float, float]]
#: Each part's outline from the axis and back to it, as radius and height in metres.
STONE: Outline = [(0, 0), (0.55, 0), (0.6, 0.03), (0.6, 0.15), (0.5, 0.2), (0.42, 0.26), (0.38, 0.34),
                  (0.36, 0.8), (0.4, 0.88), (0.5, 0.94), (0.5, 1.04), (0.47, 1.07), (0, 1.07)]
BELLY: Outline = [(0.24 + 0.17 * math.sin(math.pi * step / 16), 1.1 + 0.5 * step / 16) for step in range(17)]
COPPER: Outline = [(0, 1.07), (0.2, 1.075), *BELLY, (0.17, 1.68), (0.15, 1.76), (0.2, 1.84), (0.24, 1.86),
                   (0.22, 1.88), (0.13, 1.78), (0.13, 1.7), (0, 1.6)]
#: Name, outline, whether it is shaded round, and its look with no image.
PARTS = (("stone", STONE, False, (0.45, 0.43, 0.4), 0.0), ("copper", COPPER, True, (0.7, 0.4, 0.25), 1.0))


def facing(first: tuple[float, float], second: tuple[float, float]) -> tuple[float, float]:
    """The outward normal of one edge of an outline, in radius and height."""
    out, up = second[1] - first[1], first[0] - second[0]
    length = math.hypot(out, up)
    return out / length, up / length


def turned(outline: Outline, smooth: bool) -> tuple[list, list, list, list]:
    """The outline turned round its axis: positions, normals, coordinates and indices."""
    edges = [facing(*pair) for pair in zip(outline, outline[1:])]
    points, normals, places, corners = [], [], [], []
    walked = 0.0
    for number, (low, high) in enumerate(zip(outline, outline[1:])):
        length = math.dist(low, high)
        first = len(points)
        for end, (radius, height) in enumerate((low, high)):
            beside = edges[max(number + end - 1, 0):number + end + 1] if smooth else [edges[number]]
            out, up = (sum(lane) / len(beside) for lane in zip(*beside))
            scale = math.hypot(out, up) or 1.0
            for step in range(SEGMENTS + 1):
                angle = 2 * math.pi * step / SEGMENTS
                points.append((radius * math.sin(angle), height, radius * math.cos(angle)))
                normals.append((out / scale * math.sin(angle), up / scale, out / scale * math.cos(angle)))
                places.append((AROUND * step / SEGMENTS, -ALONG * (walked + end * length)))
        for step in range(SEGMENTS):
            below, above = first + step, first + SEGMENTS + 1 + step
            corners += [(below,), (below + 1,), (above + 1,), (below,), (above + 1,), (above,)]
        walked += length
    return points, normals, places, corners


def write_images(name: str, folder: Path, tiles: int) -> list[str]:
    """The colour, the normal and the packed image of a part, each repeated `tiles` times both ways."""
    from PIL import Image
    data = Image.open(IMAGES / f"{name}_data.png").split()
    looks = {"albedo": Image.open(IMAGES / f"{name}_albedo.png").convert("RGB"),
             "normal": Image.open(IMAGES / f"{name}_normal.png").convert("RGB"),
             "orm": Image.merge("RGB", (data[1], data[0], data[2]))}
    folder.mkdir(parents=True, exist_ok=True)
    for look, image in looks.items():
        wide, high = image.size
        whole = Image.new("RGB", (wide * tiles, high * tiles))
        for tile in range(tiles * tiles):
            whole.paste(image, (tile % tiles * wide, tile // tiles * high))
        whole.save(folder / f"{name}_{look}.png")
    return [f"{name}_{look}" for look in looks]


def model(directory: Path, tiles: int, plain: bool, two_sided: bool) -> dict:
    binary, views, accessors = bytearray(), [], []
    primitives, materials, images = [], [], []

    def put(rows: list[tuple], form: str, component: int, kind: str) -> int:
        views.append({"buffer": 0, "byteOffset": len(binary), "byteLength": struct.calcsize(form) * len(rows)})
        for row in rows:
            binary.extend(struct.pack(form, *row))
        accessors.append({"bufferView": len(views) - 1, "componentType": component, "count": len(rows),
                          "type": kind, "min": [min(lane) for lane in zip(*rows)],
                          "max": [max(lane) for lane in zip(*rows)]})
        return len(accessors) - 1

    for name, outline, smooth, colour, metal in PARTS:
        points, normals, places, corners = turned(outline, smooth)
        primitives.append({"material": len(materials), "indices": put(corners, "<I", 5125, "SCALAR"),
                           "attributes": {"POSITION": put(points, "<3f", 5126, "VEC3"),
                                          "NORMAL": put(normals, "<3f", 5126, "VEC3"),
                                          "TEXCOORD_0": put(places, "<2f", 5126, "VEC2")}})
        material: dict = {"name": name, "doubleSided": two_sided}
        if plain:
            material["pbrMetallicRoughness"] = {"baseColorFactor": [*colour, 1.0], "metallicFactor": metal,
                                                "roughnessFactor": 0.6}
        else:
            colours, bumps, packed = (len(images) + at for at in range(3))
            images += write_images(name, directory / "textures", tiles)
            material.update(pbrMetallicRoughness={"baseColorTexture": {"index": colours},
                                                  "metallicRoughnessTexture": {"index": packed}},
                            normalTexture={"index": bumps}, occlusionTexture={"index": packed})
        materials.append(material)
    (directory / "jar.bin").write_bytes(binary)
    document = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
                "nodes": [{"mesh": 0, "name": "Jar"}], "meshes": [{"name": "Jar", "primitives": primitives}],
                "materials": materials, "accessors": accessors, "bufferViews": views,
                "buffers": [{"uri": "jar.bin", "byteLength": len(binary)}]}
    if images:
        document.update(images=[{"name": name, "uri": f"textures/{name}.png"} for name in images],
                        textures=[{"source": index} for index in range(len(images))])
    return document


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--tiles", type=int, default=1)
    parser.add_argument("--plain", action="store_true")
    parser.add_argument("--two-sided", action="store_true")
    arguments = parser.parse_args(argv)
    arguments.directory.mkdir(parents=True, exist_ok=True)
    document = model(arguments.directory, arguments.tiles, arguments.plain, arguments.two_sided)
    (arguments.directory / "jar.gltf").write_text(json.dumps(document, indent=1) + "\n")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
