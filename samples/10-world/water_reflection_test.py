# SPDX-License-Identifier: MIT
"""Exercise the embedded Metal edge limiter on Clang hosts without a graphics device."""

from pathlib import Path
import re
import subprocess
import tempfile

# Only the float2 intrinsics used by the generated helper are needed here.
PRELUDE = """
#include <cassert>
#include <cmath>
using float2 = float __attribute__((ext_vector_type(2)));
using int2 = int __attribute__((ext_vector_type(2)));
float2 select(float2 a, float2 b, int2 c) { return c ? b : a; }
float2 abs(float2 x) { return __builtin_elementwise_abs(x); }
float2 min(float2 a, float2 b) { return __builtin_elementwise_min(a, b); }
float2 max(float2 a, float2 b) { return __builtin_elementwise_max(a, b); }
"""

CHECKS = """
int main() {
    const float2 extent = {1920, 1080};
    for (int room = 0; room <= 180; ++room) {
        float2 pixel = {float(room), float(1079 - room)};
        float previous = 0;
        for (int i = 0; i <= 1440; ++i) {
            float d = i / 16.f;
            float2 delta = boundedReflectionOffset_0(pixel, extent, float2{-d, d});
            assert(delta.x == -delta.y);
            assert(delta.y >= previous && delta.y - previous <= 0.06251f);
            assert(room == 0 ? delta.y == 0 : delta.y < room);
            if (2 * d <= room) assert(delta.y == d);
            float2 inward = boundedReflectionOffset_0(pixel, extent, float2{d, -d});
            assert(inward.x == d && inward.y == -d);
            previous = delta.y;
        }
    }
}
"""


def main():
    header = Path(__file__).parent / "shaders" / "water_msl.h"
    shader = header.read_text(encoding="utf-8")
    helper = re.search(r"float2 boundedReflectionOffset_0\(.*?\n}", shader, re.S)
    if not helper or shader.count("boundedReflectionOffset_0(") < 3:
        raise RuntimeError("Expected edge limiting in both detailed water paths")
    with tempfile.TemporaryDirectory() as directory:
        exe = Path(directory) / "edge"
        subprocess.run(
            ["clang++", "-std=c++20", "-x", "c++", "-", "-o", exe],
            input=PRELUDE + helper[0] + CHECKS, text=True, check=True,
        )
        subprocess.run([exe], check=True, cwd=directory)


if __name__ == "__main__":
    main()
