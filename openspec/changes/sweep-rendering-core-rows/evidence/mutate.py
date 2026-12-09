#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the rendering-architecture, rendering-forward-clustered,
rendering-lighting-and-shadows and rendering-geometry-and-resources requirement sweep.

Every `test:` entry the sweep keeps for these rows in tools/roadmap/requirements-coverage.toml
names ONE case. A mapping is done when the behaviour its requirement names has been deleted and that
case went red. Each mutation below replaces one exact snippet (which must occur once), regenerates
the module's committed SPIR-V and MSL when the snippet is shader source, rebuilds the named test
target in `build/dev`, runs the NAMED case alone, and restores every file it touched (the source by
its bytes, the regenerated headers from HEAD), verified by md5. A mutation whose case still passes
is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt beside this
file.

Run after `just build-engine --profile dev`; the device cases need a Vulkan device:
    python3 openspec/changes/sweep-rendering-core-rows/evidence/mutate.py [name...]
"""
import hashlib
import os
import pathlib
import re
import signal
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
OUT = HERE / "falsification.txt"
BUILD = ROOT / "build/dev"
SLANGC = BUILD / "Development/bin/slangc"
TIMEOUT_S = 600
JOBS = os.environ.get("CY_JOBS", "4")

LIGHTS_GPU_REGEN = "src/rendering/lights_gpu/shaders/regenerate.py"
FRAME_REGEN = "src/rendering/pipeline/shaders/regenerate.py"

# --- rendering-architecture -----------------------------------------------------------------------
UNIT_EXTRACT = ("cy_test_unit_render_extract",)
UNIT_SERVER = ("cy_test_unit_render_server",)
ARCH_MUTATIONS = [
    ("ra01_every_chunk_reextracted", "Simulation-to-render snapshot",
     "src/rendering/scene/src/extract.cpp",
     "    const bool filter = extracted_once_;", "    const bool filter = false;",
     UNIT_EXTRACT, "a static crowd is skipped whole and only the chunks that changed are re-read"),
    ("ra02_each_view_prepares_again", "Frame structure", "src/servers/render/src/server.cpp",
     "        ++stats.instances_visible;\n",
     "        ++stats.instances_visible;\n"
     "        (void)const_cast<Scene*>(target)->gpu.mark_dirty(InstanceRange{slot, 1U});\n",
     UNIT_SERVER, "two views of one scene draw from one prepared instance set, not one each"),
    ("ra03_no_stable_tie_break", "Deterministic submission order",
     "src/servers/render/src/sort.cpp",
     "    if (a.stable_id != b.stable_id) {\n        return a.stable_id < b.stable_id;\n    }\n", "",
     UNIT_SERVER, "the sorted order does not depend on the order the draws were published in"),
]

# --- rendering-forward-clustered ------------------------------------------------------------------
UNIT_FORWARD = ("cy_test_unit_render_forward",)
FORWARD_MUTATIONS = [
    ("fc01_linear_slices", "Cluster grid", "src/rendering/forward/src/cluster.cpp",
     "    const f32 slice = (std::log2(depth) * grid.slice_scale) + grid.slice_bias;",
     "    const f32 slice = (depth - grid.near_plane) * static_cast<f32>(grid.dimensions[2]) /\n"
     "                      (grid.far_plane - grid.near_plane);",
     UNIT_FORWARD, "depth slices are exponential: thin near the camera, thick far away"),
    ("fc02_radix_ignores_the_top_of_the_key", "Draw sorting",
     "src/rendering/forward/src/draw_list.cpp",
     "constexpr u32 kRadixDigits = 20;", "constexpr u32 kRadixDigits = 16;",
     UNIT_FORWARD, "sorting groups the draws it promises to group"),
    ("fc03_new_instance_previous_is_identity", "Instance data",
     "src/servers/render/src/server.cpp",
     "        write_previous_transform(gpu, desc.transform);\n",
     "        write_previous_transform(gpu, Transform{});\n",
     UNIT_SERVER, "an instance created away from the origin starts with zero velocity"),
    ("fc04_sky_after_transparency", "Pass order", "src/rendering/forward/src/frame.cpp",
     ("    if (features.sky) {\n        stage(FramePassKind::Sky, \"sky\", declare_sky(graph, state));\n    }\n"
      "    // 7.\n",
      "        stage(FramePassKind::Transparent, \"transparent\", declare_transparent(graph, state));\n    }\n"
      "    state.current_color = state.shading_target;\n"),
     ("    // 7.\n",
      "        stage(FramePassKind::Transparent, \"transparent\", declare_transparent(graph, state));\n    }\n"
      "    if (features.sky) {\n        stage(FramePassKind::Sky, \"sky\", declare_sky(graph, state));\n    }\n"
      "    state.current_color = state.shading_target;\n"),
     UNIT_FORWARD, "a plain frame declares the specification's stages, in its order"),
]

# --- rendering-lighting-and-shadows ---------------------------------------------------------------
LIGHTING = "src/rendering/lighting/src"
UNIT_LIGHTING = ("cy_test_unit_render_lighting",)
INT_LIGHTING_REFERENCE = ("cy_test_integration_render_lighting_reference",)
UNIT_SHADOWS = ("cy_test_unit_render_shadows",)
RENDER_AREA_LIGHTS = ("cy_test_render_area_lights",)
RENDER_MANY_LIGHTS = ("cy_test_render_many_lights",)
LIGHTING_MUTATIONS = [
    ("ls01_exposure_not_exponential", "Physical light units", f"{LIGHTING}/units.cpp",
     "    return 1.0F / (1.2F * std::exp2(exposure_value));",
     "    return 1.0F / (1.2F * exposure_value);",
     UNIT_LIGHTING, "a physically-configured scene exposes without per-light tuning"),
    ("ls02_polygon_integral_scaled", "Area light evaluation", f"{LIGHTING}/area.cpp",
     "        sum += edge_integral(working[index], working[(index + 1U) % clipped]);\n    }\n"
     "    return sum / (2.0F * math::kPi);",
     "        sum += edge_integral(working[index], working[(index + 1U) % clipped]);\n    }\n"
     "    return sum * 1.05F / (2.0F * math::kPi);",
     INT_LIGHTING_REFERENCE,
     "area reference: the diffuse term matches the numeric integral to within 2%"),
    ("ls03_shortfall_uncounted", "Shadow atlas allocation", f"{LIGHTING}/shadow_atlas.cpp",
     "            ++stats_.shortfall;\n            return fail(",
     "            return fail(",
     UNIT_LIGHTING, "an oversubscribed atlas reports the shortfall instead of corrupting a tile"),
    ("ls04_splits_uniform_only", "Directional shadow cascades", f"{LIGHTING}/cascades.cpp",
     "        out[index] = (blend * logarithmic) + ((1.0F - blend) * uniform);",
     "        out[index] = uniform + (0.0F * logarithmic * blend);",
     UNIT_LIGHTING, "cascade splits blend the logarithmic and uniform distributions"),
    ("ls05_channels_ignored_at_assignment", "Light channels", f"{LIGHTING}/channels.cpp",
     "        for (u32 index = 0; index < candidate_count; ++index) {\n"
     "            if (!channels_intersect(candidate_channels[index], receiver_channels)) {\n"
     "                continue;\n            }\n            bool already = false;",
     "        for (u32 index = 0; index < candidate_count; ++index) {\n            bool already = false;",
     UNIT_LIGHTING, "channels: a character-only key light is not assigned to world geometry"),
    ("ls06_bound_drops_unreported", "Light culling and limits", f"{LIGHTING}/channels.cpp",
     "    stats.rejected_by_bound = eligible > stats.assigned ? eligible - stats.assigned : 0U;",
     "    stats.rejected_by_bound = 0U * eligible;",
     UNIT_LIGHTING, "channels: the bound drops the same lights twice, and says which reason"),
    ("ls07_every_page_on_face_zero", "Point and spot shadow projection",
     "src/rendering/shadows/src/address_space.cpp",
     "                page.face = first_face;", "                page.face = 0U * first_face;",
     UNIT_SHADOWS,
     "a point light's caster lands on its own cube face, and no other face is asked for"),
    ("ls08_cookie_scroll_unwrapped", "Light functions and cookies",
     f"{LIGHTING}/light_functions.cpp",
     "    projection.scroll_uv =\n        Vec2{wrap_unit(projection.scroll_uv.x), wrap_unit(projection.scroll_uv.y)};\n",
     "",
     INT_LIGHTING_REFERENCE,
     "cookies: a directional cloud cookie is the same at any altitude and costs no shadow"),
    ("ls09_area_specular_half_vector_is_the_normal", "Area lights are lights the frame carries",
     "src/rendering/shaders/cy/light.slang",
     "    let half = unitOr(view + polygon.direction, normal);\n", "    let half = normal;\n",
     RENDER_AREA_LIGHTS,
     "(b) every lit floor pixel is the host's area shading, diffuse and specular", FRAME_REGEN),
    ("ls10_static_light_drawn", "Light mobility reaches the frame",
     "src/rendering/assembly/src/frame_assembly.cpp",
     "        if (light.mobility == render::LightMobility::Static) {\n", "        if (false) {\n",
     RENDER_AREA_LIGHTS,
     "(d) a static light costs the frame nothing; stationary and movable are the frame's"),
    ("ls11_device_sphere_halved", "Cluster lists are assigned on the device",
     "src/rendering/lights_gpu/shaders/light_assignment.slang",
     "            gSphere[thread.x] = float4(element.viewPosition, element.radius);\n",
     "            gSphere[thread.x] = float4(element.viewPosition, element.radius * 0.5);\n",
     RENDER_MANY_LIGHTS, "(a) the device's lists are the host's, less the lights that miss the tile",
     LIGHTS_GPU_REGEN),
    ("ls12_candidate_pdf_ignored", "The stochastic many-light path is a device frame",
     "src/rendering/lights_gpu/shaders/many_lights.slang",
     "    let weight = target / sourcePdf;\n", "    let weight = target;\n",
     RENDER_MANY_LIGHTS, "(d) the stochastic estimate is unbiased against a sum over every light",
     LIGHTS_GPU_REGEN),
    ("ls13_transient_fade_linear", "Lights a game spawns for a moment",
     f"{LIGHTING}/transient_lights.cpp",
     "    return remaining * remaining;\n}", "    return remaining;\n}",
     UNIT_LIGHTING, "transient lights: a flash fades over its life and is freed when it ends"),
]

# --- rendering-geometry-and-resources -------------------------------------------------------------
GEOMETRY = "src/servers/render/geometry/src"
UNIT_GEOMETRY = ("cy_test_unit_render_geometry",)
RENDER_SKINNED = ("cy_test_render_skinned_frame",)
GEOMETRY_MUTATIONS = [
    ("rg01_always_quantise", "Vertex compression", "src/servers/render/src/mesh.cpp",
     "    return position_quantisation_error(bounds) <= tolerance_world_units;",
     "    return position_quantisation_error(bounds) <= tolerance_world_units * 1.0e6F;",
     UNIT_SERVER, "a very large mesh is not quantised, and the number says why"),
    ("rg02_mesh_not_compared", "Instancing", "src/servers/render/src/mesh.cpp",
     "        return a.pipeline == b.pipeline && a.material == b.material && a.mesh == b.mesh &&",
     "        return a.pipeline == b.pipeline && a.material == b.material &&",
     UNIT_SERVER,
     "adjacent draws sharing pipeline, material and mesh merge into one instanced batch"),
    ("rg03_shadow_pass_draws_bind_pose", "Skinning",
     "src/rendering/pipeline/src/frame_recorder.cpp",
     "        if (draw.skinned()) {\n",
     "        if (draw.skinned() && pipeline != FramePipelineKind::Shadow) {\n",
     RENDER_SKINNED, "(c) the shadow pass draws the skinned limb into the directional map"),
    ("rg04_negative_weight_inactive", "Blend shapes", f"{GEOMETRY}/skinning.cpp",
     "        if (magnitude <= threshold) {\n            continue;",
     "        if (weights_[shape] <= threshold + (0.0F * magnitude)) {\n            continue;",
     UNIT_GEOMETRY, "blend shapes: only the active shapes' deltas are read"),
    ("rg05_ring_never_advances", "Procedural and dynamic geometry", f"{GEOMETRY}/resources.cpp",
     "    slice_ = frames_ == 0 ? 0 : static_cast<u32>(frame % frames_);",
     "    slice_ = 0U * static_cast<u32>(frame);",
     UNIT_GEOMETRY, "geometry ring: each frame writes its own slice, and the peak is remembered"),
    ("rg06_released_without_waiting", "Resource residency and lifetime",
     f"{GEOMETRY}/resources.cpp",
     "        if (entry.released_frame + frames_in_flight_ > completed_frame) {",
     "        if (entry.released_frame > completed_frame) {",
     UNIT_GEOMETRY, "ledger: a resource is released only after the frames in flight complete"),
]

MUTATIONS = ARCH_MUTATIONS + FORWARD_MUTATIONS + LIGHTING_MUTATIONS + GEOMETRY_MUTATIONS


def md5(path: pathlib.Path) -> str:
    return hashlib.md5(path.read_bytes()).hexdigest()


def build(targets) -> subprocess.CompletedProcess:
    return subprocess.run(["cmake", "--build", str(BUILD), "-j", JOBS, "--target", *targets],
                          capture_output=True, text=True, timeout=TIMEOUT_S * 3)


def regenerate(script: str) -> subprocess.CompletedProcess:
    return subprocess.run([sys.executable, str(ROOT / script), "--slangc", str(SLANGC)],
                          capture_output=True, text=True, timeout=TIMEOUT_S, cwd=ROOT)


def modified_tracked_files() -> set[str]:
    listed = subprocess.run(["git", "diff", "--name-only"], capture_output=True, text=True,
                            cwd=ROOT, check=True)
    return {line for line in listed.stdout.splitlines() if line}


def run_case(target: str, case: str) -> subprocess.CompletedProcess:
    binary = next(BUILD.rglob(target), None)
    if binary is None:
        raise SystemExit(f"no binary {target} under {BUILD}")
    # doctest splits a filter on commas, so a case whose name has one is escaped.
    escaped = case.replace(",", "\\,")
    return subprocess.run([str(binary), f"--test-case={escaped}"], capture_output=True, text=True,
                          timeout=TIMEOUT_S, cwd=binary.parent)


def summary(output: str) -> list[str]:
    lines = [line for line in output.splitlines() if "test cases:" in line or "ERROR" in line]
    return lines[:4]


def verdict_of(target: str, case: str) -> list[str]:
    try:
        ran = run_case(target, case)
    except subprocess.TimeoutExpired:
        return [f"TIMEOUT   the case did not finish in {TIMEOUT_S} s"]
    lines = summary(ran.stdout + ran.stderr)
    ran_nothing = any(re.search(r"test cases:\s*\d+ \|\s*0 passed \|\s*0 failed", line)
                      for line in lines)
    verdict = "NO-CASE " if ran_nothing else ("KILLED  " if ran.returncode != 0 else "SURVIVED")
    return [f"{verdict}  {lines[0].strip() if lines else ''}"] + \
        [f"          {line.strip()[:160]}" for line in lines[1:]]


def restore_generated(before: set[str], rel: str) -> None:
    for generated in sorted(modified_tracked_files() - before - {rel}):
        subprocess.run(["git", "checkout", "--", generated], cwd=ROOT, check=True)


def apply(mutation) -> list[str]:
    name, requirement, rel, before, after, targets, case = mutation[:7]
    regen = mutation[7] if len(mutation) > 7 else None
    path = ROOT / rel
    original = path.read_text()
    digest = md5(path)
    # A mutation is one replacement, or a tuple of them applied in order (a MOVE is two).
    pairs = list(zip(before, after)) if isinstance(before, tuple) else [(before, after)]
    mutated = original
    report = [f"== {name}: {rel}", f"   requirement: {requirement}", f"   case: {case}"]
    for old, new in pairs:
        if mutated.count(old) != 1:
            raise SystemExit(f"{name}: the snippet occurs {mutated.count(old)} times in {rel}")
        mutated = mutated.replace(old, new)
        report += [f"<  {line}" for line in old.splitlines()]
        report += [f">  {line}" for line in new.splitlines()]
    dirty_before = modified_tracked_files()
    try:
        path.write_text(mutated)
        if regen is not None:
            regenerated = regenerate(regen)
            if regenerated.returncode != 0:
                report.append("REGEN-FAILED")
                report += [f"          {line[:160]}" for line in regenerated.stderr.splitlines()[-3:]]
                return report
        built = build(targets)
        if built.returncode != 0:
            errors = [l.replace(f"{ROOT}/", "") for l in built.stdout.splitlines() if "error:" in l][:2]
            report.append("BUILD-FAILED")
            report += [f"          {line.strip()[:160]}" for line in errors]
        else:
            report += verdict_of(targets[0], case)
    finally:
        path.write_text(original)
        if regen is not None:
            restore_generated(dirty_before, rel)
        report.append("RESTORED md5 ok" if md5(path) == digest and
                      modified_tracked_files() == dirty_before else "RESTORED md5 MISMATCH")
    return report


def stop_on_signal(signum, frame) -> None:
    # A terminated run still restores the mutated file: `apply`'s `finally` runs on SystemExit.
    raise SystemExit(f"stopped by signal {signum}")


def main(argv: list[str]) -> int:
    signal.signal(signal.SIGTERM, stop_on_signal)
    chosen = [m for m in MUTATIONS if not argv or m[0] in argv]
    lines = ["Mutations that turn the rendering-architecture, rendering-forward-clustered,",
             "rendering-lighting-and-shadows and rendering-geometry-and-resources mapped cases red,",
             "Development profile, Linux, NVIDIA RTX 5060 (Vulkan). Each was applied, its shaders",
             "regenerated where it is shader source, its test target rebuilt, the named case run",
             "alone, and every touched file restored and md5-verified.", ""]
    failed = False
    for mutation in chosen:
        report = apply(mutation)
        print("\n".join(report), flush=True)
        lines += report + [""]
        failed |= any(l.startswith(("SURVIVED", "NO-CASE", "TIMEOUT", "BUILD-FAILED",
                                    "REGEN-FAILED", "RESTORED md5 MISMATCH")) for l in report)
    # Rebuild once more so the tree is left matching the sources.
    build(sorted({t for m in chosen for t in m[5]}))
    if not argv:
        OUT.write_text("\n".join(lines) + "\n")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
