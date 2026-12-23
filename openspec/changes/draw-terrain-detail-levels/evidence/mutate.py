#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for terrain detail levels.

Each mutation replaces one exact snippet, builds and runs the named test, and restores the file. One that
no test notices is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt.

Run: python3 openspec/changes/draw-terrain-detail-levels/evidence/mutate.py [<lock file for the GPU>]
Needs a configured `build/dev` and a Vulkan device.
"""
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
DETAIL = "src/terrain/src/detail.cpp"
ASSEMBLY = "src/rendering/assembly/src/frame_assembly.cpp"
RECORDER = "src/rendering/pipeline/src/frame_recorder.cpp"
EDITOR = "samples/05b-editor-window/runtime/authored_frame.cpp"

TILES = "cy_test_integration_terrain_detail"
FRAME = "cy_test_integration_render_assembly"
VIEWPORT = "cy_test_smoke_editor_terrain_detail"

MUTATIONS = [
    ("the finer tile keeps every vertex of a shared edge", DETAIL, "        j &= ~1U;\n", "", TILES),
    ("a corner's flat triangle is dropped", DETAIL,
     "    return out.append({indices, 6});",
     "    const bool flat = coarser != 0 && i == kTileQuads - 1 && j == kTileQuads - 1;\n"
     "    return out.append({indices, flat ? usize{3} : usize{6}});", TILES),
    ("neighbours may be two levels apart", DETAIL,
     "(nodes[node].open ? 0U : 1U)", "(nodes[node].open ? 0U : 2U)", TILES),
    ("a coarser tile may stand beside an open one", DETAIL,
     "(nodes[node].open ? 0U : 1U)", "1U", TILES),
    ("the error is a tenth of what it is", DETAIL,
     "worst = std::max(worst, std::fabs(", "worst = std::max(worst, 0.1F * std::fabs(", TILES),
    ("the hysteresis is not applied", DETAIL,
     "was_split ? 1.0F - policy.hysteresis : 1.0F", "was_split ? 1.0F : 1.0F", TILES),
    ("a tile partly outside the terrain is drawn", DETAIL,
     "    if (!node.whole) {\n        return true;\n    }\n", "", TILES),
    ("an update forgets the coarser tiles", DETAIL,
     "        if (nodes_[node].whole) {\n            copy_to_ancestor(lattice, tile, node);\n        }",
     "        if (nodes_[node].whole && level == 1) {\n            copy_to_ancestor(lattice, tile, node);\n        }",
     TILES),
    ("a hole is closed in a tile's own triangles", DETAIL,
     "if (lattice.holes[first + (j * stride * row) + (i * stride)] != 0) {",
     "if (lattice.holes[first + (j * stride * row) + (i * stride)] > 1) {", TILES),
    ("the quad limit is ignored", DETAIL,
     "return policy.max_quad_pixels > 0.0F &&", "return policy.max_quad_pixels < 0.0F &&", TILES),
    ("the casters the camera saw are drawn twice", ASSEMBLY,
     "if (seen_[caster.slot] == 0) {", "if (seen_[caster.slot] <= 1) {", FRAME),
    ("the shadow pass draws only what the camera sees", RECORDER,
     "    draw_items(recorder, context, FramePipelineKind::Shadow, recorder.assembly()->unseen_casters(),\n"
     "               draws);\n", "", VIEWPORT),
    ("the editor gives no shadow view", EDITOR,
     "        view.shadow_casters = &casters;\n", "", VIEWPORT),
    ("a tile is drawn with another tile's vertices", EDITOR,
     "        out.vertex_offset += static_cast<i32>(patch.vertex_offset);\n", "", VIEWPORT),
]


def run(target, lock):
    built = subprocess.run(["ninja", "-C", "build/dev", "-j", "6", target], cwd=ROOT,
                           capture_output=True, text=True)
    if built.returncode != 0:
        return "DOES NOT BUILD", built.stdout[-600:]
    found = [p for p in (ROOT / "build/dev").rglob(target) if p.is_file()]
    command = [str(found[0])]
    if lock and target != TILES:
        command = ["flock", lock] + command
    ran = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    failed = re.findall(r"TEST CASE:\s*(.+)", ran.stdout + ran.stderr)
    if ran.returncode == 0:
        return "SURVIVED", ""
    return "CAUGHT", failed[0].strip() if failed else f"exit {ran.returncode}"


def main():
    lock = sys.argv[1] if len(sys.argv) > 1 else None
    lines, bad = [], 0
    for name, file, before, after, target in MUTATIONS:
        path = ROOT / file
        text = path.read_text()
        if text.count(before) < 1:
            lines.append(f"NOT APPLIED  {name}")
            bad += 1
            continue
        try:
            path.write_text(text.replace(before, after, 1))
            verdict, detail = run(target, lock)
        finally:
            path.write_text(text)
        bad += verdict != "CAUGHT"
        lines.append(f"{verdict:<9} {name}\n          {target}: {detail}")
        print(lines[-1], flush=True)
    for target in sorted({mutation[4] for mutation in MUTATIONS}):
        verdict, _ = run(target, lock)
        lines.append(f"unmutated {target}: {'passes' if verdict == 'SURVIVED' else verdict}")
        bad += verdict != "SURVIVED"
    (HERE / "falsification.txt").write_text("\n".join(lines) + "\n")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
