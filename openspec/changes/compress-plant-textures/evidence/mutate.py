#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the plants' compressed images.

Each mutation replaces one exact snippet, runs the named test, and restores the file. One that no test
notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/compress-plant-textures/evidence/mutate.py
Needs a configured `build/dev`, and a Vulkan device for the shader's and the last.
"""
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
COOK = "samples/plants/cook_plants.cpp"
IMAGES = "samples/plants/plant_images.cpp"
SET = "samples/plants/plant_set.cpp"
DECODE = "tools/import/src/block_decode.cpp"
SHADER = "src/rendering/foliage_surface/shaders/foliage_surface.slang"
SPIRV = "src/rendering/foliage_surface/src/foliage_surface_spirv.h"
RENDER = "samples/13-rts-api/host/map_render.cpp"
PLANTS = ("cy_test_integration_third_person_plants", "integration.third_person_plants")
CODECS = ("cy_test_unit_import", "unit.import")
SURFACE = ("cy_test_render_foliage_surface", "render.foliage_surface")
LEVELS = ("cy_test_unit_rendering_foliage_surface", "unit.rendering_foliage_surface")
MIPS = "src/rendering/foliage_surface/src/coverage_mips.cpp"
DRAWN = ("cy_test_smoke_rts_api_map", "smoke.rts_api_map")

MUTATIONS = [
    ("the normal is cooked as BC7", COOK, "ImageFormat::Bc5, std::move(normal)",
     "ImageFormat::Bc7, std::move(normal)", PLANTS),
    ("openness is cooked from the slope", COOK, "openness.mips[texel + 2U]", "openness.mips[texel + 1U]", PLANTS),
    ("a leaf's mips lose their coverage", COOK, "cut_out ? plants::kLeafCutoff : 0.0F",
     "cut_out ? 0.0F * plants::kLeafCutoff : 0.0F", PLANTS),
    ("a device without BC4 is given blocks", IMAGES, "Format::Bc5Unorm, Format::Bc4Unorm}", "Format::Bc5Unorm}",
     PLANTS),
    ("a decoded normal keeps one channel of two", IMAGES, "image.mips.data() + (texel * blocks->channels));",
     "image.mips.data() + texel);", PLANTS),
    ("an unknown format is read", SET, "if (format > static_cast<u32>(ImageFormat::Bc4)) {",
     "if (format > 64U + static_cast<u32>(ImageFormat::Bc4)) {", PLANTS),
    ("BC4's blocks are read sixteen bytes apart", DECODE, "format == TextureFormat::BC4 ? 8U : 16U",
     "format == TextureFormat::BC4 ? 16U : 16U", CODECS),
    ("the sRGB curve stops short of its root", MIPS, "step < 40U", "step < 3U", LEVELS),
    ("openness is read from the normal's image", SHADER, "cyMaterialSampleTexture(sky, input.uv).r",
     "cyMaterialSampleTexture(relief, input.uv).b", SURFACE),
    ("the slope is not read", SHADER, "cyMaterialSampleTexture(relief, input.uv).xy * 2.0 - 1.0",
     "cyMaterialSampleTexture(relief, input.uv).xy * 0.0", SURFACE),
    ("--uncompressed-plants draws from blocks", RENDER, "const bool blocks = !options.uncompressed_plants &&",
     "const bool blocks = (options.uncompressed_plants || true) &&", DRAWN),
]


def run(target):
    build, test = target
    made = subprocess.run(["cmake", "--build", "build/dev", "-j", "9", "--target", build, "cy_cooked_plants",
                           "cy_sample_rts-api"], cwd=ROOT, capture_output=True, text=True)
    if made.returncode != 0:
        return "does not build"
    ran = subprocess.run(["ctest", "--test-dir", "build/dev", "-R", f"^{test}$"], cwd=ROOT, capture_output=True,
                         text=True)
    return "passes" if ran.returncode == 0 else "fails"


def compile_shader():
    subprocess.run([sys.executable, "src/rendering/foliage_surface/shaders/regenerate.py", "--slangc",
                    "build/dev/Development/bin/slangc"], cwd=ROOT, check=True, capture_output=True)


def main():
    lines, survived = [], 0
    for name, path, before, after, target in MUTATIONS:
        source, spirv = ROOT / path, ROOT / SPIRV
        original, compiled = source.read_text(), spirv.read_text()
        if original.count(before) != 1:
            sys.exit(f"{name}: the snippet is in {path} {original.count(before)} times")
        try:
            source.write_text(original.replace(before, after))
            if path == SHADER:
                compile_shader()
            result = run(target)
        finally:
            source.write_text(original)
            if path == SHADER:
                spirv.write_text(compiled)
        caught = result == "fails"
        survived += not caught
        lines.append(f"{'CAUGHT  ' if caught else 'SURVIVED'}  {name}: {target[1]} {result}")
        print(lines[-1], flush=True)
    for target in (PLANTS, CODECS, LEVELS, SURFACE, DRAWN):
        lines.append(f"{target[1]} unchanged: {run(target)}")
        print(lines[-1], flush=True)
    (HERE / "falsification.txt").write_text("\n".join(lines) + "\n")
    sys.exit(1 if survived else 0)


if __name__ == "__main__":
    main()
