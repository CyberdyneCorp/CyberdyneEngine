#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Prepare the third-person hero from its two published originals.

Both are CC0 1.0: the character is Irondust's "Sci-fi soldier" and the motions are Quaternius'
"Universal Animation Library", each as its author published it on OpenGameArt. They become, in
`content/third-person/hero/`:

    soldier.glb           the skinned character, 1.8 m tall, resting as the motion library rests
    motions.glb           the library's skeleton and the six clips the demo plays
    soldier_albedo.png    base colour, sRGB
    soldier_normal.png    tangent-space normal, green up (OpenGL), renormalised
    soldier_orm.png       R ambient occlusion, G roughness, B metalness
    soldier_emission.png  emitted colour, sRGB

    python3 tools/content/make_hero_assets.py --originals DIR [--blender PATH] [--check]

`--originals` holds the two archives under the names `originals.json` lists; each is checked against
its digest before anything in it is read. The skin is authored for specular-gloss shading and the
engine's standard material is metal-roughness, so the maps are converted with the reference solve
the glTF specification's `KHR_materials_pbrSpecularGlossiness` extension gives.

`--check` compares with the committed files and writes nothing. Needs Blender 5.2, Pillow and numpy;
a build does not run this.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
OUT = HERE.parents[1] / "content" / "third-person" / "hero"
SOLDIER, MOTIONS = "sci-fi_soldiers.zip", "universal_animation_library.zip"
SKIN = "Sci-fi Soldiers 2/FederalSoldierSkin_"
MESH = "Sci-fi Soldiers 2/Mesh.blend"
LIBRARY = "Animation Library[Standard]/Godot/AnimationLibrary_Godot_Standard.glb"
MAPS = ("Albedo.tga", "Specular.tga", "NormalMap.png", "Occlusion.png", "Emission.png")
#: The skin's material asks for this much of the gloss map (`_GlossMapScale`).
GLOSS_SCALE = 0.85
#: What a dielectric reflects head on, and the luminance weights of the reference solve.
DIELECTRIC = 0.04
LUMINANCE = np.array([0.299, 0.587, 0.114])
FINE, COARSE = 2048, 1024
#: Metres two builds of one mesh may differ by and still be the same.
TOLERANCE = 1e-4
#: The visor's dimmest and brightest colour, linear.
VISOR_DEEP = np.array([0.02, 0.22, 0.60])
VISOR_PALE = np.array([0.30, 0.95, 1.00])


def to_linear(srgb: np.ndarray) -> np.ndarray:
    return np.where(srgb <= 0.04045, srgb / 12.92, ((srgb + 0.055) / 1.055) ** 2.4)


def to_srgb(linear: np.ndarray) -> np.ndarray:
    return np.where(linear <= 0.0031308, linear * 12.92, 1.055 * linear ** (1 / 2.4) - 0.055)


def to_bytes(unit: np.ndarray) -> np.ndarray:
    return np.clip(np.rint(unit * 255.0), 0, 255).astype(np.uint8)


def reduced(pixels: np.ndarray, edge: int) -> np.ndarray:
    factor = pixels.shape[0] // edge
    return pixels.reshape(edge, factor, edge, factor, -1).mean(axis=(1, 3))


def metalness(diffuse: np.ndarray, specular: np.ndarray, rest: np.ndarray) -> np.ndarray:
    """How metal a texel is, from its perceived diffuse and specular brightness."""
    b = diffuse * rest / (1.0 - DIELECTRIC) + specular - 2.0 * DIELECTRIC
    c = DIELECTRIC - specular
    solved = (-b + np.sqrt(np.maximum(b * b - 4.0 * DIELECTRIC * c, 0.0))) / (2.0 * DIELECTRIC)
    return np.where(specular < DIELECTRIC, 0.0, np.clip(solved, 0.0, 1.0))


