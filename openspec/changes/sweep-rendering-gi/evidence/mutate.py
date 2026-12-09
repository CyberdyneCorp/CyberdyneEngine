#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the rendering-global-illumination requirement sweep.

Every `test:` entry the sweep keeps for these rows in tools/roadmap/requirements-coverage.toml
names ONE case. A mapping is done when the behaviour its requirement names has been deleted and that
case went red. Each mutation below replaces one exact snippet (which must occur once), regenerates
the module's committed SPIR-V and MSL when the snippet is shader source, rebuilds the named test
target in `build/dev`, runs the NAMED case alone, and restores every file it touched (the source by
its bytes, the regenerated headers from HEAD), verified by md5. A mutation whose case still passes
is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt beside this
file.

Run after `just build-engine --profile dev`; the device cases need a Vulkan device:
    python3 openspec/changes/sweep-rendering-gi/evidence/mutate.py [name...]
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

# --- rendering-global-illumination ---------------------------------------------------------------
GI = "src/rendering/gi/src"
UNIT_GI = ("cy_test_unit_render_gi",)
PIPELINE = ("cy_test_integration_render_gi_pipeline",)
DIAGNOSTICS = ("cy_test_integration_render_gi_diagnostics",)
VOLUMES = ("cy_test_integration_render_gi_volumes",)
EMISSIVE = ("cy_test_integration_render_gi_emissive",)

