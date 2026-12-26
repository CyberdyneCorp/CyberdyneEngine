#!/usr/bin/env python3
"""Run `just env-doctor` against deliberately broken environments — task 2.2.4.

`developer-workflow-and-just` requires that a failure caused by a missing or wrong-version tool is
diagnosed by `doctor` rather than surfacing as a build error from a nested tool, and that the report
states, for each item, whether it is present, its version, whether that version is supported, and
**how to install or correct it**. A doctor is only worth having if it is right when the environment
is wrong, and the only way to know that is to break one.

Each case builds a sandbox directory of symlinks to the real tools, removes or replaces exactly one
of them, and runs the recipe with PATH pointing at the sandbox. Asserted: the exit status, the
status word and version in the report line, and the presence of a correction for this host.

Run through `just ci-check`. Exits 0 when every case passes, 1 naming the ones that did not.
"""

from __future__ import annotations

import argparse
import os
import pathlib
import platform
import re
import shutil
import subprocess
import sys
import tempfile

# Everything `just env-doctor` may look for, plus what the recipe itself runs. `node` is here
# because the OpenSpec CLI is a Node program: without it, `openspec --version` fails and the case
# stops testing what it meant to.
SANDBOX_TOOLS = (
    "bash",
    "sed",
    "awk",
    "uname",
    "just",
    "cmake",
    "ninja",
    "git",
    "python3",
    "openspec",
    "node",
    "c++",
    "g++",
    "clang-format",
    "clang-tidy",
    "rustc",
    "swiftc",
)

# The install hint each host is expected to give for a missing ninja. The recipe's hint table is
# indexed by host; this is the other side of that table, and a host whose column was left empty
# would fail here rather than silently report an absence with no correction.
NINJA_HINT = {
    "Linux": "apt install ninja-build",
    "Darwin": "brew install ninja",
    "Windows": "winget install",
}


class Case:
    """One broken environment, and what the report must say about it."""

    def __init__(
        self, name: str, *, remove=(), fake=None, failing=None, status: int, expected=(),
        layer_version=None,
    ) -> None:
        self.name = name
        self.remove = remove
        self.fake = fake or {}
        # Tools present on PATH whose every invocation prints the message to stderr and exits 1.
        self.failing = failing or {}
        self.status = status
        self.expected = expected
        # The API version of the only validation layer the loader's search can reach: a string for a
        # manifest that names it, "" for no layer at all, None to leave the machine's own in place.
        self.layer_version = layer_version


def sandbox(directory: pathlib.Path, case: Case) -> pathlib.Path:
    """A PATH directory holding every tool except the ones this case breaks."""
    binaries = directory / "bin"
    binaries.mkdir(parents=True)
    for tool in SANDBOX_TOOLS:
        if tool in case.remove or tool in case.fake or tool in case.failing:
            continue
        real = shutil.which(tool)
        if real:
            (binaries / tool).symlink_to(real)
    for tool, output in case.fake.items():
        script = binaries / tool
        script.write_text(f'#!/usr/bin/env bash\necho "{output}"\n', encoding="utf-8")
        script.chmod(0o755)
    for tool, message in case.failing.items():
        script = binaries / tool
        script.write_text(f'#!/usr/bin/env bash\necho "{message}" >&2\nexit 1\n', encoding="utf-8")
        script.chmod(0o755)
    return binaries


def isolate_layers(directory: pathlib.Path, version: str) -> dict[str, str]:
    """An environment in which the Vulkan loader's search ends inside `directory`."""
    layers = directory / "share" / "vulkan" / "explicit_layer.d"
    layers.mkdir(parents=True)
    if version:
        (layers / "validation.json").write_text(
            '{"layer": {"name": "VK_LAYER_KHRONOS_validation", "api_version": "%s"}}' % version,
            encoding="utf-8")
    share = str(directory / "share")
    return {"XDG_DATA_HOME": share, "XDG_DATA_DIRS": share, "VK_LAYER_PATH": "",
            "VK_ADD_LAYER_PATH": "", "VULKAN_SDK": ""}


def run_doctor(root: pathlib.Path, binaries: pathlib.Path,
               overrides: dict[str, str]) -> subprocess.CompletedProcess:
    environment = {**os.environ, **overrides}
    environment["PATH"] = str(binaries)
    # CXX would name a compiler outside the sandbox, and the no-compiler case would then find one.
    # CY_CLANG_FORMAT and CY_CLANG_TIDY are here for the same reason: they name a binary by path, so
    # a developer who has one set would sandbox the tooling cases into testing nothing.
    for name in ("CXX", "CC", "CY_PROFILE", "CY_BUILD_DIR", "CY_CLANG_FORMAT", "CY_CLANG_TIDY"):
        environment.pop(name, None)
    return subprocess.run(
        ["just", "env-doctor"],
        cwd=root,
        env=environment,
        capture_output=True,
        text=True,
    )


