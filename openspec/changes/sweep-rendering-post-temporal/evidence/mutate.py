#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the temporal-rendering and rendering-post-processing requirement sweep.

Every `test:` entry the sweep keeps for these rows in tools/roadmap/requirements-coverage.toml
names ONE case. A mapping is done when the behaviour its requirement names has been deleted and that
case went red. Each mutation below replaces one exact snippet (which must occur once), regenerates
the module's committed SPIR-V and MSL when the snippet is shader source, rebuilds the named test
target in `build/dev`, runs the NAMED case alone, and restores every file it touched (the source by
its bytes, the regenerated headers from HEAD), verified by md5. A mutation whose case still passes
is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt beside this
file.

Run after `just build-engine --profile dev`; the device cases need a Vulkan device:
    python3 openspec/changes/sweep-rendering-post-temporal/evidence/mutate.py [name...]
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

GRADING_REGEN = "src/rendering/grading/shaders/regenerate.py"
MOTION_BLUR_REGEN = "src/rendering/motion_blur/shaders/regenerate.py"
FOG_OF_WAR_REGEN = "src/rendering/fog_of_war/shaders/regenerate.py"
# embed_bloom.py takes the compiler as its one positional argument.
BLOOM_REGEN = ("src/rendering/pipeline/shaders/embed_bloom.py", "{slangc}")

# --- temporal-rendering ---------------------------------------------------------------------------
TEMPORAL = "src/rendering/temporal/src"
UNIT_TEMPORAL = ("cy_test_unit_render_temporal",)
TEMPORAL_MUTATIONS = [
    ("tr01_jitter_never_advanced", "Jitter", f"{TEMPORAL}/framework.cpp",
     "    jitter_.advance(wanted);", "    jitter_.advance(wanted && false);",
     UNIT_TEMPORAL, "two consumers read one jitter, and neither can apply it"),
    ("tr02_histories_not_resized", "History resources", f"{TEMPORAL}/framework.cpp",
     "    if (resized) {\n        resize_histories();\n    }\n", "",
     UNIT_TEMPORAL, "a resolution change reallocates and invalidates every history, and no consumer notices"),
    ("tr03_invalidation_keeps_history", "Invalidation events", f"{TEMPORAL}/framework.cpp",
     "    for (HistoryResource& resource : histories_.span()) {\n        resource.valid = false;\n    }\n"
     "    invalidated_this_frame_ = true;",
     "    invalidated_this_frame_ = true;",
     UNIT_TEMPORAL, "every invalidation cause the specification names invalidates, and says which it was"),
    ("tr04_disocclusion_never_detected", "Reprojection and disocclusion", f"{TEMPORAL}/reprojection.cpp",
     "difference > reference * inputs.depth_tolerance ?",
     "difference > reference * inputs.depth_tolerance * 1.0e6F ?",
     UNIT_TEMPORAL, "the four history states, and the one that means a consumer may accumulate"),
    ("tr05_pin_keeps_the_running_index", "Determinism and capture", f"{TEMPORAL}/jitter.cpp",
     "    restart_ = true;\n    index_ = index % config_.length;\n", "    restart_ = true;\n    (void)index;\n",
     UNIT_TEMPORAL, "pinned, two frameworks driven identically produce identical temporal state"),
]

# --- rendering-post-processing --------------------------------------------------------------------
UNIT_POST = ("cy_test_unit_render_post",)
RENDER_GRADING = ("cy_test_render_grading",)
RENDER_MOTION_BLUR = ("cy_test_render_motion_blur",)
RENDER_BLOOM = ("cy_test_render_bloom",)
RENDER_UPSCALE = ("cy_test_render_upscale",)
RENDER_FOG_OF_WAR = ("cy_test_render_fog_of_war",)
UNIT_MINIMAP = ("cy_test_unit_render_minimap",)
POST_MUTATIONS = [
    ("pp01_chain_built_backwards", "Chain order and colour space", "src/rendering/post/src/chain.cpp",
     "    for (u32 index = 0; index < static_cast<u32>(PostStage::Count); ++index) {\n"
     "        const auto stage = static_cast<PostStage>(index);",
     "    for (u32 index = static_cast<u32>(PostStage::Count); index-- > 0;) {\n"
     "        const auto stage = static_cast<PostStage>(index);",
     UNIT_POST, "the chain runs in the order the specification fixes, and never in another"),
    ("pp02_hdr_mapped_to_sdr_white", "Tonemapping", "src/rendering/post/src/tonemap.cpp",
     "                             : math::max(settings.output.peak_nits, 100.0F) / 100.0F;",
     "                             : 1.0F + (0.0F * settings.output.peak_nits);",
     UNIT_POST, "every operator is bounded, and an HDR display gets its own range"),
    ("pp03_one_adaptation_speed", "Exposure", "src/rendering/grading/shaders/exposure_adapt.slang",
     "        let speed = target > current ? limits.z : limits.w;", "        let speed = limits.z;",
     RENDER_GRADING, "auto-exposure converges within its adaptation time and follows a brightness step",
     GRADING_REGEN),
    ("pp04_lookup_skipped", "Colour grading", "src/rendering/grading/shaders/graded_resolve.slang",
     "        mapped = cyGradedLookup(mapped, cyGradedPush.lut.y);", "        mapped = mapped;",
     RENDER_GRADING, "a known LUT maps every pixel to its expected value on the device", GRADING_REGEN),
    ("pp05_blur_twice_the_shutter", "Motion blur",
     "src/rendering/motion_blur/shaders/motion_blur_common.slang",
     "    float2 blur = motion * cyMotionBlur.scales.x;",
     "    float2 blur = motion * cyMotionBlur.scales.x * 2.0;",
     RENDER_MOTION_BLUR, "(c) the streak follows the shutter angle and the background behind it stays sharp",
     MOTION_BLUR_REGEN),
    ("pp06_composite_moves_nothing", "Bloom", "src/rendering/shaders/cy/bloom.slang",
     "    let moved = bloomPush.blend.x * (bloom - prefilter(scene.rgb));",
     "    let moved = 0.0 * bloomPush.blend.x * (bloom - prefilter(scene.rgb));",
     RENDER_BLOOM, "a bright region glows onto its neighbours, falling off and centred on its source",
     BLOOM_REGEN),
    ("pp07_history_never_valid", "Temporal upscaling", "src/rendering/upscale/src/upscale_pass.cpp",
     "    upscale.history_valid =\n        written_ &&", "    upscale.history_valid =\n        (written_ && false) &&",
     RENDER_UPSCALE, "(a) a still frame converges to the native frame (performance)"),
    ("pp08_explored_not_darkened", "Fog of war rendering",
     "src/rendering/fog_of_war/shaders/fog_of_war.slang",
     "    let explored = muted * style.x;", "    let explored = muted;",
     RENDER_FOG_OF_WAR, "(c)(d)(e) explored greyed, unexplored hidden, enemy units by sight, smooth edges",
     FOG_OF_WAR_REGEN),
    ("pp09_contour_one_level_high", "Topographic minimap", "src/rendering/minimap/src/topographic.cpp",
     "    const i64 top = level_below(here, style.contour_interval);",
     "    const i64 top = level_below(here, style.contour_interval) + 1;",
     UNIT_MINIMAP, "minimap: a line on every texel a level crosses below, and nowhere else"),
]

MUTATIONS = TEMPORAL_MUTATIONS + POST_MUTATIONS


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
