# SPDX-License-Identifier: MIT
"""Binary glTF files for samples/12-rts, as Blender writes them and as the project has them.

Blender writes the shapes and the motions. The materials and their pictures go in here: a picture used by two
materials is in the file once, and a file may have materials that none of its own meshes names, for the game to
give its nodes.
"""

from __future__ import annotations

import io
import json
import struct
from dataclasses import dataclass, field

import numpy as np
from PIL import Image

QUALITY = 90


def jpeg(pixels: np.ndarray) -> bytes:
    out = io.BytesIO()
    Image.fromarray(pixels).save(out, "JPEG", quality=QUALITY, subsampling=0, optimize=True)
    return out.getvalue()


@dataclass(frozen=True)
class Look:
    """One material: a colour picture, and either a map of roughness and metal or a number for each."""

    name: str
    colour: str = ""
    orm: str = ""
    rough: float = 1.0
    metal: float = 0.0
    tint: tuple[float, float, float] = (1.0, 1.0, 1.0)
    shines: float = 0.0


@dataclass
class Glb:
    document: dict
    binary: bytearray
    pictures: dict[str, int] = field(default_factory=dict)

    @staticmethod
    def read(data: bytes) -> Glb:
        length = struct.unpack_from("<I", data, 12)[0]
        return Glb(json.loads(data[20 : 20 + length]), bytearray(data[28 + length :]))

    def picture(self, name: str, pixels: dict[str, np.ndarray]) -> int:
        """The texture of `name`, which is in the file from then on."""
        if name not in self.pictures:
            data = jpeg(pixels[name])
            self.binary += bytes(-len(self.binary) % 4)
            views = self.document["bufferViews"]
            views.append({"buffer": 0, "byteOffset": len(self.binary), "byteLength": len(data)})
            self.binary += data
            images = self.document.setdefault("images", [])
            images.append({"name": name, "mimeType": "image/jpeg", "bufferView": len(views) - 1})
            self.document["samplers"] = [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}]
            self.document.setdefault("textures", []).append({"source": len(images) - 1, "sampler": 0})
            self.pictures[name] = len(images) - 1
        return self.pictures[name]

    def clips(self) -> dict[str, float]:
        """How long each motion takes, in seconds."""
        times = self.document["accessors"]
        return {clip["name"]: max(times[sampler["input"]]["max"][0] for sampler in clip["samplers"])
                for clip in self.document.get("animations", [])}

    def dress(self, looks: list[Look], pixels: dict[str, np.ndarray]) -> None:
        """These materials in the place of the file's own: a part keeps the one of its material's name, and a
        part without a material has the first."""
        named = [material["name"] for material in self.document.get("materials", [])]
        order = [look.name for look in looks]
        for mesh in self.document["meshes"]:
            for part in mesh["primitives"]:
                part["material"] = order.index(named[part["material"]]) if named else 0
        self.document["materials"] = [self.material(look, pixels) for look in looks]

    def material(self, look: Look, pixels: dict[str, np.ndarray]) -> dict:
        surface = {"baseColorFactor": [*look.tint, 1.0], "metallicFactor": look.metal, "roughnessFactor": look.rough}
        if look.colour:
            surface["baseColorTexture"] = {"index": self.picture(look.colour, pixels)}
        if look.orm:
            surface["metallicRoughnessTexture"] = {"index": self.picture(look.orm, pixels)}
        about: dict = {"name": look.name, "pbrMetallicRoughness": surface}
        if look.shines:
            about["emissiveFactor"] = [lane * look.shines for lane in look.tint]
        return about

    def bytes(self, generator: str) -> bytes:
        self.document["asset"] = {"version": "2.0", "generator": generator}
        self.binary += bytes(-len(self.binary) % 4)
        self.document["buffers"] = [{"byteLength": len(self.binary)}]
        text = json.dumps(self.document, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        chunks = struct.pack("<II", len(text), 0x4E4F534A) + text
        chunks += struct.pack("<II", len(self.binary), 0x004E4942) + bytes(self.binary)
        return struct.pack("<III", 0x46546C67, 2, 12 + len(chunks)) + chunks


# --- Comparing --------------------------------------------------------------------------------------------

KINDS = {5121: "<u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
LANES = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
#: Metres two builds of one mesh may differ by and still be the same, and steps of eight bits two pictures may.
TOLERANCE, STEPS = 1e-3, 6


def numbers(glb: Glb) -> list[np.ndarray]:
    """Every accessor of a file."""
    out = []
    for accessor in glb.document["accessors"]:
        view = glb.document["bufferViews"][accessor["bufferView"]]
        start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        count = accessor["count"] * LANES[accessor["type"]]
        out.append(np.frombuffer(bytes(glb.binary), KINDS[accessor["componentType"]], count, start))
    return out


def images(glb: Glb) -> list[np.ndarray]:
    out = []
    for image in glb.document.get("images", []):
        view = glb.document["bufferViews"][image["bufferView"]]
        data = bytes(glb.binary[view["byteOffset"] : view["byteOffset"] + view["byteLength"]])
        with Image.open(io.BytesIO(data)) as opened:
            out.append(np.asarray(opened.convert("RGB")).astype(int))
    return out


def same(left: bytes, right: bytes) -> bool:
    """Whether two files hold the same model, whatever version of Blender and of a JPEG encoder made them."""
    one, two = Glb.read(left), Glb.read(right)
    shapes, pictures = (numbers(one), numbers(two)), (images(one), images(two))
    keys = ("materials", "meshes", "nodes")
    return (
        all(one.document.get(key) == two.document.get(key) for key in keys)
        and len(shapes[0]) == len(shapes[1])
        and all(a.shape == b.shape and np.allclose(a, b, atol=TOLERANCE) for a, b in zip(*shapes))
        and len(pictures[0]) == len(pictures[1])
        and all(a.shape == b.shape and int(np.abs(a - b).max()) <= STEPS for a, b in zip(*pictures))
    )