def corrections_follow_failures(report: str) -> str | None:
    """Every missing or too-old line is followed by an install command — requirement 2.2.2."""
    lines = report.splitlines()
    for index, line in enumerate(lines):
        if not re.match(r"^\s{2}(missing|old)\s", line):
            continue
        window = " ".join(lines[index + 1 : index + 3])
        if "install it with:" not in window:
            return f"no correction after: {line.strip()!r}"
    return None


def check_emulated_runner_architecture(root: pathlib.Path) -> list[str]:
    """The Windows ARM64 runner uses an emulated x64 Git Bash process."""
    environment = dict(os.environ)
    environment["RUNNER_ARCH"] = "ARM64"
    result = subprocess.run(
        ["just", "_host-architecture"],
        cwd=root,
        env=environment,
        capture_output=True,
        text=True,
    )
    if result.returncode == 0 and result.stdout.strip() == "arm64":
        return []
    return [
        "RUNNER_ARCH=ARM64 was not normalized to arm64",
        "--- report ---\n" + (result.stdout + result.stderr).rstrip(),
    ]


def check(case: Case, root: pathlib.Path) -> list[str]:
    with tempfile.TemporaryDirectory() as directory:
        binaries = sandbox(pathlib.Path(directory), case)
        overrides = {}
        if case.layer_version is not None:
            overrides = isolate_layers(pathlib.Path(directory), case.layer_version)
        result = run_doctor(root, binaries, overrides)

    report = result.stdout + result.stderr
    failures = []
    if result.returncode != case.status:
        failures.append(f"exit status {result.returncode}, expected {case.status}")
    for pattern in case.expected:
        if not re.search(pattern, report, re.MULTILINE):
            failures.append(f"report does not match {pattern!r}")
    missing_correction = corrections_follow_failures(report)
    if missing_correction:
        failures.append(missing_correction)
    if failures:
        failures.append("--- report ---\n" + report.rstrip())
    return failures


def cases() -> list[Case]:
    hint = NINJA_HINT.get(platform.system(), "install")
    found = [
        Case(
            "a healthy environment passes",
            status=0,
            expected=(r"^\s+ok\s+cmake\s", r"env-doctor: the environment satisfies M0"),
        ),
        Case(
            "a missing tool is named, with the correction for this host",
            remove=("ninja",),
            status=1,
            expected=(
                r"^\s+missing\s+ninja\s+-\s+not on PATH",
                re.escape(hint),
                r"env-doctor: 1 problem\(s\) — ninja",
            ),
        ),
        Case(
            "a too-old tool reports what was found and what is required",
            fake={"cmake": "cmake version 3.20.1"},
            status=1,
            expected=(
                r"^\s+old\s+cmake\s+3\.20\.1\s",
                r"needs 3\.28 or later",
                r"env-doctor: 1 problem\(s\) — cmake",
            ),
        ),
        Case(
            "no C++ compiler is a diagnosis, not a configure error five minutes later",
            remove=("c++", "g++"),
            status=1,
            expected=(r"^\s+missing\s+compiler\s", r"problem\(s\).*compiler"),
        ),
        Case(
            "several problems are all reported, not just the first",
            remove=("ninja", "openspec"),
            status=1,
            expected=(r"^\s+missing\s+ninja\s", r"^\s+missing\s+openspec\s", r"2 problem\(s\)"),
        ),
        # The LLVM pin. clang-tidy 18 and 22 do not report the same findings over the same sources,
        # so a gate run at the wrong major is a gate whose verdict depends on the machine. The
        # doctor has to say so before `just quality-lint` produces a result nobody can reproduce —
        # and a pin that is only documented is a pin that drifts.
        Case(
            "a clang-tidy of the wrong major is a problem, not a version to run the gate at",
            fake={"clang-tidy": "LLVM version 18.1.3"},
            status=1,
            expected=(
                r"^\s+old\s+clang-tidy\s+18\.1\.3\s",
                r"needs LLVM 22",
                r"pip install clang-tidy==22",
                r"env-doctor: 1 problem\(s\) — clang-tidy",
            ),
        ),
        # The pinned toolchains. `build-system-and-platforms` wants a Rust mismatch "reported by the
        # environment diagnosis ... rather than surfacing as a Cargo error", with the required
        # version and the correction; the Swift pin is held the same way. Both are optional for the
        # engine, so the report is advisory and the exit status stays 0.
        Case(
            "a rustc other than the pinned one is reported with the pin and the correction",
            fake={"rustc": "rustc 1.80.0 (051478957 2024-07-21)"},
            status=0,
            expected=(
                r"^\s+advisory\s+rust\s+1\.80\.0\s+rustc 1\.80\.0; deps/host-tools\.toml pins 1\.95\.0",
                r"install it with: rustup toolchain install 1\.95\.0",
            ),
        ),
        Case(
            "a swiftc other than the pinned one is reported with the pin and the correction",
            fake={"swiftc": "Swift version 5.10 (swift-5.10-RELEASE)"},
            status=0,
            expected=(
                r"^\s+advisory\s+swift\s+5\.10\s+swiftc 5\.10; deps/host-tools\.toml pins 6\.0\.3",
                r"install it with: swiftly install 6\.0\.3",
            ),
        ),
        # A compiler on PATH that cannot answer `--version`: the arm64 runner image ships a rustup
        # shim with no toolchain for rust-toolchain.toml's pin. The doctor once died on it under
        # `set -e`, after the clang lines and with no report line for rust at all.
        Case(
            "a rustc on PATH that cannot report its version is a report line, not a dead doctor",
            failing={"rustc": "error: toolchain '1.95.0-aarch64-unknown-linux-gnu' is not installed"},
            status=0,
            expected=(
                r"^\s+advisory\s+rust\s+-\s+rustc is on PATH but `rustc --version` failed: "
                r"error: toolchain '1\.95\.0-aarch64-unknown-linux-gnu' is not installed",
                r"install it with: rustup toolchain install 1\.95\.0",
                r"^\s+\S+\s+swift\s",
                r"env-doctor: the environment satisfies M0",
            ),
        ),
        Case(
            "a swiftc on PATH that cannot report its version is a report line, not a dead doctor",
            failing={"swiftc": "swiftly: no toolchain selected"},
            status=0,
            expected=(
                r"^\s+advisory\s+swift\s+-\s+swiftc is on PATH but `swiftc --version` failed: "
                r"swiftly: no toolchain selected",
                r"install it with: swiftly install 6\.0\.3",
                r"env-doctor: the environment satisfies M0",
            ),
        ),
        Case(
            "a missing clang-format is a problem too: the format gate is not optional",
            remove=("clang-format",),
            status=1,
            expected=(
                r"^\s+missing\s+clang-format\s+-\s+not on PATH",
                r"pip install clang-format==22",
                r"env-doctor: 1 problem\(s\) — clang-format",
            ),
        ),
        # The items found on disk rather than on PATH. The engine builds without them, so they are
        # advisory; each still says what was found, what is needed and how to correct it.
        Case(
            "a slangc other than the pinned one is reported with both versions",
            fake={"slangc": "2024.1.1"},
            status=0,
            expected=(r"^\s+advisory\s+slangc\s+2024\.1\.1\s+\S+; deps/manifest\.toml pins \d+",),
        ),
        Case(
            "no slangc is not a problem, and says which version the build compiles",
            remove=("slangc",),
            status=0,
            expected=(r"^\s+ok\s+slangc\s+[\d.]+\s+built from the source",),
        ),
    ]
    if platform.system() == "Linux":
        found += linux_cases()
    return found


