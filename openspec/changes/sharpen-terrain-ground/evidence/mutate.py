#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for sharper terrain ground.

Each mutation replaces one exact snippet, builds and runs the named test, and restores the file. One that
no test notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/sharpen-terrain-ground/evidence/mutate.py [<lock file for the GPU>]
Needs a configured `build/dev` and a Vulkan device.
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SURFACE = "src/rendering/layered_surface/src/layered_surface.cpp"
GROUND = "src/rendering/layered_ground/src/layered_ground.cpp"
PIPELINE = "src/rendering/pipeline/src/frame_pipelines.cpp"
DECODE = "tools/import/src/block_decode.cpp"
ENCODE = "tools/import/src/block_encode.cpp"
MAP = "samples/13-rts-api/map/"
STACK = "src/terrain/src/stack.cpp"
CODECS = "tools/import/src/image_codecs.cpp"
EDITOR = "samples/05b-editor-window/runtime/terrain_ground.cpp"

UNIT = "cy_test_unit_rendering_layered_surface"
TIERS = "cy_test_integration_rendering_layered_ground"
IMPORT = "cy_test_unit_import"
THREADED = "cy_test_integration_import_pipeline"
COOKED = "samples/13-rts-api/cy_test_integration_rts_map"
TERRAIN = "cy_test_integration_terrain_authoring"
VIEWPORT = "cy_test_smoke_editor_terrain_layers"

MUTATIONS = [
    ("a turned cell keeps the texture's own slope", SURFACE,
     "Vec2{turn.x, -turn.y}", "Vec2{1.0F, 0.0F}", UNIT),
    ("cells meet at an edge", SURFACE, "kCellBand = 0.25F", "kCellBand = 0.001F", UNIT),
    ("the blocks are used where a normal's format is missing", GROUND,
     "                                   rhi::Format::Bc5Unorm};",
     "                                   rhi::Format::Bc7Unorm};", TIERS),
    ("every tier samples along the slant", GROUND,
     "tier == GroundTier::High ? 8.0F : 1.0F", "tier != GroundTier::Baked ? 8.0F : 1.0F", TIERS),
    ("the frame's sampler takes one sample", PIPELINE,
     "std::min(material_anisotropy,", "std::min(material_anisotropy * 0.0F + 1.0F,", VIEWPORT),
    ("a normal's y is read from its x", DECODE,
     "decode_bc4_block(block + 8, green);", "decode_bc4_block(block, green);", IMPORT),
    ("rows of blocks land on one another", ENCODE,
     "static_cast<usize>(row) * wide * block_bytes(format)",
     "static_cast<usize>(row / 2U) * wide * block_bytes(format)", IMPORT),
    ("a worker starts a row late", ENCODE, "for (u64 row = begin; row < end; ++row) {",
     "for (u64 row = begin + (begin != 0 ? 1U : 0U); row < end; ++row) {", THREADED),
    ("the cook's colour curve is off by one part in ten thousand", MAP + "map_math.h",
     "const auto c = static_cast<cy::f64>(encoded);",
     "const auto c = static_cast<cy::f64>(encoded) * 1.0001;", COOKED),
    ("the digest is of the decoded textures", MAP + "map_load.cpp",
     "    report.digest = content_digest(out);\n    if (texels == LayerTexels::Rgba8) {",
     "    if (texels == LayerTexels::Rgba8) {", COOKED),
    ("the editor sends a layer's colour as linear", EDITOR,
     "srgb ? render::TextureFormat::Bc7Srgb", "!srgb ? render::TextureFormat::Bc7Srgb", VIEWPORT),
    ("a device without the blocks is sent the largest level", EDITOR,
     "std::max(plane.width, plane.height) > kLargestUncompressed",
     "std::max(plane.width, plane.height) > 64U * kLargestUncompressed", VIEWPORT),
    ("a smoothing pass reads another sample's weight", STACK,
     "? grid.weights[sample]", "? grid.weights[sample - 1U]", TERRAIN),
    ("a cook's plants depend on the run", MAP + "map_cook.cpp",
     "layout.seed = source.seed;",
     "layout.seed = source.seed; source.seed += static_cast<u64>(started.time_since_epoch().count());",
     COOKED),
    ("the average filter ignores its left", CODECS,
     "const u32 sum = static_cast<u32>(row[index - step]) + above[index];",
     "const u32 sum = static_cast<u32>(above[index]);", IMPORT),
    ("the fourth filter prefers the pixel above", CODECS,
     "return from_left <= std::min(from_up, from_up_left) ? left : other;",
     "return from_left < std::min(from_up, from_up_left) ? left : other;", IMPORT),
]


def judge(test, lock):
    """(did a test fail, which), or None when the mutant does not build."""
    built = subprocess.run(["ninja", "-C", "build/dev", "-j", "6", pathlib.Path(test).name], cwd=ROOT, capture_output=True,
                           text=True)
    if built.returncode != 0:
        return None, [built.stdout[-1500:]]
    command = [str(ROOT / "build/dev" / test)]
    if lock and test == VIEWPORT:
        command = ["flock", lock, *command]
    done = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=1800)
    # doctest heads a case's messages as it does its errors, so only a part with an error counts.
    parts = re.split(r"TEST CASE:\s+", done.stdout + done.stderr)[1:]
    return done.returncode != 0, sorted({part.splitlines()[0] for part in parts if "ERROR:" in part})


def main():
    lock = sys.argv[1] if len(sys.argv) > 1 else None
    lines, bad = [], 0
    for name, path, old, new, test in MUTATIONS:
        file = ROOT / path
        original = file.read_text()
        if original.count(old) != 1:
            sys.exit(f"{name}: the snippet is in {path} {original.count(old)} times")
        try:
            file.write_text(original.replace(old, new))
            noticed, failed = judge(test, lock)
        finally:
            file.write_text(original)
        word = {True: "noticed", False: "SURVIVED", None: "DID NOT BUILD"}[noticed]
        bad += noticed is not True
        lines.append(f"{word:<9} {name}\n" + "".join(f"            {case}\n" for case in failed))
        print(lines[-1], flush=True)
    (HERE / "falsification.txt").write_text("\n".join(lines))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