def convert(diffuse: np.ndarray, specular: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    """Linear diffuse and specular colour to linear base colour and metalness."""
    rest = 1.0 - specular.max(axis=2, keepdims=True)

    def perceived(colour: np.ndarray) -> np.ndarray:
        return np.sqrt((colour * colour) @ LUMINANCE)[..., None]

    metal = metalness(perceived(diffuse), perceived(specular), rest)
    from_diffuse = diffuse * rest / (1.0 - DIELECTRIC) / np.maximum(1.0 - metal, 1e-4)
    from_specular = (specular - DIELECTRIC * (1.0 - metal)) / np.maximum(metal, 1e-4)
    base = from_diffuse + (from_specular - from_diffuse) * metal * metal
    return np.clip(base, 0.0, 1.0), metal


def textures(folder: Path) -> dict[str, np.ndarray]:
    maps = {}
    for name in MAPS:
        with Image.open(folder / f"{SKIN}{name}") as image:
            maps[name] = np.asarray(image.convert("RGBA"), dtype=np.float64) / 255.0
    specular = maps["Specular.tga"]
    base, metal = convert(to_linear(maps["Albedo.tga"][..., :3]), to_linear(specular[..., :3]))
    rough = 1.0 - specular[..., 3:4] * GLOSS_SCALE
    normal = reduced(maps["NormalMap.png"][..., :3] * 2.0 - 1.0, FINE)
    normal /= np.maximum(np.linalg.norm(normal, axis=2, keepdims=True), 1e-6)
    orm = np.concatenate([maps["Occlusion.png"][..., :1], rough, metal], axis=2)
    # The visor is painted one pure blue, which at any strength is a flat patch. Its brightness is
    # kept and runs from deep blue to pale cyan instead.
    glow = reduced(to_linear(maps["Emission.png"][..., 2:3]), COARSE)
    emission = to_srgb(glow * (VISOR_DEEP + (VISOR_PALE - VISOR_DEEP) * np.clip(glow, 0.0, 1.0)))
    return {
        "soldier_albedo.png": to_bytes(to_srgb(reduced(base, FINE))),
        "soldier_normal.png": to_bytes(normal * 0.5 + 0.5),
        "soldier_orm.png": to_bytes(reduced(orm, COARSE)),
        "soldier_emission.png": to_bytes(emission),
    }


def unpack(originals: Path, folder: Path) -> None:
    """The members this script reads and no others, once each archive's digest is right."""
    digests = json.loads((OUT / "originals.json").read_text())
    wanted = {SOLDIER: [MESH, *(f"{SKIN}{name}" for name in MAPS)], MOTIONS: [LIBRARY]}
    for archive, members in wanted.items():
        path = originals / archive
        if not path.exists():
            raise SystemExit(f"{path} is missing; PROVENANCE.md says where it was published")
        found = hashlib.sha256(path.read_bytes()).hexdigest()
        if found != digests[archive]:
            raise SystemExit(f"{archive}: {found} is not the digest originals.json records")
        with zipfile.ZipFile(path) as opened:
            for member in members:
                opened.extract(member, folder)


def models(blender: str, folder: Path, made: Path) -> None:
    subprocess.run(
        [blender, "-b", "--factory-startup", "--disable-autoexec", "-noaudio",
         "--python-exit-code", "1", "--python", str(HERE / "hero_blender.py"), "--",
         "--mesh", str(folder / MESH), "--motions", str(folder / LIBRARY), "--out", str(made)],
        check=True, cwd=made, stdout=subprocess.DEVNULL,
    )


def accessors(path: Path) -> list[np.ndarray]:
    """Every accessor of a glTF binary, as numbers."""
    data = path.read_bytes()
    length = struct.unpack_from("<I", data, 12)[0]
    document = json.loads(data[20 : 20 + length])
    binary = data[28 + length :]
    kinds = {5121: "<u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
    lanes = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
    out = []
    for accessor in document["accessors"]:
        view = document["bufferViews"][accessor["bufferView"]]
        start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        count = accessor["count"] * lanes[accessor["type"]]
        out.append(np.frombuffer(binary, kinds[accessor["componentType"]], count, start))
    return out


def same_model(left: Path, right: Path) -> bool:
    pairs = accessors(left), accessors(right)
    return len(pairs[0]) == len(pairs[1]) and all(
        a.shape == b.shape and np.allclose(a, b, atol=TOLERANCE) for a, b in zip(*pairs)
    )


def same_image(path: Path, pixels: np.ndarray) -> bool:
    with Image.open(path) as image:
        found = np.asarray(image).astype(int)
    # One step of eight bits apart is another numpy's rounding.
    return found.shape == pixels.shape and int(np.abs(found - pixels).max()) <= 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--originals", type=Path, required=True)
    parser.add_argument("--blender", default="blender")
    parser.add_argument("--check", action="store_true")
    options = parser.parse_args()
    differing = []
    with tempfile.TemporaryDirectory() as scratch:
        folder, made = Path(scratch) / "in", Path(scratch) / "out"
        made.mkdir()
        unpack(options.originals, folder)
        models(options.blender, folder, made)
        for name in ("soldier.glb", "motions.glb"):
            if not options.check:
                (OUT / name).write_bytes((made / name).read_bytes())
            elif not same_model(OUT / name, made / name):
                differing.append(name)
        for name, pixels in textures(folder).items():
            if not options.check:
                Image.fromarray(pixels).save(OUT / name, optimize=True)
            elif not same_image(OUT / name, pixels):
                differing.append(name)
    for name in differing:
        print(f"{name} is not what the originals make")
    return 1 if differing else 0


if __name__ == "__main__":
    sys.exit(main())
