#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for `complete-build-system-and-platforms`.

Each mutation replaces one exact snippet (which must occur exactly once) in one file, runs the check
the requirement map names, restores the file and verifies its md5. The check must pass on the
unmutated tree (run first, once per check) and fail on the mutated one; a mutation whose check
still passes is written as SURVIVED and makes the driver exit non-zero.

Output: falsification.txt beside this file, one block per mutation, appended in the order run.

    python3 openspec/changes/complete-build-system-and-platforms/evidence/mutate.py [name...]

Mutations marked `docker` run their check in the `cy-cross-aarch64` image (an Ubuntu 24.04 with the
packages `just ci-cross-install linux-arm64` installs), which is how a developer without the cross
toolchain on the host reproduces the CI job.
"""
import hashlib
import os
import pathlib
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
OUT = HERE / "falsification.txt"
TIMEOUT_S = 7200

GIT_DIR = subprocess.run(["git", "rev-parse", "--git-common-dir"], cwd=ROOT, capture_output=True,
                         text=True, check=True).stdout.strip()
DOCKER = ["docker", "run", "--rm", "--user", f"{os.getuid()}:{os.getgid()}", "-e", "HOME=/tmp",
          "-e", f"CY_JOBS={os.environ.get('CY_JOBS', '4')}", "-e", "CY_CCACHE=OFF",
          "-v", f"{ROOT}:{ROOT}", "-v", f"{pathlib.Path(GIT_DIR).resolve()}:"
          f"{pathlib.Path(GIT_DIR).resolve()}:ro", "-w", str(ROOT), "cy-cross-aarch64", "bash", "-c"]

# A cross build of ONE unit suite into its own tree, and that suite under the emulator: the gate's
# command narrowed to a target, so a toolchain mutation costs minutes rather than the whole engine.
CROSS_ONE = ("git config --global --add safe.directory '*' && rm -rf build/mutate-cross && "
             "CY_BUILD_DIR=build/mutate-cross just build-engine --profile profile "
             "--platform linux-arm64 --target cy_test_unit_memory && "
             "ctest --test-dir build/mutate-cross -R '^unit[.]memory$' --output-on-failure")

# The warning-scope fixture under each family, in a tree configured (not built) with it: the test is
# a Python driver, and reconfiguring first regenerates the flags file from cy::compile-options.
def warning_scope(tree: str) -> str:
    return (f"cmake {tree} >/dev/null && "
            f"ctest --test-dir {tree} -R '^integration[.]warning_scope$' --output-on-failure")


# (name, requirement, file, before, after, command, in docker)
MUTATIONS = [
    ("x01_toolchain_compiles_for_the_host", "Cross-compilation and toolchains",
     "cmake/toolchains/linux-aarch64.cmake",
     'set(CMAKE_CXX_COMPILER "${CY_CROSS_PREFIX}g++")', 'set(CMAKE_CXX_COMPILER "g++")',
     CROSS_ONE, True),
    ("x02_target_loses_its_toolchain", "Cross-compilation and toolchains",
     "just/targets.toml",
     'toolchain = "cmake/toolchains/linux-aarch64.cmake"\n', "",
     "just env-targets --selftest", False),
    ("x03_mobile_leg_behind_a_paths_filter", "Cross-compilation and toolchains",
     ".github/workflows/mobile.yml",
     "  pull_request:\n", "  pull_request:\n    paths:\n      - platform/ios/**\n",
     "python3 tools/ci/check_workflows.py", False),
    ("x04_cross_job_deleted", "Cross-compilation and toolchains",
     ".github/workflows/ci.yml",
     "        run: just test-unit --profile profile --platform linux-arm64\n",
     "        run: echo skipped\n",
     "python3 tools/ci/check_workflows.py", False),
    ("x05_ios_dependency_table_stale", "implement-m11e-ship 1.4",
     "CMakePresets.json",
     '"CY_PHYSICS": "OFF",\n        "CY_NAVIGATION"', '"CY_PHYSICS": "ON",\n        "CY_NAVIGATION"',
     "python3 tools/deps/mobile_set.py --check", False),
    ("r01_doctor_ignores_toolchains", "Rust toolchain integration",
     "just/env.just",
     "            toolchain)\n", "            toolchain-unprobed)\n",
     "python3 tools/ci/test_env_doctor.py", False),
    ("e01_editor_build_configures_the_engine", "Rust toolchain integration",
     "just/build.just",
     '    if [ -n "${generate}" ]; then\n',
     '    cmake --version >/dev/null\n    if [ -n "${generate}" ]; then\n',
     "python3 tools/ci/test_editor_isolation.py", False),
    ("e02_cross_target_claims_an_editor", "Rust toolchain integration",
     "just/targets.toml",
     'no_editor = "the editor is built natively; the Rust workspace has no cross-compilation '
     'setup. Build it on an ARM64 Linux host, where the `linux` target is native."\n', "",
     "just env-targets --selftest", False),
    ("c01_bracket_ignores_the_wrong_warning", "Compiler support",
     "tests/integration/warning_scope/warning_scope.h",
     '_Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \\"-Wshadow\\"")',
     '_Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \\"-Wunused\\"")',
     warning_scope("build/profile-gcc"), False),
    ("c02_bracket_never_closes", "Compiler support",
     "tests/integration/warning_scope/warning_scope.h",
     '#            define FIXTURE_ZONE_END _Pragma("clang diagnostic pop")',
     '#            define FIXTURE_ZONE_END',
     warning_scope("build/profile-clang"), False),
    ("c03_project_flags_drop_shadow", "Compiler support",
     "cmake/compilers.cmake",
     "            -Wshadow\n", "",
     warning_scope("build/profile-gcc"), False),
    ("c04_clang_leg_deleted", "Compiler support",
     ".github/workflows/ci.yml",
     "        run: just test-compiler clang --profile profile\n",
     "        run: just build-engine --profile profile\n",
     "python3 tools/ci/check_workflows.py", False),
    ("s01_swift_pin_declared_apart", "Swift toolchain integration",
     "deps/host-tools.toml",
     'name = "swift"\nversion = "6.0.3"', 'name = "swift"\nversion = "6.1.0"',
     "just maintenance-deps-check", False),
]


def md5(path: pathlib.Path) -> str:
    return hashlib.md5(path.read_bytes()).hexdigest()


def run(command: str, docker: bool) -> subprocess.CompletedProcess:
    argv = DOCKER + [command] if docker else ["bash", "-c", command]
    return subprocess.run(argv, cwd=ROOT, capture_output=True, text=True, timeout=TIMEOUT_S)


def tail(result: subprocess.CompletedProcess, lines: int = 4) -> str:
    text = (result.stdout + result.stderr).strip().splitlines()
    return "\n".join("          " + line for line in text[-lines:])


def main() -> int:
    chosen = set(sys.argv[1:])
    mutations = [m for m in MUTATIONS if not chosen or m[0] in chosen]
    baselines: dict[tuple[str, bool], bool] = {}
    survived = 0
    with OUT.open("a", encoding="utf-8") as out:
        for name, requirement, relative, before, after, command, docker in mutations:
            key = (command, docker)
            if key not in baselines:
                baselines[key] = run(command, docker).returncode == 0
            path = ROOT / relative
            original = path.read_text(encoding="utf-8")
            if original.count(before) != 1:
                print(f"{name}: the snippet occurs {original.count(before)} times in {relative}")
                return 2
            digest = md5(path)
            path.write_text(original.replace(before, after), encoding="utf-8")
            try:
                result = run(command, docker)
            finally:
                path.write_text(original, encoding="utf-8")
            restored = md5(path) == digest
            verdict = "KILLED  " if result.returncode != 0 else "SURVIVED"
            survived += result.returncode == 0 or not baselines[key]
            out.write(f"== {name}: {relative}\n   requirement: {requirement}\n"
                      f"   check: {command}{'  (in the cross image)' if docker else ''}\n"
                      f"   unmutated: {'passes' if baselines[key] else 'FAILS'}\n"
                      f"<  {before.strip()}\n>  {after.strip() or '(deleted)'}\n"
                      f"{verdict}  exit {result.returncode}\n{tail(result)}\n"
                      f"RESTORED md5 {'ok' if restored else 'MISMATCH'}\n\n")
            out.flush()
            print(f"{verdict} {name}")
    return 1 if survived else 0


if __name__ == "__main__":
    sys.exit(main())