GI_MUTATIONS = [
    ("gi01_invalidations_never_serviced", "Engine-owned illumination architecture", f"{GI}/system.cpp",
     "        report.invalidations_serviced += 1;\n", "",
     PIPELINE, "a frame runs every subsystem and the software tier answers on this machine"),
    ("gi02_lightmap_takes_the_dynamic_bounce", "GI strategy layers", f"{GI}/resolve.cpp",
     "            // surface with neither takes the dynamic sources.\n            if (surface_has_lightmap) {\n"
     "                return kDynamicDiffuseSources | source_bit(RadianceSource::IrradianceVolume);",
     "            // surface with neither takes the dynamic sources.\n            if (surface_has_lightmap) {\n"
     "                return source_bit(RadianceSource::IrradianceVolume);",
     UNIT_GI, "a lightmapped surface takes one bounce and not two"),
    ("gi03_ingest_touches_every_surfel", "The GI scene", f"{GI}/scene.cpp",
     "    last_touched_ = surfels.size();\n", "    last_touched_ = surfel_count();\n",
     PIPELINE, "a cell streams in and out and touches only its own surfels"),
    ("gi04_cache_ignores_albedo", "Surface cache", f"{GI}/surface_cache.cpp",
     "    const Vec3 reflected{page.albedo.x * page.direct.x, page.albedo.y * page.direct.y,\n"
     "                         page.albedo.z * page.direct.z};",
     "    const Vec3 reflected{page.direct.x, page.direct.y, page.direct.z};",
     PIPELINE, "a traced hit is a cache lookup and the red wall bleeds"),
    ("gi05_field_never_reuses_a_brick", "Distance field representation", f"{GI}/distance_field.cpp",
     "    if (existing != nullptr && !existing->stale) {", "    if (false && existing != nullptr && !existing->stale) {",
     PIPELINE, "the camera translates and only the newly exposed region is re-solved"),
    ("gi06_probe_visibility_ignored", "Radiance cache", f"{GI}/radiance_cache.cpp",
     "f32 RadianceCache::visibility_weight(const Probe& entry, Vec3 query) const noexcept {\n",
     "f32 RadianceCache::visibility_weight(const Probe& entry, Vec3 query) const noexcept {\n"
     "    if (entry.position.x == entry.position.x) {\n        (void)query;\n        return 1.0F;\n    }\n",
     PIPELINE, "a probe on the far side of a wall does not leak into a query"),
    ("gi07_update_budget_ignored", "Probe update scheduling", f"{GI}/radiance_cache.cpp",
     "context.converged ? ranked.size() : std::min<usize>(ranked.size(), context.budget);",
     "context.converged ? ranked.size() : ranked.size();",
     PIPELINE, "probe updates are budgeted, prioritised and bounded in age"),
    ("gi08_change_marks_the_whole_window", "Incremental invalidation", f"{GI}/distance_field.cpp",
     "        const i32 min_x = floor_div(region.min.x, level.brick_size) - 1;\n"
     "        const i32 min_y = floor_div(region.min.y, level.brick_size) - 1;\n"
     "        const i32 min_z = floor_div(region.min.z, level.brick_size) - 1;\n"
     "        const i32 max_x = floor_div(region.max.x, level.brick_size) + 1;\n"
     "        const i32 max_y = floor_div(region.max.y, level.brick_size) + 1;\n"
     "        const i32 max_z = floor_div(region.max.z, level.brick_size) + 1;\n",
     "        const i32 min_x = floor_div(region.min.x, level.brick_size) - 32;\n"
     "        const i32 min_y = floor_div(region.min.y, level.brick_size) - 32;\n"
     "        const i32 min_z = floor_div(region.min.z, level.brick_size) - 32;\n"
     "        const i32 max_x = floor_div(region.max.x, level.brick_size) + 32;\n"
     "        const i32 max_y = floor_div(region.max.y, level.brick_size) + 32;\n"
     "        const i32 max_z = floor_div(region.max.z, level.brick_size) + 32;\n",
     PIPELINE, "a door that opens invalidates what it touched and nothing else"),
    ("gi09_offscreen_ray_keeps_confidence", "Screen-space tracing", f"{GI}/tracing.cpp",
     "            // edge and a higher tier or cached source SHALL take over smoothly.\"\n"
     "            sample.confidence = 0.0F;",
     "            // edge and a higher tier or cached source SHALL take over smoothly.\"\n"
     "            sample.confidence = 0.5F;",
     PIPELINE, "a ray that leaves the viewport reports no confidence at all"),
    ("gi10_confident_screen_hit_escalates", "Tracing tiers and selection", f"{GI}/tracing.cpp",
     "        if (screen.confidence >= config_.escalation_threshold) {",
     "        if (screen.confidence >= config_.escalation_threshold * 4.0F) {",
     PIPELINE, "the cheapest tier that can answer is the one that runs"),
    ("gi11_sources_selected_not_combined", "Sample confidence", f"{GI}/resolve.cpp",
     "            result.dominant = sample.source;\n",
     "            result.dominant = sample.source;\n            total = sample.radiance * weight;\n"
     "            total_weight = weight;\n",
     UNIT_GI, "sources are combined by confidence, not selected between"),
    ("gi12_bounce_ignores_albedo", "Dynamic diffuse global illumination", f"{GI}/surface_cache.cpp",
     "        page.accumulated = Vec3{page.albedo.x * incoming.x, page.albedo.y * incoming.y,\n"
     "                                page.albedo.z * incoming.z};",
     "        page.accumulated = Vec3{incoming.x, incoming.y, incoming.z};",
     PIPELINE, "indirect diffuse is answered, and each wall tints the floor beside it"),
    ("gi13_rough_surface_traces_rays", "Reflections share the illumination infrastructure", f"{GI}/reflections.cpp",
     "    if (roughness >= thresholds.cache_min_roughness) {", "    if (roughness > 1.0F) {",
     PIPELINE, "reflections take the same tiers and the roughness rule decides the cost"),
    ("gi14_capture_ignores_its_texel_budget", "Reflection probes", f"{GI}/reflections.cpp",
     "    u32 remaining = context.texel_budget;", "    u32 remaining = context.texel_budget * 64U;",
     PIPELINE, "a reflection probe is captured amortised and re-aimed by box projection"),
    ("gi14b_no_box_projection", "Reflection probes", f"{GI}/reflections.cpp",
     "        if (probe.box_projection && probe.is_box) {", "        if (false && probe.box_projection) {",
     PIPELINE, "box projection re-aims the reflection at the wall rather than at infinity"),
    ("gi15_far_field_steps", "Far-field illumination", f"{GI}/resolve.cpp",
     "    return t * t * (3.0F - (2.0F * t));", "    return t >= 0.5F ? 1.0F : 0.0F;",
     UNIT_GI, "the far field transitions over a ramp rather than at a boundary"),
    ("gi16_two_levers_share_an_order", "GI budget and importance", f"{GI}/budget.cpp",
     "            schedule.reduction_order = 3;", "            schedule.reduction_order = 4;",
     UNIT_GI, "every declared lever prices its ladder and reduces in a declared order"),
    ("gi17_volume_density_ignored", "GI volumes", f"{GI}/gi_volume.cpp",
     "        settings.probe_density = lerp_toward(settings.probe_density, volume.probe_density, weight);",
     "        settings.probe_density = settings.probe_density;",
     VOLUMES, "an important interior gets more probes and more updates within one allocation"),
    ("gi18_converged_mode_never_entered", "Convergence and capture", f"{GI}/system.cpp",
     "    local.converged_mode = true;\n", "    local.converged_mode = false;\n",
     PIPELINE, "converged mode reaches a stable state and reports how far it is from one"),
    ("gi19_bake_seeds_black", "Offline path tracer and ground truth", f"{GI}/bake.cpp",
     "                    tracer.irradiance(probes[index].position, axis, settings));",
     "                    tracer.irradiance(probes[index].position, axis, settings) * 0.0F);",
     PIPELINE, "a bake seeds the caches so the first frame is not black"),
    ("gi20_dark_is_never_occluded", "Illumination diagnostics", f"{GI}/system.cpp",
     "luminance(query.diffuse.radiance) < settings.dark_luminance ? DarknessCause::Occluded",
     "luminance(query.diffuse.radiance) < settings.dark_luminance ? DarknessCause::Lit",
     DIAGNOSTICS, "why is this area dark: missing probes, invalidated, unconverged, occluded, or lit"),
    ("gi21_bright_emitter_never_promoted", "Emissive surfaces as illumination", f"{GI}/emissive.cpp",
     "        group.power >= settings.promotion_power && group.area_m2 <= settings.promotion_max_area_m2;",
     "        false && group.area_m2 <= settings.promotion_max_area_m2;",
     EMISSIVE, "a tiny bright emitter is promoted and lights the floor without fireflies"),
]

MUTATIONS = GI_MUTATIONS


def md5(path: pathlib.Path) -> str:
    return hashlib.md5(path.read_bytes()).hexdigest()


def build(targets) -> subprocess.CompletedProcess:
    return subprocess.run(["cmake", "--build", str(BUILD), "-j", JOBS, "--target", *targets],
                          capture_output=True, text=True, timeout=TIMEOUT_S * 3)


def regenerate(script) -> subprocess.CompletedProcess:
    # A module's regenerate.py takes `--slangc`; a tuple is a script and its own arguments.
    if isinstance(script, tuple):
        argv = [str(ROOT / script[0])] + [a.format(slangc=SLANGC) for a in script[1:]]
    else:
        argv = [str(ROOT / script), "--slangc", str(SLANGC)]
    return subprocess.run([sys.executable, *argv],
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
    lines = ["Mutations that turn the temporal-rendering and rendering-post-processing mapped cases red,",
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
