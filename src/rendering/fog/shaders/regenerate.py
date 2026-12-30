#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Recompile fog_march.slang and fog_backdrop.slang, and rewrite the two committed headers.

Run from anywhere; the paths are resolved from this file. `--slangc` is the compiler, normally the
one a Development build stages at <build>/Development/bin/slangc.

    python3 src/rendering/fog/shaders/regenerate.py --slangc build/dev/Development/bin/slangc

src/rendering/contact_shadows/shaders/regenerate.py is the same script for that module's dispatch.
The MSL carries no #line directives: with them the march of a moving camera is longer than the string
literal that MSVC and AppleClang take (`LITERAL_LIMIT` in tools/shaders/embedded_headers.py).
"""

import argparse
import pathlib
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
SHADERS = pathlib.Path("src/rendering/shaders")
# (output stem, source, entry point, stage, the arrays' name, defines): the froxel texture the frame
# reads, the atmosphere-table variant a consumer of `cy/aerial_perspective.slang` binds instead, the
# two that build on the frames before them, with a camera that stands and with one that moves, and
# the fog drawn over what no surface covers.
MARCH = "fog_march.slang"
BACKDROP = "fog_backdrop.slang"
MODULES = (
    ("volumetric_fog", MARCH, "cyVolumetricFog", "compute", "kVolumetricFog", ()),
    ("volumetric_fog_table", MARCH, "cyVolumetricFog", "compute", "kVolumetricFogTable",
     ("-D", "CY_FOG_AIR_TABLE=1")),
    ("volumetric_fog_history", MARCH, "cyVolumetricFog", "compute", "kVolumetricFogHistory",
     ("-D", "CY_FOG_HISTORY=1")),
    ("volumetric_fog_moving", MARCH, "cyVolumetricFog", "compute", "kVolumetricFogMoving",
     ("-D", "CY_FOG_HISTORY=2")),
    ("fog_backdrop_vertex", BACKDROP, "cyFogBackdropVertex", "vertex", "kFogBackdropVertex", ()),
    ("fog_backdrop_fragment", BACKDROP, "cyFogBackdropFragment", "fragment",
     "kFogBackdropFragment", ()),
)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--slangc", required=True)
    parser.add_argument("--clang-format", default="clang-format")
    args = parser.parse_args()
    source_dir = HERE.relative_to(ROOT)
    with tempfile.TemporaryDirectory() as scratch:
        out = pathlib.Path(scratch)
        spirv, msl = [], []
        for stem, name, entry, stage, array, defines in MODULES:
            source = str(source_dir / name)
            common = [args.slangc, source, "-I", str(SHADERS), *defines, "-entry", entry, "-stage",
                      stage]
            subprocess.run(common + ["-target", "spirv", "-profile", "spirv_1_5", "-o",
                                     str(out / f"{stem}.spv")], cwd=ROOT, check=True)
            subprocess.run(common + ["-target", "metal", "-line-directive-mode", "none", "-o",
                                     str(out / f"{stem}.metal")], cwd=ROOT, check=True)
            spirv.append(f"{array}Spirv={out / f'{stem}.spv'}")
            msl.append(f"{array}Msl={out / f'{stem}.metal'}")
        spirv_header = HERE.parent / "src" / "fog_spirv.h"
        msl_header = HERE.parent / "src" / "fog_msl.h"
        subprocess.run([sys.executable, str(HERE / "embed_spirv.py"), str(spirv_header)] + spirv,
                       check=True)
        subprocess.run([sys.executable, str(HERE / "embed_msl.py"), str(msl_header)] + msl,
                       check=True)
        subprocess.run([args.clang_format, "-i", str(spirv_header), str(msl_header)], cwd=ROOT,
                       check=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
