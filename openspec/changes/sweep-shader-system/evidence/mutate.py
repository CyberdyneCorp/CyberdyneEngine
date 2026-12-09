#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for the shader-system requirement sweep.

Every `test:` entry the sweep keeps for these rows in tools/roadmap/requirements-coverage.toml
names ONE case. A mapping is done when the behaviour its requirement names has been deleted and that
case went red. Each mutation below replaces one exact snippet (which must occur once), regenerates
the module's committed SPIR-V and MSL when the snippet is shader source, rebuilds the named test
target in `build/dev`, runs the NAMED case alone, and restores every file it touched (the source by
its bytes, the regenerated headers from HEAD), verified by md5. A mutation whose case still passes
is written as SURVIVED and makes the driver exit non-zero. Output: falsification.txt beside this
file.

Run after `just build-engine --profile dev`; the device cases need a Vulkan device:
    python3 openspec/changes/sweep-shader-system/evidence/mutate.py [name...]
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

# --- shader-system --------------------------------------------------------------------------------
SH = "src/backends/shader/src"
UNIT_SHADER = ("cy_test_unit_shader",)
SHADER_PIPELINE = ("cy_test_integration_shader_pipeline",)
MATERIAL_SLANG = ("cy_test_smoke_material_slang",)

SHADER_MUTATIONS = [
    ("sh01_every_axis_compiles", "Permutations and specialization", f"{SH}/permutation.cpp",
     "        if (requires_compilation(axis.kind)) {\n            total *= axis.value_count;\n        }\n    }\n    return total;",
     "        total *= axis.value_count;\n    }\n    return total;",
     UNIT_SHADER, "specialization multiplies pipelines and not compilations"),
    ("sh02_set_outside_convention_accepted", "Reflection-driven binding", f"{SH}/reflection.cpp",
     "        if (binding.set >= kSetCount) {", "        if (false && binding.set >= kSetCount) {",
     UNIT_SHADER, "the descriptor set convention is checked, and names itself when it is broken"),
    ("sh03_remote_hit_not_promoted", "Shader library and caching", f"{SH}/cache.cpp",
     "            for (usize faster = 0; faster < index; ++faster) {",
     "            for (usize faster = index; faster < index; ++faster) {",
     UNIT_SHADER, "a hit in a remote tier is promoted into the local one"),
    ("sh04_revision_never_moves", "Global shader parameters", f"{SH}/globals.cpp",
     "    std::memcpy(storage_.data() + parameter->offset, data, size);\n    ++revision_;\n",
     "    std::memcpy(storage_.data() + parameter->offset, data, size);\n",
     UNIT_SHADER, "setting a parameter writes its bytes and moves the revision"),
    ("sh05_no_axis_breakdown", "Shader diagnostics", f"{SH}/permutation.cpp",
     "    // values and is a preprocessor axis\" is.\n    for (const Axis& axis : axes_) {\n",
     "    // values and is a preprocessor axis\" is.\n    for (const Axis& axis : axes_) {\n        break;\n",
     UNIT_SHADER, "a permutation explosion is a warning with the axis breakdown"),
    ("sh06_missing_state_built_inline", "Pipeline state object management", f"{SH}/pipeline.cpp",
     "        state.status = PipelineStatus::Compiling;\n    }\n    ++stats_.fallbacks;",
     "        state.status = PipelineStatus::Compiling;\n        (void)build_at(static_cast<usize>(&state - &states_[0]));\n    }\n    ++stats_.fallbacks;",
     UNIT_SHADER, "a missing state hands back the fallback and does not build inline"),
    ("sh07_profile_left_out_of_the_key", "Shader compilation service and tiered cache", f"{SH}/cache.cpp",
     "    builder.text(\"renderer.profile\", view_of(inputs.renderer_profile));\n", "",
     UNIT_SHADER, "every field the specification names changes the key"),
    ("sh08_generated_unit_recorded_as_a_file", "Material shader generation", f"{SH}/source.cpp",
     "        store(module_name, assets::VirtualPath{}, SourceOrigin::Generated, generator, text);",
     "        store(module_name, assets::VirtualPath{}, static_cast<SourceOrigin>(0), generator, text);",
     SHADER_PIPELINE, "generated source is published, attributed, and indistinguishable downstream"),
    ("sh09_reload_skips_compute_modules", "Compute and utility shaders", f"{SH}/hot_reload.cpp",
     "        if (key == nullptr || key->module_name != module_name) {",
     "        if (key == nullptr || key->module_name != module_name ||\n            key->stage == rhi::ShaderStage::Compute) {",
     SHADER_PIPELINE, "a compute module reloads on the graphics path, and the workgroup size follows"),
    ("sh10_prelude_imports_no_material_interface", "Slang as the authoring language", "src/rendering/material/src/slang_program.cpp",
     "    writer.text(\"\\nimport cy.material;\\n\");", "    writer.text(\"\\nimport cy.no_material_interface;\\n\");",
     MATERIAL_SLANG, "a material with no textures, no attributes and no parameters still compiles"),
]


MUTATIONS = SHADER_MUTATIONS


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
    lines = ["Mutations that turn the shader-system mapped cases red,",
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