def linux_cases() -> list[Case]:
    """The validation layers and the cross kit, where the loader's search can be sandboxed."""
    layer_hint = r"install it with: sudo apt install vulkan-validationlayers"
    return [
        Case(
            "missing validation layers are named, with the package that has them",
            layer_version="",
            status=0,
            expected=(r"^\s+advisory\s+validation\s+-\s+VK_LAYER_KHRONOS_validation is not installed",
                      layer_hint),
        ),
        Case(
            "validation layers older than the API the engine asks for are named as old",
            layer_version="1.2.198",
            status=0,
            expected=(r"^\s+advisory\s+validation\s+1\.2\.198\s.*needs 1\.3 or later", layer_hint),
        ),
        Case(
            "usable validation layers are found where the loader looks",
            layer_version="1.3.275",
            status=0,
            expected=(r"^\s+ok\s+validation\s+1\.3\.275\s+\S+validation\.json",),
        ),
        Case(
            "a missing cross compiler is named with the target it is for",
            status=0,
            expected=(r"^\s+advisory\s+arm64 kit\s+-\s+needed only for `--platform linux-arm64`",
                      r"install it with: sudo apt install g\+\+-aarch64-linux-gnu"),
        ),
        Case(
            "a cross compiler below the engine's minimum is named as old",
            fake={"aarch64-linux-gnu-g++": "11.4.0"},
            status=0,
            expected=(r"^\s+advisory\s+arm64 kit\s+11\.4\.0\s.*needs 13 or later",),
        ),
    ]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        type=pathlib.Path,
        default=pathlib.Path(__file__).resolve().parents[2],
        help="repository root (default: this file's repository)",
    )
    arguments = parser.parse_args()
    root = arguments.root.resolve()

    failed = 0
    total = 1
    architecture_failures = check_emulated_runner_architecture(root)
    if architecture_failures:
        failed += 1
        print("fail an emulated shell does not hide the runner architecture", file=sys.stderr)
        for failure in architecture_failures:
            print(f"       {failure}", file=sys.stderr)
    else:
        print("ok   an emulated shell does not hide the runner architecture")

    for case in cases():
        total += 1
        failures = check(case, root)
        if failures:
            failed += 1
            print(f"fail {case.name}", file=sys.stderr)
            for failure in failures:
                print(f"       {failure}", file=sys.stderr)
        else:
            print(f"ok   {case.name}")

    if failed:
        print(f"env-doctor selftest: {failed} of {total} cases failed", file=sys.stderr)
        return 1
    print(f"env-doctor selftest: {total}/{total} passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
