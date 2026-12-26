#!/usr/bin/env python3
"""Hold the workflow's own recipes to the invariants a gate depends on.

`tools/ci/check_workflows.py` checks that continuous integration invokes recipes rather than
reimplementing them, and `tools/ci/test_env_doctor.py` checks that the doctor is right when the
environment is wrong. This file is the third of those: a recipe whose *choice of build tree* is
wrong corrupts every gate that runs after it, and no amount of checking the workflow catches that.

The case that put this file here — found while closing M1 — is `just test-sanitize`. It read
CY_BUILD_DIR as the tree to build **in**, so a run with the override set configured the developer's
ordinary build directory with `-D CY_SANITIZE=address,undefined` and left it that way. Everything
downstream then ran against it: `just quality-lint` linted a compile database carrying sanitizer
flags and failed on findings an ordinary database does not produce, and `just run-sample` ran an
instrumented binary and failed on LeakSanitizer reports from inside SDL3. The visible symptom was
`just roadmap-milestone m0` going red on the very tree `just roadmap-milestone m1` had just proved
green — the exact regression the milestone ledger exists to catch, produced by the ledger itself.

Run through `just ci-check`. Exits 0 when every case passes, 1 naming the ones that did not.
"""

from __future__ import annotations

import argparse
import os
import pathlib
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import tomllib


def recipe(root: pathlib.Path, arguments: list[str], build_dir: str | None) -> str:
    """Run a private recipe and return its single line of output."""
    environment = dict(os.environ)
    environment.pop("CY_BUILD_DIR", None)
    if build_dir is not None:
        environment["CY_BUILD_DIR"] = build_dir
    result = subprocess.run(
        ["just", *arguments],
        cwd=root,
        env=environment,
        capture_output=True,
        text=True,
        check=True,
    )
    return result.stdout.strip()


def sanitized_tree_is_never_the_build_tree(root: pathlib.Path) -> list[str]:
    """A sanitized tree is a tree of its own, whether or not CY_BUILD_DIR is set."""
    failures = []

    default = recipe(root, ["_sanitize-dir", "thread"], None)
    if default != "build/sanitize-thread":
        failures.append(f"the default sanitized tree is {default!r}, expected 'build/sanitize-thread'")

    for override in ("build/dev", "build/somewhere-else", "/tmp/cy-build"):
        for sanitizer in ("thread", "address,undefined"):
            chosen = recipe(root, ["_sanitize-dir", sanitizer], override)
            if chosen == override:
                failures.append(
                    f"CY_BUILD_DIR={override} with --sanitizer {sanitizer} builds in the ordinary "
                    f"tree; a sanitized tree must never be one"
                )
            elif not chosen.startswith(override + "/"):
                failures.append(
                    f"CY_BUILD_DIR={override} with --sanitizer {sanitizer} chose {chosen!r}, which "
                    f"ignores the override instead of nesting under it"
                )
            elif sanitizer.replace(",", "-") not in chosen:
                failures.append(
                    f"{chosen!r} does not name the sanitizer, so two sanitizers would share a tree"
                )
    return failures


def sanitized_tree_survives_wl(root: pathlib.Path) -> list[str]:
    """No comma in a build path: `-Wl,` splits its argument on commas.

    `--sanitizer address,undefined` named `build/sanitize-address,undefined`, and SDL3 probes the
    linker with `-Wl,--version-script=<path>.sym`. The linker received the path truncated at the
    comma, could not open it, and SDL3 reported that this platform does not support version
    scripts — so the whole configure failed. It passed locally only because CY_BUILD_DIR was set to
    a comma-free tree, which is the other rule being broken; continuous integration sets no
    CY_BUILD_DIR, so the sanitizer gate could not have passed there.
    """
    failures = []
    for sanitizer in ("thread", "address", "undefined", "address,undefined"):
        for override in (None, "build/dev"):
            chosen = recipe(root, ["_sanitize-dir", sanitizer], override)
            for character in ",;: ":
                if character in chosen:
                    failures.append(
                        f"--sanitizer {sanitizer} chose {chosen!r}, which contains {character!r}; "
                        f"a build path with one of ',;: ' is mangled by -Wl, or by a shell"
                    )
    return failures


def editor_target_dir_honours_the_override(root: pathlib.Path) -> list[str]:
    """The editor's cargo target directory is the override, not the override glued to the root.

    `_editor-target-dir` joined `{{root}}/${CY_BUILD_DIR:-build}/editor` unconditionally, so an
    ABSOLUTE override became `<root>/<root>/<override>/editor`: three gigabytes of editor written
    inside the source tree while every consumer — `samples/05-editor-session/session.py`,
    `samples/08a-authoring/authoring.py` and the `--build-dir` CTest passes — looked under the
    override itself. `just build-editor` reported success and the editor suites then failed with
    "cyberdyne-editor is not at <override>/editor/<cargo>/cyberdyne-editor. Build it with: just
    build-editor --profile debug", naming the recipe that had just run. Found closing M10.
    """
    failures = []

    default = recipe(root, ["_editor-target-dir"], None)
    if default != f"{root}/build/editor":
        failures.append(f"the default editor tree is {default!r}, expected {str(root) + '/build/editor'!r}")

    for override in ("build/dev", "build/gate-profiles", "/tmp/cy-build", str(root) + "/build/dev"):
        chosen = recipe(root, ["_editor-target-dir"], override)
        expected = (
            f"{override}/editor" if override.startswith("/") else f"{root}/{override}/editor"
        )
        if chosen != expected:
            failures.append(
                f"CY_BUILD_DIR={override} puts the editor at {chosen!r}, expected {expected!r}"
            )
        if pathlib.PurePosixPath(chosen).is_absolute() is False:
            failures.append(f"{chosen!r} is relative; CARGO_TARGET_DIR is read from cargo's own cwd")
        # The engine's tree and the editor's must be the same directory, whatever the override's
        # shape: `--build-dir <tree>` is how the CTest entries find the binary cargo just wrote.
        if not chosen.startswith(
            (override if override.startswith("/") else f"{root}/{override}") + "/"
        ):
            failures.append(
                f"CY_BUILD_DIR={override} puts the editor outside the build tree, at {chosen!r}"
            )
    return failures


def the_authoring_driver_finds_the_editor_the_recipe_built(root: pathlib.Path) -> list[str]:
    """`samples/08a-authoring/authoring.py` looks for the editor where `just build-editor` put it.

    It read `<build-dir>/editor/<profile>/cyberdyne-editor` with a hand-copied `dev -> development`
    mapping and a glob as the fallback. Under an ordinary `build/<profile>` tree the editor is in
    `build/editor/`, beside the engine trees rather than inside one, so `smoke.authoring` and `just
    run-authoring` reported "cyberdyne-editor was not built" on every CI leg; and in `profile` and
    `release` the directory it named (`profile/`, `release/`) is not the one Cargo writes
    (`profiling/`, `shipping/`), so the glob handed it whichever profile's editor sorted first.
    """
    import importlib.util

    failures = []
    spec = importlib.util.spec_from_file_location(
        "cy_authoring_driver", root / "samples" / "08a-authoring" / "authoring.py"
    )
    driver = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(driver)

    saved = os.environ.get("CY_BUILD_DIR")
    try:
        for override in (None, "build/gate-profiles", "/tmp/cy-build"):
            if override is None:
                os.environ.pop("CY_BUILD_DIR", None)
            else:
                os.environ["CY_BUILD_DIR"] = override
            for profile in ("debug", "dev", "profile", "release"):
                expected = recipe(root, ["_editor-binary", profile, "cyberdyne-editor"], override)
                # The tree CTest hands the driver as `--build-dir`, and `run-authoring`'s own.
                tree = override or f"build/{profile}"
                found = str(driver.locate(profile, False, tree, "")["editor"])
                if found != expected:
                    failures.append(
                        f"CY_BUILD_DIR={override} --profile {profile}: the driver looks for the "
                        f"editor at {found!r}, and `just build-editor` writes it to {expected!r}"
                    )
    finally:
        if saved is None:
            os.environ.pop("CY_BUILD_DIR", None)
        else:
            os.environ["CY_BUILD_DIR"] = saved
    return failures


def a_recipe_that_parses_flags_binds_them(root: pathlib.Path) -> list[str]:
    """`just` interpolates `{{args}}` as TEXT; it does not set `$@`.

    A recipe that parses flags with a `while (($#))` loop and never runs `set -- {{args}}` reads an
    EMPTY positional list, silently ignores every flag it was handed, and reports success for work it
    did not do. `build-reap` shipped with exactly that: `--keep`, `--older-than` and `--apply` were all
    dropped, so the one flag that deletes anything did nothing while the recipe claimed a dry run.

    That is a silent wrong answer rather than a crash, which is the class a self-test has to catch —
    the recipe LOOKED like it worked, and only exercising each flag showed it did not.
    """
    text = (root / "just" / "build.just").read_text(encoding="utf-8")
    # Split on RECIPE HEADERS, not on blank lines: a recipe body contains blank lines of its own, so
    # splitting on those separates a header from the body it introduces and the check silently finds
    # nothing. That is how the first version of this case passed with the defect reinstated.
    headers = [
        (m.start(), m.group(1))
        for m in re.finditer(r"^([a-z_][\w-]*) \*args:$", text, re.MULTILINE)
    ]
    offenders: list[str] = []
    for index, (start, name) in enumerate(headers):
        end = headers[index + 1][0] if index + 1 < len(headers) else len(text)
        body = text[start:end]
        parses = "$#" in body or re.search(r"^\s+shift\b", body, re.MULTILINE) is not None
        if parses and "set -- {{args}}" not in body:
            offenders.append(name)
    return [
        f"{name}: parses positional arguments but never runs `set -- {{{{args}}}}`, so every flag it "
        "is given is silently ignored"
        for name in offenders
    ]


RECIPE_HEADER = re.compile(r"^([a-z_][\w-]*)(?: [^\n]*)?:\s*$")
# A shell name being written: `x=`, `x+=`, and the `x=` of a `case` arm's one-liner body.
SHELL_WRITE = re.compile(r"(?:^|[;&|(]|\s)([A-Za-z_]\w*)\+?=")
# A shell name being read. Both spellings count, because the second is how a flag that sets a
# counter is usually tested: `${x}`, `"$x"`, `${#x[@]}` — and, with no sigil at all, `((x))`.
SHELL_READ = re.compile(r"\$\{?[#!]?([A-Za-z_]\w*)")
ARITHMETIC = re.compile(r"\(\((.*?)\)\)", re.S)
SHELL_WORD = re.compile(r"[A-Za-z_]\w*")
# A `case` arm whose pattern is a flag: `--apply)`, `--platform=*)`, `--no-build|--dry-run)`.
FLAG_ARM = re.compile(r"^\s*(--[\w-]+(?:=\*)?(?:\|--[\w-]+(?:=\*)?)*)\)(.*)$")


def _recipe_bodies(text: str):
    """Yield (name, body) for every recipe in one .just file.

    Recipe headers sit at column zero and bodies are indented, which is the only structure this
    needs — the alternative, splitting on blank lines, separates a header from its own body and is
    the mistake the `set -- {{args}}` case above documents having made.
    """
    lines = text.splitlines()
    starts = [
        (index, match.group(1))
        for index, line in enumerate(lines)
        if (match := RECIPE_HEADER.match(line))
    ]
    for index, (start, name) in enumerate(starts):
        end = starts[index + 1][0] if index + 1 < len(starts) else len(lines)
        yield name, lines[start + 1 : end]


def _argument_loops(body: list[str]):
    """Yield (loop variable, loop lines) for each loop that walks a recipe's own arguments."""
    for index, line in enumerate(body):
        opener = re.match(r"^(\s*)(for|while)\b(.*)$", line)
        if not opener:
            continue
        indent, _keyword, tail = opener.groups()
        if not any(token in tail for token in ("${rest}", "$rest", '"$@"', "$#", "{{args}}")):
            continue
        variable = (
            match.group(1) if (match := re.match(r"\s+([A-Za-z_]\w*)\s+in\b", tail)) else ""
        )
        for close in range(index + 1, len(body)):
            if body[close].rstrip() == indent + "done":
                yield variable, body[index : close + 1]
                break


def macos_ci_recipes_use_system_bash_syntax(root: pathlib.Path) -> list[str]:
    """Recipes exercised by macOS CI must parse in Apple's Bash 3.2.

    `build-editor-check` used Bash 4's `mapfile`, so the macOS editor job stopped before rustfmt,
    clippy or any test ran. The same investigation found Bash 4's `;;&` in `_ctest`, which stopped
    the arm64 digest publisher before it could execute `determinism.cross_leg`, another `mapfile`
    in `_doctor-host-tools`, which broke `ci-check`, and more in sample, formatting, lint, identity,
    and generation recipes. These tokens are syntax or builtins the system shell cannot provide;
    keeping the check here makes the exact macOS paths fail locally before another run is spent
    discovering them.
    """
    recipes: dict[str, tuple[pathlib.Path, list[str]]] = {}
    for just_file in sorted((root / "just").glob("*.just")):
        for name, body in _recipe_bodies(just_file.read_text(encoding="utf-8")):
            recipes[name] = (just_file, body)

    failures = []
    forbidden = (
        (r"\bmapfile\b", "mapfile"),
        (r"\breadarray\b", "readarray"),
        (r";;&|;&", "case fallthrough"),
    )
    for name in (
        "build-editor-check",
        "build-editor-format",
        "_ctest",
        "_doctor-host-tools",
        "run-sample",
        "quality-format",
        "quality-format-check",
        "quality-lint",
        "quality-identity",
        "generate-headers",
        "generate-check",
    ):
        just_file, body = recipes[name]
        commands = "\n".join(line for line in body if not line.lstrip().startswith("#"))
        for pattern, feature in forbidden:
            if re.search(pattern, commands):
                failures.append(
                    f"{just_file.name}: `{name}` uses Bash 4 {feature}; macOS runs it with "
                    "the system Bash 3.2"
                )

    build_file, build_body = recipes["build-engine"]
    build_commands = "\n".join(
        line for line in build_body if not line.lstrip().startswith("#")
    )
    # THE LOCK MUST NEED NOTHING THE HOST MAY NOT HAVE. Hosted macOS ships neither `flock` nor a
    # `lockf` executable; Git Bash, which `just` runs a shebang recipe under on Windows, ships
    # neither and cannot create a symlink either. `mkdir` is the one primitive present everywhere,
    # and it is atomic on every filesystem this project builds on.
    for token, purpose in (
        ('mkdir "${lock}"', "a mkdir lock, which every host can take"),
        ('kill -0 "${owner}"', "stale-owner detection"),
        ("trap release_lock EXIT", "lock cleanup"),
    ):
        if token not in build_commands:
            failures.append(
                f"{build_file.name}: `build-engine` has no {purpose}; a lock built on flock, "
                "lockf or a symlink cannot be taken on hosted macOS or on Windows"
            )
    # And it must not go back to one that does. `ln -s "$$"` in particular cost run 36332309125 six
    # hours: under MSYS it can never succeed, so the waiter looped until GitHub cancelled the job.
    for token, why in (
        ("command -v flock", "hosted macOS and Git Bash have no flock"),
        ("command -v lockf", "Git Bash has no lockf executable"),
        ('ln -s "$$"', "MSYS cannot create that symlink, so the waiter never acquires"),
    ):
        if token in build_commands:
            failures.append(
                f"{build_file.name}: `build-engine` takes the lock with `{token}`; {why}"
            )
    return failures


def windows_target_resolution_uses_native_python(root: pathlib.Path) -> list[str]:
    """Windows ARM must not resolve the target table through the WSL python3 alias.

    The hosted Windows ARM image has native Python from setup-python as `python.exe`, but its
    `python3` App Execution Alias redirects to WSL. `build-engine` therefore stopped in
    `_resolve-target` before CMake started. Keep the native spelling first and retain python3 only
    as the Unix fallback.
    """
    text = (root / "just" / "build.just").read_text(encoding="utf-8")
    bodies = dict(_recipe_bodies(text))
    commands = "\n".join(
        line for line in bodies["_resolve-target"] if not line.lstrip().startswith("#")
    )
    native = commands.find("command -v python.exe")
    native_exec = commands.find("exec python.exe")
    fallback = commands.find("exec python3")
    if min(native, native_exec, fallback) < 0:
        return [
            "build.just: `_resolve-target` must select native python.exe on Windows and retain "
            "python3 as the Unix fallback"
        ]
    if not native < native_exec < fallback:
        return [
            "build.just: `_resolve-target` reaches python3 before native python.exe; Windows ARM "
            "will redirect that spelling to WSL"
        ]
    return []


def swift_package_tests_cannot_be_silently_omitted(root: pathlib.Path) -> list[str]:
    """A Swift compiler probe must not stand in for the package's real test command.

    Apple's Swift compiler can reject a direct `import XCTest` while SwiftPM supplies the test SDK
    paths when it runs the package. The old configure probe treated that compiler result as a reason
    to omit `integration.swift_package`, giving CI a green test list that never ran the package.
    Once the general Swift toolchain probe succeeds, CTest must register `swift test` unconditionally
    and let that command report whether the package-test environment works.
    """
    cmake = (root / "bindings" / "swift" / "CMakeLists.txt").read_text(encoding="utf-8")
    driver = (
        root / "bindings" / "swift" / "tools" / "cy_swift_module.py"
    ).read_text(encoding="utf-8")
    failures = []
    if "--probe-tests" in cmake or "--probe-tests" in driver:
        failures.append(
            "Swift package tests are guarded by a raw compiler probe; register the real SwiftPM "
            "test command and let it pass or fail"
        )
    declaration = re.search(
        r"add_test\(NAME\s+integration\.swift_package\s+"
        r"COMMAND\s+\"\$\{Python3_EXECUTABLE\}\"\s+\"\$\{CY_SWIFT_DRIVER\}\"\s+--test",
        cmake,
    )
    if declaration is None:
        failures.append(
            "bindings/swift/CMakeLists.txt does not register integration.swift_package through "
            "the driver's real --test command"
        )
    return failures


def swift_module_builds_hold_one_swiftpm_lock(root: pathlib.Path) -> list[str]:
    """Two SwiftPM builds on one machine must not run at once.

    Every package shares SwiftPM's per-user cache, and two builds resolving swift-syntax together
    race on its prebuilts manifest. CI's linux-arm64 legs failed that way when Ninja built the
    04-character and 13-rts-api game modules concurrently: "prebuilts/swift-syntax/...json already
    exists in file system". The driver serialises its Swift commands on one lock; this case runs
    a command through it and checks that the lock is held while the command runs.
    """
    if sys.platform == "win32":
        return []
    import fcntl
    import importlib.util

    path = root / "bindings" / "swift" / "tools" / "cy_swift_module.py"
    spec = importlib.util.spec_from_file_location("cy_swift_module_under_test", path)
    driver = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(driver)
    with tempfile.TemporaryDirectory() as scratch:
        driver.SWIFTPM_LOCK = pathlib.Path(scratch) / "swiftpm.lock"
        held = []
        real_run = driver.subprocess.run

        def probe_the_lock(*_args, **_kwargs):
            with driver.SWIFTPM_LOCK.open("a") as other:
                try:
                    fcntl.flock(other, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    fcntl.flock(other, fcntl.LOCK_UN)
                    held.append(False)
                except BlockingIOError:
                    held.append(True)
            return subprocess.CompletedProcess([], 0, "", "")

        driver.subprocess.run = probe_the_lock
        try:
            driver.swift(["swift", "build"])
        finally:
            driver.subprocess.run = real_run
    if held != [True]:
        return ["cy_swift_module.py runs a Swift command without holding the SwiftPM lock, so "
                "concurrent game-module builds race on SwiftPM's shared prebuilts cache"]
    return []


def _load_swift_driver(root: pathlib.Path):
    import importlib.util

    path = root / "bindings" / "swift" / "tools" / "cy_swift_module.py"
    spec = importlib.util.spec_from_file_location("cy_swift_module_under_test", path)
    driver = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(driver)
    return driver


def _swift_commands_with_exits(driver, exits: list[int],
                               arguments: tuple[str, ...] = ("swift", "build"),
                               ) -> tuple[list[str], str]:
    """Run a Swift command (`swift build` unless named) through the driver against scripted exit codes.

    Returns the shell commands it ran and what it wrote to stderr. The lock is pointed at a scratch
    file and stderr is captured, so the case touches neither the developer's lock nor the terminal.
    """
    import contextlib
    import io

    commands: list[str] = []
    remaining = list(exits)

    def scripted(argv, **_kwargs):
        commands.append(argv[-1])
        code = remaining.pop(0) if remaining else 0
        return subprocess.CompletedProcess(argv, code, "", "")

    real_run = driver.subprocess.run
    errors = io.StringIO()
    with tempfile.TemporaryDirectory() as scratch:
        driver.SWIFTPM_LOCK = pathlib.Path(scratch) / "swiftpm.lock"
        driver.subprocess.run = scripted
        try:
            with contextlib.redirect_stderr(errors):
                driver.swift(list(arguments))
        finally:
            driver.subprocess.run = real_run
    return commands, errors.getvalue()


def a_swift_toolchain_crash_is_retried_and_a_compile_error_is_not(
        root: pathlib.Path) -> list[str]:
    """A Swift command that died on a crash signal runs again, boundedly; a failed compile does not.

    CI's game-module builds died intermittently with signal 11 inside libdispatch, in SwiftPM's own
    build planner, before a line of the module was compiled (run 37548099658, job `authorable`). A
    crash says nothing about the sources, so the driver asks again; an ordinary non-zero exit is a
    compile error and is reported at once. A person or a scheduler stopping the build (SIGINT,
    SIGTERM, SIGKILL) is not a crash either.
    """
    if sys.platform == "win32":
        return []
    driver = _load_swift_driver(root)
    failures = []
    classification = {
        139: "SIGSEGV", -11: "SIGSEGV", 134: "SIGABRT", 135: "SIGBUS", 132: "SIGILL",
        0: None, 1: None, 2: None, 130: None, 137: None, 143: None, -9: None, 255: None,
    }
    for code, expected in classification.items():
        if driver.crash_signal(code) != expected:
            failures.append(f"exit {code} classified as {driver.crash_signal(code)!r}, "
                            f"expected {expected!r}")

    commands, log = _swift_commands_with_exits(driver, [139, 0])
    if len(commands) != 2 or "SIGSEGV" not in log:
        failures.append(f"a build that died on SIGSEGV then succeeded ran {len(commands)} time(s) "
                        f"and logged {log.strip()!r}; expected 2 runs and a logged reason")
    commands, log = _swift_commands_with_exits(driver, [1, 0])
    if len(commands) != 1 or log:
        failures.append(f"a compile error ran {len(commands)} time(s) and logged {log.strip()!r}; "
                        "a compile error must never be retried")
    attempts = driver.CRASH_RETRIES + 1
    commands, _ = _swift_commands_with_exits(driver, [139] * (attempts + 3))
    if len(commands) != attempts:
        failures.append(f"a toolchain that always crashes ran {len(commands)} time(s); the bound "
                        f"is {attempts}")
    return failures


def swift_builds_name_the_native_build_system(root: pathlib.Path) -> list[str]:
    """`swift build` and `swift test` name `--build-system native` rather than the default.

    Swift 6.4 made Swift Build the default, and its planner is what crashed with signal 11 in CI
    (swiftlang/swift-build#1786). A developer's or a runner image's newer toolchain must not choose
    the build system for the driver, and `--show-bin-path` must agree with the build it reports on.
    """
    if sys.platform == "win32":
        return []
    driver = _load_swift_driver(root)
    failures = []
    for verb in ("build", "test"):
        commands, _ = _swift_commands_with_exits(driver, [0], ("swift", verb))
        if not commands or "'--build-system' 'native'" not in commands[0]:
            failures.append(f"`swift {verb}` ran as {commands!r}, without --build-system native")
    return failures


def swiftpm_state_from_another_toolchain_is_discarded(root: pathlib.Path) -> list[str]:
    """A scratch directory another Swift wrote is removed before the driver builds in it.

    Swift 6.4 writes `workspace-state.json` version 7 and 6.0.3 refuses it ("unknown
    'WorkspaceStateStorage' version '7'"). CI restores build trees whose game modules the runner
    image's 6.4 built into jobs that now install the pinned 6.0.3, so without this every restored
    tree fails its first Swift build.
    """
    import contextlib
    import io

    driver = _load_swift_driver(root)
    failures = []
    cases = (
        ("another toolchain's state", "Swift version 6.4", "Swift version 6.0.3", False),
        ("state no toolchain is recorded for", None, "Swift version 6.0.3", False),
        ("this toolchain's own state", "Swift version 6.0.3", "Swift version 6.0.3", True),
        ("no toolchain answering", "Swift version 6.4", None, True),
    )
    for label, recorded, current, kept in cases:
        with tempfile.TemporaryDirectory() as scratch:
            work = pathlib.Path(scratch)
            state = work / ".build"
            (state / "debug").mkdir(parents=True)
            (state / "workspace-state.json").write_text("{}", encoding="utf-8")
            stamp = work / driver.TOOLCHAIN_STAMP
            if recorded is not None:
                stamp.write_text(recorded + "\n", encoding="utf-8")
            with contextlib.redirect_stderr(io.StringIO()):
                driver.forget_state_of_other_toolchains(state, stamp, current)
            if state.exists() != kept:
                failures.append(f"{label}: the scratch directory was "
                                f"{'kept' if state.exists() else 'removed'}")
            if current is not None and (not stamp.exists()
                                        or stamp.read_text(encoding="utf-8").strip() != current):
                failures.append(f"{label}: the stamp does not name {current!r}")
    return failures


def _probe_against(driver, banner: str, enforce: bool, platform: str = "linux",
                   package_only: bool = False) -> tuple[int, str, str]:
    """Run the driver's probe against a scripted `swift --version` banner.

    Returns the exit code and what it wrote to stdout and stderr. Nothing is executed: the driver's
    `swift` is replaced, so the case runs the same on a machine with any toolchain or none.
    """
    import contextlib
    import io

    real_swift, real_platform = driver.swift, driver.sys.platform
    real_enforce = os.environ.pop("CY_SWIFT_PIN_ENFORCE", None)
    output, errors = io.StringIO(), io.StringIO()
    driver.swift = lambda arguments, cwd=None: subprocess.CompletedProcess(
        arguments, 0, banner + "\nTarget: x86_64-unknown-linux-gnu\n", "")
    driver.sys.platform = platform
    if enforce:
        os.environ["CY_SWIFT_PIN_ENFORCE"] = "1"
    try:
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(errors):
            code = driver.probe(package_only=package_only)
    finally:
        driver.swift, driver.sys.platform = real_swift, real_platform
        os.environ.pop("CY_SWIFT_PIN_ENFORCE", None)
        if real_enforce is not None:
            os.environ["CY_SWIFT_PIN_ENFORCE"] = real_enforce
    return code, output.getvalue(), errors.getvalue()


def a_swift_toolchain_other_than_the_pin_fails_configure_in_ci(root: pathlib.Path) -> list[str]:
    """The probe every Swift build starts from refuses a toolchain other than the pinned one in CI.

    The linux-arm64 legs built every game module with the runner image's Swift 6.4.3 while the
    justfile pinned 6.0.3, on green runs (run 50234944920, `build linux-arm64`: "Swift bindings:
    Swift version 6.4.3"), because only install steps were held to the pin. With
    CY_SWIFT_PIN_ENFORCE=1 a different version is exit 3, which bindings/swift/CMakeLists.txt makes a
    configure error; without it the probe warns and proceeds, as a developer's machine should.
    """
    driver = _load_swift_driver(root)
    pin = driver.pinned_version()
    failures = []
    if pin is None:
        return ["cy_swift_module.py reads no swift_pin_version from the justfile"]
    banners = {
        f"Swift version {pin} (swift-{pin}-RELEASE)": 0,
        f"Apple Swift version {pin} (swiftlang-{pin}.1.10 clang-1600.0.30.1)": 0,
        f"compnerd.org Swift version {pin} (swift-{pin}-RELEASE)": 0,
        "Swift version 6.4.3 (swift-6.4.3-RELEASE)": driver.PIN_MISMATCH,
        "Swift version 6.0 (swift-6.0-RELEASE)": driver.PIN_MISMATCH,
    }
    for banner, expected in banners.items():
        code, _, log = _probe_against(driver, banner, enforce=True)
        if code != expected:
            failures.append(f"enforced, {banner!r} probed {code}, expected {expected} ({log.strip()})")
        if expected and pin not in log:
            failures.append(f"enforced, {banner!r} was refused without naming the pin: {log!r}")
    code, output, log = _probe_against(driver, "Swift version 6.4.3 (swift-6.4.3-RELEASE)",
                                       enforce=False)
    if code != 0 or "warning" not in log or "6.4.3" not in output:
        failures.append(f"unenforced, a drifted toolchain probed {code} and logged {log!r}; a "
                        "developer machine is warned and builds")
    cmake = (root / "bindings" / "swift" / "CMakeLists.txt").read_text(encoding="utf-8")
    if "if(result EQUAL 3)" not in cmake or "FATAL_ERROR" not in cmake:
        failures.append("bindings/swift/CMakeLists.txt does not make probe exit 3 a configure error")
    workflow = (root / ".github" / "workflows" / "ci.yml").read_text(encoding="utf-8")
    if not re.search(r"^env:\n(?:  .*\n)*?  CY_SWIFT_PIN_ENFORCE: '1'", workflow, re.MULTILINE):
        failures.append("the CI workflow does not set CY_SWIFT_PIN_ENFORCE: '1' for every job")
    return failures


def windows_runs_the_swift_package_and_builds_no_game_module(root: pathlib.Path) -> list[str]:
    """On Windows the package's tests are registered and game modules are declined, without bash.

    `bash -lc` on a Windows runner may be WSL's, so the driver runs Swift directly there; and a game
    module is a `lib<target>.so` nobody has ported to a DLL, so `--probe` declines while
    `--probe-package` answers.
    """
    driver = _load_swift_driver(root)
    pin = driver.pinned_version()
    banner = f"compnerd.org Swift version {pin} (swift-{pin}-RELEASE)"
    failures = []
    code, _, _ = _probe_against(driver, banner, enforce=True, platform="win32", package_only=True)
    if code != 0:
        failures.append(f"--probe-package on Windows answered {code}, expected 0")
    code, _, log = _probe_against(driver, banner, enforce=True, platform="win32")
    if code != 1 or "Windows" not in log:
        failures.append(f"--probe on Windows answered {code} ({log.strip()}); game modules must "
                        "be declined with the reason")
    code, _, _ = _probe_against(driver, banner, enforce=True, platform="linux")
    if code != 0:
        failures.append(f"--probe on Linux with the pinned toolchain answered {code}")
    seen: list[list[str]] = []
    real_run, real_platform = driver.subprocess.run, driver.sys.platform

    def record(argv, **_kwargs):
        seen.append(list(argv))
        return subprocess.CompletedProcess(argv, 0, "", "")

    driver.subprocess.run, driver.sys.platform = record, "win32"
    try:
        with tempfile.TemporaryDirectory() as scratch:
            driver.SWIFTPM_LOCK = pathlib.Path(scratch) / "swiftpm.lock"
            driver.swift(["swift", "test"])
    finally:
        driver.subprocess.run, driver.sys.platform = real_run, real_platform
    if not seen or seen[0][0] != "swift" or "--build-system" not in seen[0]:
        failures.append(f"on Windows `swift test` ran as {seen!r}; expected swift itself, with "
                        "--build-system native, and no shell")
    return failures


def a_recipe_never_accepts_a_flag_it_then_ignores(root: pathlib.Path) -> list[str]:
    """A flag that is accepted and ignored is worse than one that is rejected.

    The case above catches a recipe that never binds `{{args}}` and so parses NOTHING. This one
    catches the half-done version, which reads as correct and is harder to see: the loop DOES
    recognise the flag and strip it out of the list, stores its value — and then nothing downstream
    ever reads that variable. The flag is consumed and dropped. No error, no warning, exit 0.

    Found closing M11.d, in `_ctest`. `--platform` was pulled out of the argument list and never
    handed to `build-engine`, so `just test-render --platform <anything>` built the host and ran the
    whole unfiltered suite while reporting the platform's name back to the developer who asked for
    it. Measured before the fix: three different argument lists selected the SAME 20 tests. Every
    caller who has ever written `just test-<kind> ... --platform ...` — in a terminal, in CI, in a
    milestone gate — was reading an unfiltered run as a filtered one.

    Two shapes are offences, and both mean "accepted, then dropped":
      * a `case` arm for a flag whose body is empty, and
      * a variable an argument loop WRITES that the recipe never READS.
    Forwarding a flag on wholesale is not an offence and is not checked here: a recipe that passes
    `${rest}` to a tool with an argument parser (`ship.py`, a benchmark runner) has handed the
    rejection to something that will actually perform it.
    """
    failures = []
    for just_file in sorted((root / "just").glob("*.just")):
        for name, body in _recipe_bodies(just_file.read_text(encoding="utf-8")):
            text = "\n".join(body)
            read = set(SHELL_READ.findall(text))
            for span in ARITHMETIC.findall(text):
                read.update(SHELL_WORD.findall(span))

            for variable, loop in _argument_loops(body):
                for line in loop:
                    arm = FLAG_ARM.match(line)
                    if arm and not arm.group(2).replace(";;", "").replace(";&", "").strip():
                        failures.append(
                            f"{just_file.name}: `{name}` matches {arm.group(1)} and does nothing "
                            f"with it; the flag is accepted and dropped"
                        )
                written = set(SHELL_WRITE.findall("\n".join(loop)))
                for target in sorted(written - read - {variable, "IFS"}):
                    failures.append(
                        f"{just_file.name}: `{name}` stores a flag's value in ${target} inside its "
                        f"argument loop and never reads it; the flag is accepted and dropped. "
                        f"Honour it or refuse it by name — silently continuing is the one option "
                        f"that is not allowed"
                    )
    return failures


def a_recipe_that_disables_a_feature_disables_what_needs_it(root: pathlib.Path) -> list[str]:
    """Turning an option OFF must turn off every option that REQUIRES it, or configure refuses.

    `cmake/features.cmake` declares dependencies as FEATURE|EVERY_OPTION_IT_REQUIRES and refuses at
    configure time when a feature is on and its dependency is off. That refusal is the design working.
    What breaks is a RECIPE that turns a dependency off and leaves a dependent at its default ON.

    The case that put this here, found closing M11.c: `just test-sanitize` has configured with
    `-D CY_SHADER_SLANG=OFF` since M4 — a sanitized build has no use for a shader front end. M11.c then
    added CY_SHADER_DXIL, defaulting ON, declaring `CY_SHADER_DXIL|CY_SHADER_SLANG`. Every sanitized
    configure died in seconds with "CY_SHADER_DXIL is ON but requires CY_SHADER_SLANG, which is OFF",
    and SEVEN criteria across five already-closed milestones — m1:asan-jobs, m1:tsan-jobs, m2:asan-world,
    m2:tsan-world, m3:sanitizers-render, m4:sanitizers, m5:sanitizers — went red at once. None of them
    failed on its subject; there had been no ASan, UBSan or TSan run at all since that commit.

    This checks the invariant rather than the instance, so the next option to depend on a disabled one
    is caught when it is added and not five milestones later.
    """
    features = (root / "cmake" / "features.cmake").read_text(encoding="utf-8")
    block = re.search(
        r"set\(CY_FEATURE_REQUIRES_ALL(.*?)CACHE INTERNAL", features, re.S
    )
    requires: dict[str, list[str]] = {}
    if block:
        for row in re.findall(r'"([A-Z0-9_]+)\|([^"]+)"', block.group(1)):
            requires[row[0]] = row[1].split()

    failures = []
    for just_file in sorted((root / "just").glob("*.just")):
        text = just_file.read_text(encoding="utf-8")
        # A recipe may span lines with a trailing backslash; join them before reading the flags.
        joined = re.sub(r"\\\n\s*", " ", text)
        for line in joined.splitlines():
            off = set(re.findall(r"-D\s+\"?([A-Z0-9_]+)=OFF", line))
            if not off:
                continue
            on = set(re.findall(r"-D\s+\"?([A-Z0-9_]+)=ON", line))
            for feature, needs in requires.items():
                if feature in off or feature in on:
                    continue
                missing = [n for n in needs if n in off]
                if missing:
                    failures.append(
                        f"{just_file.name}: a configure turns {', '.join(missing)} OFF while "
                        f"{feature} keeps its default; {feature} requires {' '.join(needs)}, so this "
                        f"configure is refused before it compiles anything"
                    )
    return failures


def a_test_never_writes_into_the_callers_directory(root: pathlib.Path) -> list[str]:
    """A test that dirties the tree cannot be used as evidence.

    `write_png("name.png", ...)` with a bare filename lands in whatever directory the suite was
    invoked from — the repository root, for anyone running `just test-render` by hand. Three
    separate suites have done it: the VFX compiler and GPU-pass tests left `vfx-kernel.slang`,
    `vfx-dispatch.slang` and `vfx-sampler.slang` in the root, and the forward-material test left two
    PNGs there that were then COMMITTED.

    The cost is not tidiness. `falsify --mutate-the-tree` refuses to run in a dirty tree, because a
    mutation applied to one "could not be told from what is already there" — so the stray output
    BLOCKED THE FALSIFIABILITY PROOF of the very criterion the test exists to serve. A destination
    the run owns is what makes a test usable as evidence.
    """
    failures = []
    bare = re.compile(r'(?:write_png|std::fopen|fopen)\s*\(\s*"([A-Za-z0-9_.-]+\.(?:png|slang|json|txt))"')
    for path in sorted((root / "src").rglob("*.cpp")) + sorted((root / "tests").rglob("*.cpp")):
        if "/tests/" not in str(path) and not path.name.startswith("test_"):
            continue
        for match in bare.finditer(path.read_text(encoding="utf-8", errors="replace")):
            failures.append(
                f"{path.relative_to(root)}: writes {match.group(1)!r} by bare filename, so it lands "
                f"in the caller's working directory; write it under a directory the run owns"
            )
    return failures


# --- Two cores stay free, machine-wide -------------------------------------------------------------
#
# The owner's rule since M11.c's fifth close: however many builds run at once, the compile jobs
# between them stay at or below cores - 2. Three pieces hold it, and each has a case below: the
# per-build default (`just _jobs`, tools/workflow/jobs.sh), the machine-wide pool every compile and
# link goes through (tools/workflow/job_slot.py, installed by cmake/launchers.cmake), and the recipes
# actually asking for those numbers rather than for the tool's own default of every core.


def _fake_nproc(directory: pathlib.Path, cores: int) -> dict[str, str]:
    """An environment whose `nproc` answers `cores`, with no CI, CY_JOBS or reservation set."""
    shim = directory / f"nproc-{cores}"
    shim.mkdir(exist_ok=True)
    script = shim / "nproc"
    script.write_text(f"#!/bin/sh\necho {cores}\n", encoding="utf-8")
    script.chmod(0o755)
    environment = {key: value for key, value in os.environ.items()
                   if key not in ("CI", "GITHUB_ACTIONS", "CY_JOBS", "CY_RESERVED_CORES")}
    environment["PATH"] = f"{shim}{os.pathsep}{environment.get('PATH', '')}"
    return environment


def a_build_leaves_two_cores_free_by_default(root: pathlib.Path) -> list[str]:
    """`just _jobs` is max(1, cores - 2) unless CY_JOBS says otherwise; a CI runner keeps every core.

    Until M11.c's fifth close no recipe chose a count at all: `build-engine` passed `-j` only when
    CY_JOBS was set, so Ninja ran cores + 2 jobs, and `quality-lint`'s `xargs -P` was `nproc`. The
    24-core workstation the ledger closes on had nothing left for its desktop or for the tests with
    wall-clock budgets running beside a build.
    """
    failures = []
    with tempfile.TemporaryDirectory(prefix="cy-jobs-") as scratch:
        for cores, expected in ((24, 22), (8, 6), (4, 2), (3, 1), (2, 1), (1, 1)):
            environment = _fake_nproc(pathlib.Path(scratch), cores)
            for arguments, what in ((["just", "_jobs"], "just _jobs"),
                                    (["bash", "tools/workflow/jobs.sh", "machine"], "jobs.sh machine")):
                answer = subprocess.run(arguments, cwd=root, env=environment, capture_output=True,
                                        text=True, check=False).stdout.strip()
                if answer != str(expected):
                    failures.append(f"{what} on {cores} cores answered {answer!r}, expected {expected}")
        environment = _fake_nproc(pathlib.Path(scratch), 24)
        overrides = (({"CY_JOBS": "5"}, "5", "CY_JOBS=5 must win"),
                     ({"CI": "true"}, "24", "a CI runner keeps every core"),
                     ({"CY_RESERVED_CORES": "4"}, "20", "CY_RESERVED_CORES=4 reserves four"))
        for extra, expected, why in overrides:
            answer = subprocess.run(["just", "_jobs"], cwd=root, env={**environment, **extra},
                                    capture_output=True, text=True, check=False).stdout.strip()
            if answer != expected:
                failures.append(f"just _jobs with {extra} on 24 cores answered {answer!r}: {why}")
        machine = subprocess.run(["bash", "tools/workflow/jobs.sh", "machine"], cwd=root,
                                 env={**environment, "CY_JOBS": "40"}, capture_output=True,
                                 text=True, check=False).stdout.strip()
        if machine != "22":
            failures.append(f"jobs.sh machine with CY_JOBS=40 answered {machine!r}: CY_JOBS is one "
                            "build's share and must not raise the machine's cap")
    return failures


# Where a recipe hands a job count to a tool, and the argument that must carry `just _jobs`.
_JOB_SITES = (
    (re.compile(r"\bcmake (?:\"\$\{build\[@\]\}\"|--build\b)"), "--parallel \"$(just _jobs)\""),
    (re.compile(r"\bcargo (?:build|test|clippy|run)\b"), "--jobs \"$(just _jobs)\""),
    (re.compile(r"\bxargs\b.*-P\b"), "-P \"${jobs}\""),
)


def no_recipe_asks_for_every_core(root: pathlib.Path) -> list[str]:
    """Every compile a recipe starts is given `just _jobs`, and no recipe counts cores itself.

    A tool left to its own default takes every core — Ninja cores + 2, Cargo and `xargs -P $(nproc)`
    the core count — so a site that drops the argument goes back to exactly what the owner ruled out.
    The core count is read in ONE place, tools/workflow/jobs.sh; a second copy of the arithmetic in a
    recipe is how the two would drift. ctest is the exception by design: it runs one test at a time
    unless CY_JOBS says otherwise, because the suites carry wall-clock budgets.
    """
    failures = []
    for just_file in sorted((root / "just").glob("*.just")):
        text = just_file.read_text(encoding="utf-8")
        joined = re.sub(r"\\\n\s*", " ", text)
        for number, line in enumerate(joined.splitlines(), 1):
            code = line.split(" #", 1)[0]
            if code.lstrip().startswith(("#", "echo")):
                continue
            for counter in ("nproc", "_NPROCESSORS_ONLN", "hw.logicalcpu", "cpu_count"):
                if re.search(rf"\b{re.escape(counter)}\b", code):
                    failures.append(f"{just_file.name}: counts cores itself ({counter}): "
                                    f"{code.strip()[:100]} — use `just _jobs`")
            for site, argument in _JOB_SITES:
                if site.search(code) and argument not in code:
                    failures.append(f"{just_file.name}: `{code.strip()[:90]}` does not pass "
                                    f"{argument}, so the tool takes every core")
            if re.search(r"ctest_args\+=\(--parallel", code) and "CY_JOBS" not in code:
                failures.append(f"{just_file.name}: ctest is given a parallel level other than "
                                "CY_JOBS; the suites' wall-clock budgets assume one test at a time")
    return failures


def _pool_job(root: pathlib.Path, pool: str, slots: int, log: pathlib.Path, label: str,
              seconds: float) -> subprocess.Popen:
    """One compile of a fake build: holds its slot for `seconds` and logs when it ran."""
    command = (f'echo "start {label} $(date +%s.%N)" >> "{log}"; sleep {seconds}; '
               f'echo "end {label} $(date +%s.%N)" >> "{log}"')
    return subprocess.Popen(
        [sys.executable, str(root / "tools/workflow/job_slot.py"), "--slots", str(slots),
         "--nice", "0", "--", "sh", "-c", command],
        env={**os.environ, "CY_JOB_SLOT_DIR": pool})


def overlapping_builds_share_one_pool(root: pathlib.Path) -> list[str]:
    """Two builds of eight jobs each, over a pool of three slots: never more than three at once.

    This is what makes the rule machine-wide. A per-build `-j` of cores - 2 is kept by each build
    and broken by any two of them together — the ledger runs up to eight criteria at once, the
    matrix several trees, and four agents four builds. Both builds must also make progress while
    the other runs: a pool one build could monopolise would only move the overload into a queue.
    """
    failures = []
    slots, per_build, seconds = 3, 8, 0.4
    with tempfile.TemporaryDirectory(prefix="cy-pool-") as scratch:
        log = pathlib.Path(scratch) / "log"
        pool = str(pathlib.Path(scratch) / "pool")
        jobs = []
        for index in range(per_build):
            for build in ("a", "b"):
                jobs.append(_pool_job(root, pool, slots, log, f"{build}{index}", seconds))
        codes = [job.wait(timeout=120) for job in jobs]
        if any(codes):
            failures.append(f"a pooled job failed: exit codes {codes}")
        events = sorted((float(stamp), kind, label) for kind, label, stamp in
                        (line.split() for line in log.read_text(encoding="utf-8").splitlines()))
        running, peak, order = 0, 0, []
        for _stamp, kind, label in events:
            running += 1 if kind == "start" else -1
            peak = max(peak, running)
            if kind == "end":
                order.append(label[0])
        if peak > slots:
            failures.append(f"{peak} jobs ran at once over a pool of {slots} slots")
        if peak < 2:
            failures.append(f"at most {peak} job ran at once over {slots} slots; the pool serialises")
        first_half = order[: len(order) // 2]
        if "a" not in first_half or "b" not in first_half:
            failures.append(f"one build finished half of all jobs alone ({''.join(order)}): the "
                            "pool let it monopolise the slots while the other waited")
    return failures


def _build_lock_preamble(root: pathlib.Path) -> str:
    """The lock section of `build-engine`, lifted verbatim from just/build.just.

    Lifted rather than reimplemented: a copy of the lock in this file would go on passing after the
    real one broke, which is exactly what happened to the arrangement this replaced.
    """
    text = (root / "just/build.just").read_text(encoding="utf-8")
    lines = text.splitlines()
    starts = [i for i, line in enumerate(lines) if line.strip().startswith('lock_dir="${CY_BUILD_DIR')]
    ends = [i for i, line in enumerate(lines) if '==> configure' in line]
    if not starts or not ends:
        raise AssertionError("just/build.just: cannot find the build lock between lock_dir and "
                             "the configure banner; this test needs updating with the recipe")
    body = [line[4:] if line.startswith("    ") else line for line in lines[starts[0]:ends[0]]]
    return "\n".join(body)


def _bash() -> str:
    """A POSIX shell that can open the Windows paths this test writes.

    `bash` on a Windows PATH is usually System32's, which is WSL — it reads `C:/...` as a relative
    path under its own root and reports the script as missing. Git for Windows' bash, which is what
    `just` itself runs recipes under there, can open it. CY_BASH overrides the choice.
    """
    override = os.environ.get("CY_BASH")
    if override:
        return override
    found = shutil.which("bash")
    if os.name != "nt":
        return found or "bash"
    if found and "system32" not in found.lower():
        return found
    for candidate in (r"C:\Program Files\Git\bin\bash.exe",
                      r"C:\Program Files\Git\usr\bin\bash.exe"):
        if pathlib.Path(candidate).is_file():
            return candidate
    return found or "bash"


def _locked_build(root: pathlib.Path, tree: pathlib.Path, log: pathlib.Path, label: str,
                  seconds: float, scratch: pathlib.Path,
                  environment: dict[str, str] | None = None) -> subprocess.Popen:
    """A fake build that takes the real lock, records when it held it, and releases it.

    Through a file rather than `bash -c`: Windows has no argv array, so a multi-line script handed
    to `-c` is mangled by command-line quoting before bash ever sees it.
    """
    script = "\n".join([
        "set -euo pipefail",
        "profile=dev",
        f'CY_BUILD_DIR="{tree.as_posix()}"',
        _build_lock_preamble(root),
        f'echo "start {label} $(date +%s.%N)" >> "{log.as_posix()}"',
        f"sleep {seconds}",
        f'echo "end {label} $(date +%s.%N)" >> "{log.as_posix()}"',
        "",
    ])
    path = scratch / f"build-{label}.sh"
    path.write_text(script, encoding="utf-8", newline="\n")
    # as_posix(), because a Windows path handed to Git Bash loses its backslashes.
    return subprocess.Popen([_bash(), path.as_posix()], env=environment,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)


def two_builds_on_one_tree_take_turns(root: pathlib.Path) -> list[str]:
    """Two concurrent builds of one tree serialise, and BOTH of them finish.

    The second half is the regression. Until this test existed the lock fell through to
    `ln -s "$$"`, which cannot succeed under MSYS — the environment `just` runs a shebang recipe
    under on Windows — so the waiter looped forever instead of ever acquiring. Nothing failed; the
    job simply span at ~0% CPU until GitHub cancelled it at the six-hour default (run
    36332309125), and every Windows and macOS test job sat behind it. A lock that never grants is
    indistinguishable from a slow build unless something waits on it with a timeout, so this case
    does exactly that.
    """
    failures = []
    hold = 0.6
    with tempfile.TemporaryDirectory(prefix="cy-lock-") as scratch:
        # resolve(), because Windows hands out 8.3 short names ("ANDERS~1") for a temporary
        # directory under a long user name, and Git Bash cannot open one.
        work = pathlib.Path(scratch).resolve()
        tree = work / "tree"
        tree.mkdir()
        log = work / "log"
        log.touch()
        first = _locked_build(root, tree, log, "a", hold, work)
        second = _locked_build(root, tree, log, "b", hold, work)
        for name, job in (("a", first), ("b", second)):
            try:
                code = job.wait(timeout=60)
            except subprocess.TimeoutExpired:
                job.kill()
                failures.append(f"build {name} never acquired the lock on an uncontended tree "
                                "within 60s: the lock does not grant on this platform")
                continue
            if code != 0:
                failures.append(f"build {name} exited {code}: {job.stderr.read().strip()[:200]}")
        if failures:
            return failures

        events = sorted((float(stamp), kind, label) for kind, label, stamp in
                        (line.split() for line in log.read_text(encoding="utf-8").splitlines()))
        if len(events) != 4:
            return [f"expected two builds to record a start and an end each, got {events}"]
        running = 0
        for _stamp, kind, _label in events:
            running += 1 if kind == "start" else -1
            if running > 1:
                failures.append("both builds held the tree at once; the lock does not exclude")
                break

        # A lock left by a dead owner is reaped rather than wedging the tree forever.
        lock = tree / ".cy-build.lock.d"
        lock.mkdir()
        (lock / "pid").write_text("999999999\n", encoding="utf-8")
        stale_log = work / "stale"
        stale_log.touch()
        reaper = _locked_build(root, tree, stale_log, "c", 0.05, work)
        try:
            if reaper.wait(timeout=60) != 0:
                failures.append(f"the build that met a dead owner's lock failed: "
                                f"{reaper.stderr.read().strip()[:200]}")
        except subprocess.TimeoutExpired:
            reaper.kill()
            failures.append("a lock left by a dead owner was never reaped; the tree stays wedged")

        # A lock naming ANOTHER host is stale whatever its PID: `actions/cache` restores one another
        # runner left, and its PID may happen to match a live process here.
        lock.mkdir()
        (lock / "pid").write_text(f"{os.getpid()}@another-runner\n", encoding="utf-8")
        foreign_log = work / "foreign"
        foreign_log.touch()
        foreigner = _locked_build(root, tree, foreign_log, "d", 0.05, work)
        try:
            if foreigner.wait(timeout=60) != 0:
                failures.append(f"the build that met another host's lock failed: "
                                f"{foreigner.stderr.read().strip()[:200]}")
        except subprocess.TimeoutExpired:
            foreigner.kill()
            failures.append("a lock restored from another runner was never reaped, though its PID "
                            "is live here")

        # A LIVE owner's lock is neither reaped nor deleted by the waiter. The owner has to be a
        # real shell, not a PID this process invents: under MSYS `kill -0` reads the shell's own
        # process table, in which a native Windows PID does not appear and would look dead.
        # AS A HOSTED RUNNER, where GITHUB_ACTIONS is set: the lock once purged any lock on CI before
        # waiting, which took a live owner's lock too, and so this check passed on every developer
        # machine and failed on every runner.
        hosted = {**os.environ, "GITHUB_ACTIONS": "true"}
        held_log = work / "held"
        held_log.touch()
        owner = _locked_build(root, tree, held_log, "e", 2.0, work, hosted)
        deadline = time.time() + 20
        while not (lock / "pid").is_file() and time.time() < deadline:
            time.sleep(0.02)
        if not (lock / "pid").is_file():
            owner.kill()
            failures.append("the holding build never recorded its PID in the lock")
            return failures
        holder = (lock / "pid").read_text(encoding="utf-8").strip()
        waiter_log = work / "waiter"
        waiter_log.touch()
        waiter = _locked_build(root, tree, waiter_log, "f", 0.05, work, hosted)
        time.sleep(0.6)
        still = (lock / "pid").read_text(encoding="utf-8").strip() if (lock / "pid").is_file() else ""
        if still != holder:
            failures.append(f"a waiter removed or replaced a live owner's lock "
                            f"(owner {holder!r}, now {still!r})")
        for name, job in (("e", owner), ("f", waiter)):
            try:
                if job.wait(timeout=60) != 0:
                    failures.append(f"build {name} exited non-zero: "
                                    f"{job.stderr.read().strip()[:200]}")
            except subprocess.TimeoutExpired:
                job.kill()
                failures.append(f"build {name} never finished")
    return failures


def a_link_gets_no_jobserver_and_a_fixed_lto_parallelism(root: pathlib.Path) -> list[str]:
    """A link is handed no jobserver; its LTO parallelism is fixed at the slots it holds.

    Until M11.c's seventh close the pool handed every link a GNU make jobserver holding the slots
    free at that moment. GCC 13.3's `lto1 -fwpa` takes one token per partition it streams and
    returns them only after the last fork, so a link whose partitions outnumbered its tokens waited
    on the pipe for ever, and a saturated pool hands a link no tokens as a matter of course. Now a
    link gets no jobserver at all — one inherited from a make above it is stripped too, because GCC
    takes a jobserver over a fixed `-flto=N` when it finds one — and the launcher reads N from the
    link's own last `-flto=N`, holds that many slots, and pins `-flto=<held>` on a link that named
    none or more than the pool has. A link without LTO holds one slot. rustc keeps `--jobserver`:
    it is a cooperative client that never waits on the pipe.
    """
    failures = []
    script = str(root / "tools/workflow/job_slot.py")
    echo = ["sh", "-c", 'echo "[$MAKEFLAGS]"; echo "$*"', "_"]
    stale = "-j5 --jobserver-auth=3,4"
    cases = (
        # (pool slots, the link's own words, expected MAKEFLAGS, expected words appended)
        (4, ["c++", "-flto=auto", "-o", "x"], "[]", " -flto=4"),
        (4, ["c++", "-flto", "-o", "x"], "[]", " -flto=4"),
        (2, ["c++", "-flto=auto", "-flto=4", "-o", "x"], "[]", " -flto=2"),
        (4, ["c++", "-flto=auto", "-flto=4", "-o", "x"], "[]", ""),
        (4, ["c++", "-flto=8", "-o", "x"], "[]", " -flto=4"),
        (4, ["c++", "-o", "x"], "[]", ""),
    )
    with tempfile.TemporaryDirectory(prefix="cy-link-") as scratch:
        pool = str(pathlib.Path(scratch) / "pool")
        environment = {**os.environ, "CY_JOB_SLOT_DIR": pool, "MAKEFLAGS": stale}
        for slots, words, makeflags, appended in cases:
            result = subprocess.run([sys.executable, script, "--slots", str(slots), "--link", "--",
                                     *echo, *words], env=environment, capture_output=True,
                                    text=True, check=False)
            lines = result.stdout.splitlines()
            if len(lines) != 2 or result.returncode:
                failures.append(f"a link {words} on {slots} slots failed: {result.stderr.strip()}")
                continue
            if lines[0] != makeflags:
                failures.append(f"a link {words} ran with MAKEFLAGS {lines[0]}, expected "
                                f"{makeflags}: a link must find no jobserver")
            if lines[1] != " ".join(words) + appended:
                failures.append(f"a link {words} on {slots} slots ran as {lines[1]!r}, expected "
                                f"{' '.join(words) + appended!r}")
        failures.extend(_a_link_without_lto_holds_one_slot(root, pool))
        rustc = subprocess.run([sys.executable, script, "--slots", "4", "--jobserver", "--", *echo],
                               env=environment, capture_output=True, text=True, check=False).stdout
        if "--jobserver-auth=" not in rustc or stale.split()[1] in rustc:
            failures.append(f"rustc's jobserver form got MAKEFLAGS {rustc!r}: expected the pool's "
                            "jobserver in place of the inherited one")
    return failures


def _a_link_without_lto_holds_one_slot(root: pathlib.Path, pool: str) -> list[str]:
    """Three quick compiles finish beside a non-LTO link on a pool of 4: it left three slots."""
    script = str(root / "tools/workflow/job_slot.py")
    environment = {**os.environ, "CY_JOB_SLOT_DIR": pool}
    link = subprocess.Popen([sys.executable, script, "--slots", "4", "--link", "--nice", "0", "--",
                             "sh", "-c", "sleep 2", "_", "c++", "-o", "x"], env=environment)
    time.sleep(0.5)
    log = pathlib.Path(pool).parent / "one-slot.log"
    started = time.monotonic()
    compiles = [_pool_job(root, pool, 4, log, f"c{index}", 0.1) for index in range(3)]
    codes = [job.wait(timeout=30) for job in compiles]
    elapsed = time.monotonic() - started
    link.wait(timeout=30)
    if any(codes):
        return [f"a compile beside a non-LTO link failed: exit codes {codes}"]
    if elapsed > 1.2:
        return [f"three 0.1 s compiles beside a non-LTO link on a pool of 4 took {elapsed:.1f} s: "
                "the link held more than its one slot"]
    return []


def _probe_link_launcher(root: pathlib.Path, scratch: pathlib.Path, cores: int) -> pathlib.Path:
    """The `job-slot-link` cmake/launchers.cmake writes for a tree on a `cores`-core machine.

    A one-file project that includes the engine's own launcher modules, configured with an `nproc`
    that answers `cores`, so the pool it bakes in has `cores - 2` slots. The launcher is what the
    ledger's links actually run through, whatever options this revision bakes into it.
    """
    project = scratch / "project"
    project.mkdir(exist_ok=True)
    (project / "main.c").write_text("int main(void) { return 0; }\n", encoding="utf-8")
    (project / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.28)\nproject(probe C)\n"
        f'list(APPEND CMAKE_MODULE_PATH "{root}/cmake")\ninclude(launchers)\n'
        "add_executable(probe main.c)\n", encoding="utf-8")
    tree = scratch / f"tree-{cores}"
    configured = subprocess.run(["cmake", "-S", str(project), "-B", str(tree), "-G",
                                 "Unix Makefiles", f"-DCY_CCACHE_DIR={scratch / 'ccache'}"],
                                env=_fake_nproc(scratch, cores), capture_output=True, text=True,
                                check=False)
    if configured.returncode:
        raise RuntimeError("the probe project did not configure: "
                           f"{configured.stderr.strip()[-300:]}")
    launcher = tree / "cy-launchers" / "job-slot-link"
    if not launcher.is_file():
        raise RuntimeError(f"the probe project wrote no link launcher at {launcher}")
    return launcher


def _gcc_lto_objects(directory: pathlib.Path, count: int) -> list[str]:
    """`count` objects of a small C program compiled for LTO, or [] when `cc` is not GCC.

    Every function is distinct and not inlinable, so that WPA keeps one partition per function
    under `-flto-partition=max` rather than folding identical bodies into one: the hang needs more
    partitions than the link has tokens.
    """
    version = subprocess.run(["cc", "-v"], capture_output=True, text=True, check=False).stderr
    if "gcc version" not in version:
        return []
    sources = []
    for index in range(1, count):
        source = directory / f"f{index}.c"
        source.write_text(f"__attribute__((noinline)) int f{index}(int x) {{ volatile int y = x; "
                          f"for (int i = 0; i < 1000; ++i) y = y * (3 + {index}) + i; "
                          "return y; }\n",
                          encoding="utf-8")
        sources.append(source)
    declarations = " ".join(f"int f{index}(int);" for index in range(1, count))
    total = " + ".join(f"f{index}({index})" for index in range(1, count))
    main = directory / "main.c"
    main.write_text(f"#include <stdio.h>\n{declarations}\nint main(void) {{ printf(\"%d\\n\", "
                    f"{total}); return 0; }}\n", encoding="utf-8")
    sources.append(main)
    objects = []
    for source in sources:
        target = source.with_suffix(".o")
        subprocess.run(["cc", "-O2", "-flto=auto", "-fno-fat-lto-objects", "-c", str(source), "-o",
                        str(target)], check=True, capture_output=True)
        objects.append(str(target))
    return objects


def an_lto_link_in_a_saturated_pool_completes(root: pathlib.Path) -> list[str]:
    """A real GCC LTO link started while every slot is busy links once they free; it never hangs.

    The shape that stalled M11.c's seventh close: the matrix building three rows at once had every
    slot taken when the release row's links came up. With the jobserver the pool then handed a
    link, GCC 13.3 waited on an empty pipe for ever (reproduced alone: `job_slot.py --slots 1
    --jobserver` around the link hung until killed at 300 s; without the jobserver it linked in
    1 s). Nine objects and `-flto-partition=max` make the link stream several partitions, which is
    what makes the hang deterministic; the link is bounded by a timeout and killed as a group.
    """
    if shutil.which("cmake") is None:
        return ["cmake is not on PATH; the link launcher cannot be configured"]
    failures = []
    with tempfile.TemporaryDirectory(prefix="cy-lto-link-") as scratch_name:
        scratch = pathlib.Path(scratch_name)
        objects = _gcc_lto_objects(scratch, 9)
        if not objects:
            return ["`cc` is not GCC; an LTO link's behaviour inside the pool cannot be checked"]
        try:
            launcher = _probe_link_launcher(root, scratch, cores=5)
        except RuntimeError as error:
            return [str(error)]
        pool = str(scratch / "pool")
        holders = [_pool_job(root, pool, 3, scratch / "log", f"h{index}", 4) for index in range(3)]
        time.sleep(0.5)
        program = scratch / "prog"
        link = subprocess.Popen([str(launcher), "cc", "-O2", "-flto=auto", "-flto-partition=max",
                                 "-o", str(program), *objects],
                                env={**os.environ, "CY_JOB_SLOT_DIR": pool},
                                stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True,
                                start_new_session=True)
        try:
            _, errors = link.communicate(timeout=90)
        except subprocess.TimeoutExpired:
            os.killpg(link.pid, signal.SIGKILL)
            link.wait()
            failures.append("an LTO link started inside a saturated pool of 3 had not finished "
                            "after 90 s: the link waited for a jobserver token that never came")
        else:
            if link.returncode or not program.is_file():
                failures.append(f"the LTO link failed ({link.returncode}): {errors.strip()[-300:]}")
        for holder in holders:
            holder.wait(timeout=30)
    return failures


_FAKE_LTO_LINK = """#!/bin/sh
# A GCC link's LTRANS stage without GCC: N jobs at once for the last -flto=N on the line, and one
# per core of the workstation (24) for `-flto` or `-flto=auto`, exactly as GCC does with no
# jobserver to read. Each job logs when it ran, like the pool's fake compiles.
log=$1; shift
jobs=24
for word in "$@"; do
    case "$word" in
        -flto=[0-9]*) jobs=${word#-flto=} ;;
        -flto|-flto=*) jobs=24 ;;
    esac
done
i=0
while [ "$i" -lt "$jobs" ]; do
    (echo "start link$$-$i $(date +%s.%N)" >> "$log"; sleep 0.5;
     echo "end link$$-$i $(date +%s.%N)" >> "$log") &
    i=$((i + 1))
done
wait
"""


def _peak_running(log: pathlib.Path) -> int:
    events = sorted((float(stamp), kind) for kind, _label, stamp in
                    (line.split() for line in log.read_text(encoding="utf-8").splitlines()))
    running = peak = 0
    for _stamp, kind in events:
        running += 1 if kind == "start" else -1
        peak = max(peak, running)
    return peak


def lto_links_and_compiles_together_never_exceed_the_pool(root: pathlib.Path) -> list[str]:
    """Two LTO links overlapping eight compiles on a pool of 6 never run more than 6 jobs at once.

    The machine-wide cap is only a cap if a link's LTRANS jobs count against it. The launcher must
    hold as many slots as the link will run jobs before the link starts — not one slot plus a
    jobserver the link ignores or hangs on — and pin the link to that many when it asked for
    `auto`. The compiles start first so that the pool is full when the links arrive, which is the
    matrix's shape; the fake link runs GCC's parallelism for the flags it is given.
    """
    if shutil.which("cmake") is None:
        return ["cmake is not on PATH; the link launcher cannot be configured"]
    failures = []
    slots = 6
    with tempfile.TemporaryDirectory(prefix="cy-lto-pool-") as scratch_name:
        scratch = pathlib.Path(scratch_name)
        try:
            launcher = _probe_link_launcher(root, scratch, cores=slots + 2)
        except RuntimeError as error:
            return [str(error)]
        fake = scratch / "fake-lto-link.sh"
        fake.write_text(_FAKE_LTO_LINK, encoding="utf-8")
        pool, log = str(scratch / "pool"), scratch / "log"
        compiles = [_pool_job(root, pool, slots, log, f"c{index}", 0.6) for index in range(8)]
        time.sleep(0.2)
        environment = {**os.environ, "CY_JOB_SLOT_DIR": pool}
        links = [subprocess.Popen([str(launcher), "sh", str(fake), str(log), "-flto=auto", "-o",
                                   f"link{index}"], env=environment) for index in range(2)]
        codes = [job.wait(timeout=120) for job in (*compiles, *links)]
        if any(codes):
            failures.append(f"a job failed: exit codes {codes}")
        peak = _peak_running(log)
        if peak > slots:
            failures.append(f"{peak} jobs ran at once over a pool of {slots} slots while two LTO "
                            "links overlapped eight compiles")
        link_jobs = sum(1 for line in log.read_text(encoding="utf-8").splitlines()
                        if line.startswith("start link"))
        if link_jobs != 8:
            failures.append(f"the two links ran {link_jobs} LTRANS jobs between them, expected 4 "
                            "each: an `-flto=auto` link must be pinned to the slots it holds")
    return failures


def the_pool_reaches_every_compile_and_link(root: pathlib.Path) -> list[str]:
    """cmake/launchers.cmake puts the pool before every compile and link — and nowhere on CI.

    Configures AND BUILDS a one-file project that includes the engine's own modules, and reads the
    launchers CMake recorded. With ccache present the pool must be ccache's `prefix_command` (so a
    cache hit takes no slot); without it, the compile launcher itself.

    THE BUILD IS THE POINT. The first version of the pool handed ccache `prefix_command=python3 -I
    -S job_slot.py --slots 22 --`; ccache looks every word of a prefix up as a program, so every
    compile failed with "ccache: error: -I: No such file or directory" — and a check that only read
    the configured launcher strings passed it.
    """
    cmake = shutil.which("cmake")
    if cmake is None:
        return ["cmake is not on PATH; the launcher configuration cannot be checked"]
    failures = []
    with tempfile.TemporaryDirectory(prefix="cy-launchers-") as scratch:
        project = pathlib.Path(scratch) / "project"
        project.mkdir()
        (project / "main.c").write_text("int main(void) { return 0; }\n", encoding="utf-8")
        (project / "CMakeLists.txt").write_text(
            "cmake_minimum_required(VERSION 3.28)\nproject(probe C CXX)\n"
            f'list(APPEND CMAKE_MODULE_PATH "{root}/cmake")\n'
            "include(launchers)\n"
            "add_executable(probe main.c)\n"
            'file(WRITE "${CMAKE_BINARY_DIR}/launchers.txt"\n'
            '  "compile=${CMAKE_C_COMPILER_LAUNCHER}\\nlink=${CMAKE_C_LINKER_LAUNCHER}\\n")\n',
            encoding="utf-8")
        base = {key: value for key, value in os.environ.items()
                if key not in ("CI", "GITHUB_ACTIONS", "CMAKE_C_COMPILER_LAUNCHER",
                               "CMAKE_CXX_COMPILER_LAUNCHER", "CMAKE_C_LINKER_LAUNCHER",
                               "CMAKE_CXX_LINKER_LAUNCHER")}
        for label, extra in (("a workstation", {}), ("a CI runner", {"CI": "true"})):
            tree = pathlib.Path(scratch) / label.replace(" ", "-")
            environment = {**base, **extra, "CY_JOB_SLOT_DIR": str(pathlib.Path(scratch) / "pool")}
            configured = subprocess.run([cmake, "-S", str(project), "-B", str(tree), "-G",
                                         "Unix Makefiles",
                                         f"-DCY_CCACHE_DIR={pathlib.Path(scratch) / 'ccache'}"],
                                        env=environment, capture_output=True, text=True,
                                        check=False)
            if configured.returncode != 0:
                failures.append(f"{label}: the probe project did not configure: "
                                f"{configured.stderr.strip()[-300:]}")
                continue
            built = subprocess.run([cmake, "--build", str(tree)], env=environment,
                                   capture_output=True, text=True, check=False)
            if built.returncode != 0:
                failures.append(f"{label}: the probe project did not BUILD through its launchers: "
                                f"{(built.stdout + built.stderr).strip()[-300:]}")
                continue
            recorded = dict(line.split("=", 1) for line in
                            (tree / "launchers.txt").read_text(encoding="utf-8").splitlines())
            compile_launcher, link_launcher = recorded["compile"], recorded["link"]
            if extra:
                if "job-slot" in compile_launcher + link_launcher or "ccache" in compile_launcher:
                    failures.append(f"{label}: launchers were installed on CI: {recorded}")
                continue
            if "job-slot" not in compile_launcher:
                failures.append(f"{label}: compiles do not go through the pool: {compile_launcher!r}")
            if shutil.which("ccache") and "prefix_command=" not in compile_launcher:
                failures.append(f"{label}: with ccache present the pool is not its prefix_command, "
                                f"so every cache hit would wait for a slot: {compile_launcher!r}")
            linker = pathlib.Path(link_launcher) if link_launcher else None
            wrapper = linker.read_text(encoding="utf-8") if linker and linker.is_file() else ""
            if "--link" not in wrapper or "--jobserver" in wrapper:
                failures.append(f"{label}: links do not go through the pool as links, without a "
                                f"jobserver: {link_launcher!r} = {wrapper!r}")
    return failures


def build_reap_keeps_the_trees_the_ledger_reuses(root: pathlib.Path) -> list[str]:
    """`build-reap --apply` removes an idle tree and keeps a marked one, a nested mark and the matrix.

    Between M11.c's fourth and fifth closes the reaper removed `build/m11c-final`, the ledger's warm
    tree, because between two runs it looked exactly like an abandoned one; the fifth close then
    built every tree from empty and took 7 h 28 m. The case APPLIES the recipe, in a scratch
    directory, because a dry run's listing is not evidence of what `--apply` deletes.
    """
    failures = []
    with tempfile.TemporaryDirectory(prefix="cy-reap-") as scratch:
        trees = pathlib.Path(scratch)
        layout = {"idle": None, "ledger": ".cy-keep", "nested": "dev/.cy-keep",
                  "ledger-matrix": None}
        for name, marker in layout.items():
            (trees / name / "dev").mkdir(parents=True)
            if marker:
                (trees / name / marker).write_text("kept by the test\n", encoding="utf-8")
        old = time.time() - 6 * 3600
        for path in sorted(trees.rglob("*"), reverse=True):
            os.utime(path, (old, old))
        reaped = subprocess.run(["just", "build-reap", "--in", str(trees), "--apply"], cwd=root,
                                capture_output=True, text=True, check=False)
        if reaped.returncode != 0:
            return [f"build-reap --in failed: {reaped.stderr.strip()[-300:]}"]
        if (trees / "idle").exists():
            failures.append("an idle, unmarked tree six hours old was not reaped — the test "
                            "cannot tell a kept tree from a reaper that removes nothing")
        for name in ("ledger", "nested", "ledger-matrix"):
            if not (trees / name).exists():
                failures.append(f"build-reap --apply removed {name!r}, which a ledger reuses:\n"
                                f"{reaped.stdout}")
    return failures


def matrix_criteria_declare_the_rows_they_build(root: pathlib.Path) -> list[str]:
    """A criterion that builds matrix rows declares them, and the matrix names it as their user.

    The scheduler cannot read a tree out of `matrix.py build <row>`, so a criterion that builds rows
    must declare `needs = ["build:ledger-matrix/<row>"]` for each — or two criteria configure one
    tree at once. And the matrix's `needed_by` is how a reader knows who else a row serves.
    """
    # Read from `root` every time rather than from whatever an earlier import left in sys.modules.
    sys.path.insert(0, str(root / "tools" / "roadmap"))
    for module in ("criteria", "matrix"):
        sys.modules.pop(module, None)
    try:
        import criteria as ledger  # noqa: PLC0415 — tools/roadmap is not a package
        import matrix  # noqa: PLC0415
    finally:
        sys.path.pop(0)
    failures = []
    users: dict[str, set[str]] = {}
    for path in sorted((root / "tools" / "roadmap" / "milestones").glob("*.toml")):
        for criterion in ledger.load(path.stem).criteria:
            rows = set()
            for found in re.finditer(r"matrix\.py (?:build|path) ([^\n|;&)]+)", criterion.run or ""):
                rows.update(word.strip('"') for word in found.group(1).split())
            # `matrix.py path "$p-default"` names its rows through a loop variable; the same
            # criterion's `matrix.py build` names them literally, and that is what is checked.
            rows = {row for row in rows if not row.startswith(("-", "$"))}
            if not rows:
                continue
            name = f"{path.stem}:{criterion.id}"
            declared = set(getattr(criterion, "needs", ()) or ())
            for row in sorted(rows):
                users.setdefault(row, set()).add(name)
                if row not in matrix.BY_ID:
                    failures.append(f"{name} builds matrix row {row!r}, which the matrix does not declare")
                elif f"build:ledger-matrix/{row}" not in declared:
                    failures.append(f"{name} builds {row!r} without declaring build:ledger-matrix/{row}")
    for row, names in sorted(users.items()):
        if row in matrix.BY_ID:
            missing = names - set(matrix.BY_ID[row].needed_by)
            if missing:
                failures.append(f"matrix row {row!r} does not name {sorted(missing)} in needed_by")
    return failures


def an_authoring_session_names_one_engine_for_one_project(root: pathlib.Path) -> list[str]:
    """`run-engine` and `run-editor-live` must agree on the project, the world and the sockets.

    The editor and the engine find each other by socket path and by the world's project-relative
    name, whose stable identities cross the live protocol. Before these recipes a person typed both
    halves by hand from the README, and a typo in either produced an editor with no viewport and no
    error. `_engine-session` is the one place both recipes resolve them, so it is what this holds:
    a relative project is the caller's, the default world is the first by name, the sockets are a
    function of the project and differ between projects, and what is not consumed is passed on.
    """
    failures = []
    environment = dict(os.environ)
    environment.pop("CY_BUILD_DIR", None)

    def session(caller: pathlib.Path, *arguments: str) -> subprocess.CompletedProcess[str]:
        return subprocess.run(
            ["just", "_engine-session", *arguments],
            cwd=root,
            env={**environment, "CY_CALLER_DIR": str(caller)},
            capture_output=True,
            text=True,
            check=False,
        )

    with tempfile.TemporaryDirectory(prefix="cy-session-") as scratch:
        caller = pathlib.Path(scratch).resolve()
        for name in ("One", "Two"):
            (caller / name / "worlds").mkdir(parents=True)
            (caller / name / "project.json").write_text("{}\n", encoding="utf-8")
            for world in ("b.cyworld", "a.cyworld"):
                (caller / name / "worlds" / world).write_text("cyworld 1\n", encoding="utf-8")

        one = session(caller, "--project", "One", "--width", "960")
        fields = one.stdout.rstrip("\n").split("\t")
        if one.returncode != 0 or len(fields) != 5:
            return [f"a valid session was refused or malformed: {one.stdout!r} {one.stderr!r}"]
        project, world, viewport, control, rest = fields
        if project != str(caller / "One"):
            failures.append(f"a relative project resolved to {project!r}, not the caller's")
        if world != "worlds/a.cyworld":
            failures.append(f"the default world is {world!r}, not the first by name")
        if viewport == control or not viewport.endswith(".sock") or not control.endswith(".sock"):
            failures.append(f"the sockets are not two distinct paths: {viewport!r}, {control!r}")
        if rest != "--width 960":
            failures.append(f"unconsumed arguments came back as {rest!r}")

        again = session(caller, "--project", str(caller / "One"), "--world", "worlds/b.cyworld")
        if again.stdout.split("\t")[2:4] != [viewport, control]:
            failures.append("the same project named two ways derived different sockets")
        if again.stdout.split("\t")[1] != "worlds/b.cyworld":
            failures.append("--world was not honoured")

        two = session(caller, "--project", "Two")
        if two.stdout.split("\t")[2] == viewport:
            failures.append("two projects share one socket, so their engines would collide")

        for arguments, reason in (
            ((), "no --project"),
            (("--project",), "--project with no value"),
            (("--project", "."), "a directory with no project.json"),
            (("--project", "One", "--world", "worlds/missing.cyworld"), "a missing world"),
        ):
            if session(caller, *arguments).returncode == 0:
                failures.append(f"{reason} was accepted")
    return failures


REFUSAL = re.compile(r"\bjust\s+_not-implemented\s+(\S+)\s+(.+?)\s*$")
RUNG_NAME = re.compile(r"\bM(\d+(?:\.[a-e](?:\.5)?|\.5)?)\b", re.IGNORECASE)


def a_refusing_recipe_names_an_open_rung(root: pathlib.Path) -> list[str]:
    """A recipe that refuses through `_not-implemented` names a rung that exists and is still open.

    `_not-implemented` prints "not implemented (task <task>)", and that sentence is the only thing a
    developer who ran the recipe is told about when it will work. A task that is not a rung tells
    them to wait for nothing, and a rung whose gate is already green tells them to wait for the
    past. Both shapes were live: the four release recipes named "M12 — build-and-packaging" when
    the ladder ended at M11.e, `build-shaders` named M3 eight rungs after M3 closed, and
    `maintenance-clean` named task "2.1.5" — M0's task list, no rung at all — until M11.d's full
    ledger went red on it (`m11d:developer-workflow-recipes`). That criterion runs once per
    milestone close; this case runs on every pull request, so the next stale refusal is caught by
    the change that writes it rather than by a ledger a rung later.
    """
    roadmap = root / "tools" / "roadmap"
    if str(roadmap) not in sys.path:
        sys.path.insert(0, str(roadmap))
    import plan  # noqa: E402  (tools/roadmap is not a package)
    import record  # noqa: E402

    gates = tomllib.loads((roadmap / "gates.toml").read_text(encoding="utf-8"))["gate"]
    closed = {gate["milestone"] for gate in gates
              if gate.get("class") == "milestone" and gate.get("state") == "green"}
    ladder = set(record.MILESTONES)

    failures = []
    for just_file in [root / "justfile", *sorted((root / "just").glob("*.just"))]:
        lines = just_file.read_text(encoding="utf-8").splitlines()
        for number, line in enumerate(lines, 1):
            refusal = None if line.lstrip().startswith("#") else REFUSAL.search(line)
            if refusal is None:
                continue
            where = f"{just_file.name}:{number}: `{refusal.group(1)}` refuses naming task " \
                    f"{refusal.group(2)!r}"
            rungs = [plan.milestone_id(f"M{name}") for name in RUNG_NAME.findall(refusal.group(2))]
            if not any(rung in ladder for rung in rungs):
                failures.append(f"{where}, which is no rung on the ladder")
            elif all(rung in closed for rung in rungs if rung in ladder):
                failures.append(f"{where}, whose gate is already green")
    return failures


def _scratch_repository(root: pathlib.Path, directory: pathlib.Path) -> dict[str, str]:
    """A one-commit git repository carrying this repository's recipes, and the environment to run them."""
    shutil.copy2(root / "justfile", directory / "justfile")
    shutil.copytree(root / "just", directory / "just")
    (directory / "source.cpp").write_text("int main() { return 0; }\n", encoding="utf-8")
    environment = {key: value for key, value in os.environ.items() if not key.startswith("CY_")}
    environment.update({
        "CY_PROFILE": "dev",
        "GIT_AUTHOR_NAME": "t", "GIT_AUTHOR_EMAIL": "t@example.invalid",
        "GIT_COMMITTER_NAME": "t", "GIT_COMMITTER_EMAIL": "t@example.invalid",
    })
    for command in (["git", "init", "-q"], ["git", "add", "-A"], ["git", "commit", "-qm", "one"]):
        subprocess.run(command, cwd=directory, env=environment, check=True, capture_output=True)
    return environment


def _packed_tree(directory: pathlib.Path, environment: dict[str, str]) -> subprocess.CompletedProcess:
    """Configure a stand-in tree with one output, pack it, and remove it, as a fresh job sees it."""
    tree = directory / "build" / "dev"
    tree.mkdir(parents=True)
    (tree / "CMakeCache.txt").write_text("CMAKE_GENERATOR:INTERNAL=Ninja\n", encoding="utf-8")
    (tree / "source.o").write_bytes(b"object")
    packed = subprocess.run(["just", "ci-build-tree-pack"], cwd=directory, env=environment,
                            capture_output=True, text=True)
    shutil.rmtree(tree)
    # The next job's checkout: every source is newer than every output in the tree.
    later = time.time() + 60
    os.utime(directory / "source.cpp", (later, later))
    return packed


def a_build_tree_is_trusted_only_at_its_own_commit(root: pathlib.Path) -> list[str]:
    """The test legs reuse the build job's tree, and only at the commit it was built from.

    THE DEFECT: the `test` legs restored the build job's tree from the actions cache and rebuilt
    every engine target anyway, because a fresh checkout dates each source after each object, and
    Ninja compares dates. The cure dates the tracked sources back, which is correct for exactly one
    tree: one built from these bytes. So `ci-build-tree-unpack` must make Ninja see the tree as
    current at its own commit, and refuse it — leaving every date alone — at any other commit or
    over modified sources, where the same backdating would hide a real change from the build.
    """
    if shutil.which("zstd") is None:
        return ["zstd is not on PATH, so the build-tree recipes cannot be exercised on this host"]
    failures = []
    unpack = ["just", "ci-build-tree-unpack"]

    with tempfile.TemporaryDirectory() as scratch:
        directory = pathlib.Path(scratch)
        environment = _scratch_repository(root, directory)
        packed = _packed_tree(directory, environment)
        if packed.returncode != 0:
            return [f"ci-build-tree-pack failed on a clean commit: {packed.stderr.strip()}"]
        result = subprocess.run(unpack, cwd=directory, env=environment, capture_output=True,
                                text=True)
        output = directory / "build" / "dev" / "source.o"
        if result.returncode != 0:
            failures.append(f"the tree was refused at its own commit: {result.stderr.strip()}")
        elif not output.exists():
            failures.append("ci-build-tree-unpack succeeded and restored no tree")
        elif (directory / "source.cpp").stat().st_mtime >= output.stat().st_mtime:
            failures.append("after unpacking, a tracked source is still newer than the tree's "
                            "outputs, so Ninja rebuilds everything the build job built")
        if (directory / "build-tree.tar.zst").exists():
            failures.append("the archive was left beside the tree after unpacking")

    with tempfile.TemporaryDirectory() as scratch:
        directory = pathlib.Path(scratch)
        environment = _scratch_repository(root, directory)
        _packed_tree(directory, environment)
        (directory / "source.cpp").write_text("int main() { return 1; }\n", encoding="utf-8")
        subprocess.run(["git", "commit", "-qam", "two"], cwd=directory, env=environment,
                       check=True, capture_output=True)
        before = (directory / "source.cpp").stat().st_mtime
        result = subprocess.run(unpack, cwd=directory, env=environment, capture_output=True,
                                text=True)
        if result.returncode == 0:
            failures.append("a tree built at another commit was accepted")
        elif "was built from" not in result.stderr:
            failures.append(f"a tree from another commit was refused without saying why: "
                            f"{result.stderr.strip()}")
        if (directory / "build" / "dev").exists():
            failures.append("a tree from another commit was left in place after the refusal")
        if (directory / "source.cpp").stat().st_mtime != before:
            failures.append("sources were backdated under a tree built from other sources")

    with tempfile.TemporaryDirectory() as scratch:
        directory = pathlib.Path(scratch)
        environment = _scratch_repository(root, directory)
        _packed_tree(directory, environment)
        (directory / "source.cpp").write_text("int main() { return 2; }\n", encoding="utf-8")
        before = (directory / "source.cpp").stat().st_mtime
        result = subprocess.run(unpack, cwd=directory, env=environment, capture_output=True,
                                text=True)
        if result.returncode == 0 or "tracked files differ" not in result.stderr:
            failures.append("a tree was unpacked over a modified tracked source")
        if (directory / "source.cpp").stat().st_mtime != before:
            failures.append("a modified source was backdated, hiding the change from the build")

        # And the packing side: a tree built from modified sources corresponds to no commit.
        tree = directory / "build" / "dev"
        tree.mkdir(parents=True, exist_ok=True)
        (tree / "CMakeCache.txt").write_text("", encoding="utf-8")
        result = subprocess.run(["just", "ci-build-tree-pack"], cwd=directory, env=environment,
                                capture_output=True, text=True)
        if result.returncode == 0 or "tracked files differ" not in result.stderr:
            failures.append("a tree built from modified sources was packed as if from a commit")
    return failures


def a_build_tree_that_arrived_short_is_fetched_again_not_unpacked(root: pathlib.Path) -> list[str]:
    """A download that ended short is reported for a second download, and never unpacked.

    THE DEFECT: three nightly runs of one commit lost ten jobs between them to "build-tree.tar.zst :
    Read error (39) : premature end" — `actions/download-artifact` stopped partway through the
    six-gigabyte archive and passed. `ci-build-tree-pack` now writes `<archive>.digest`;
    `ci-build-tree-verify` must say `intact=false` for a short or altered archive (so the workflow
    downloads it again) and `intact=true` for the packed one, and `ci-build-tree-unpack` must refuse
    the short one, leaving no tree behind, and remove the digest with the archive when it unpacks.
    """
    if shutil.which("zstd") is None:
        return ["zstd is not on PATH, so the build-tree recipes cannot be exercised on this host"]
    failures: list[str] = []
    archive_name = "build-tree.tar.zst"

    def verdict(directory: pathlib.Path, environment: dict[str, str]) -> str:
        outputs = directory / "outputs"
        outputs.write_text("", encoding="utf-8")
        result = subprocess.run(["just", "ci-build-tree-verify"], cwd=directory,
                                env={**environment, "GITHUB_OUTPUT": str(outputs)},
                                capture_output=True, text=True)
        if result.returncode != 0:
            return f"failed: {result.stderr.strip()}"
        return outputs.read_text(encoding="utf-8").strip()

    with tempfile.TemporaryDirectory() as scratch:
        directory = pathlib.Path(scratch)
        environment = _scratch_repository(root, directory)
        packed = _packed_tree(directory, environment)
        if packed.returncode != 0:
            return [f"ci-build-tree-pack failed on a clean commit: {packed.stderr.strip()}"]
        archive = directory / archive_name
        if not (directory / f"{archive_name}.digest").exists():
            return ["ci-build-tree-pack wrote no digest beside the archive"]
        if verdict(directory, environment) != "intact=true":
            failures.append(f"the packed archive was not verified intact: "
                            f"{verdict(directory, environment)}")
        whole = archive.read_bytes()

        archive.write_bytes(whole[: len(whole) // 2])
        if verdict(directory, environment) != "intact=false":
            failures.append("an archive cut to half its size was not reported for a second "
                            f"download: {verdict(directory, environment)}")
        flipped = bytearray(whole)
        flipped[len(flipped) // 2] ^= 0xFF
        archive.write_bytes(bytes(flipped))
        if verdict(directory, environment) != "intact=false":
            failures.append("an archive of the packed size with one byte changed was verified "
                            "intact")

        archive.write_bytes(whole[: len(whole) // 2])
        result = subprocess.run(["just", "ci-build-tree-unpack"], cwd=directory, env=environment,
                                capture_output=True, text=True)
        if result.returncode == 0:
            failures.append("a short archive was unpacked")
        elif "not the archive the build job packed" not in result.stderr:
            failures.append(f"a short archive was refused without saying why: "
                            f"{result.stderr.strip()}")
        if (directory / "build" / "dev").exists():
            failures.append("a short archive left a partial tree behind")

        archive.write_bytes(whole)
        result = subprocess.run(["just", "ci-build-tree-unpack"], cwd=directory, env=environment,
                                capture_output=True, text=True)
        if result.returncode != 0:
            failures.append(f"the archive as downloaded again was refused: {result.stderr.strip()}")
        if (directory / f"{archive_name}.digest").exists():
            failures.append("the digest was left beside the tree after unpacking")
    return failures


def a_build_tree_with_a_link_before_its_target_unpacks_on_windows(root: pathlib.Path) -> list[str]:
    """`ci-build-tree-unpack` extracts symlinks MSYS cannot copy yet.

    The first CI run of the hand-off failed on windows-x86_64 at
    `_deps/zstd-src/tests/cli-tests/bin/unzstd: Cannot create symlink to 'zstd'`. Git Bash's tar
    emulates a symlink by copying its target, and the archive held the link before the target.
    Only a Windows host can reproduce that, so this checks the setting that avoids it: tar runs with
    MSYS's `winsymlinks:lnk`, which writes a shortcut that does not need the target.
    """
    bodies = dict(_recipe_bodies((root / "just" / "ci.just").read_text(encoding="utf-8")))
    commands = [line for line in bodies.get("ci-build-tree-unpack", [])
                if not line.lstrip().startswith("#")]
    extraction = [line for line in commands if re.search(r"\btar -x", line)]
    if not extraction:
        return ["ci.just: `ci-build-tree-unpack` extracts nothing with tar"]
    if not all("winsymlinks:lnk" in line for line in extraction):
        return ["ci.just: `ci-build-tree-unpack` runs tar without MSYS=winsymlinks:lnk, so Git Bash "
                "fails on a symlink archived before its target"]
    return []


SHIP_STILLS = ("m11d-ship-sdl3.png", "m11d-ship-native.png")


def run_ship_leaves_the_committed_stills_alone(root: pathlib.Path) -> list[str]:
    """`just run-ship` recompresses the stills IT wrote, and never one it did not.

    Found by M11.d's close: the recipe recompressed whichever of the two committed pictures under
    docs/design/images existed, so every run — `m11d:ship-sample-on-desktop`, which never asks for
    a shot there, included — rewrote both tracked files. The tree was dirty after the criterion's
    own unmutated run, and the prover could never record it. `_ship-stills` is the recipe's tail;
    this drives it over copies in a scratch directory so the case cannot dirty the tree either.
    """
    failures: list[str] = []
    body = next((lines for name, lines in _recipe_bodies((root / "just" / "run.just").read_text())
                 if name == "run-ship"), None)
    if body is None:
        return ["just/run.just has no run-ship recipe"]
    text = "\n".join(line for line in body if line[:1].isspace())
    if "just _ship-stills" not in text or "collect_ship.py" in text:
        failures.append("run-ship recompresses stills itself rather than through `_ship-stills`, "
                        "which only touches the ones this run wrote")

    images = root / "docs" / "design" / "images"
    with tempfile.TemporaryDirectory() as scratch:
        directory = pathlib.Path(scratch)
        since = directory / "started"
        since.touch()
        started = since.stat().st_mtime
        for index, name in enumerate(SHIP_STILLS):
            shutil.copyfile(images / name, directory / name)
            # The first was there before the run started; the second, the run wrote.
            moment = started - 60 if index == 0 else started + 60
            os.utime(directory / name, (moment, moment))
        before = {name: (directory / name).read_bytes() for name in SHIP_STILLS}

        result = subprocess.run(["just", "_ship-stills", str(since), str(directory)], cwd=root,
                                capture_output=True, text=True, check=False)
        if result.returncode != 0:
            return failures + [f"`just _ship-stills` exited {result.returncode}: "
                               f"{(result.stderr or result.stdout).strip()[-300:]}"]
        if (directory / SHIP_STILLS[0]).read_bytes() != before[SHIP_STILLS[0]]:
            failures.append(f"{SHIP_STILLS[0]} predates the run and was rewritten anyway")
        if (directory / SHIP_STILLS[1]).read_bytes() == before[SHIP_STILLS[1]]:
            failures.append(f"{SHIP_STILLS[1]} was written by the run and was not recompressed")
    return failures


def the_jobs_benchmark_builds_only_its_runner(root: pathlib.Path) -> list[str]:
    """`just test-bench-jobs` builds its runner and what it links, not the engine.

    m1:job-throughput runs it in a tree of its own, cold on every nightly, and the recipe built the
    whole engine there: the criterion reached its hour on CI as the engine grew, and failed with
    "no result within 3600 s" before the benchmark ran. A fake `cmake` records what is asked of it.
    """
    failures = []
    with tempfile.TemporaryDirectory(prefix="cy-bench-target-") as scratch:
        directory = pathlib.Path(scratch)
        log = directory / "cmake.log"
        shim = directory / "bin"
        shim.mkdir()
        fake = shim / "cmake"
        fake.write_text(f'#!/bin/sh\necho "$*" >> "{log}"\n', encoding="utf-8")
        fake.chmod(0o755)
        environment = {key: value for key, value in os.environ.items()
                       if key not in ("CY_BUILD_DIR", "CY_JOBS")}
        environment["PATH"] = f"{shim}{os.pathsep}{environment.get('PATH', '')}"
        environment["CY_BUILD_DIR"] = str(directory / "tree")
        subprocess.run(["just", "test-bench-jobs", "--profile", "profile"], cwd=root,
                       env=environment, capture_output=True, text=True, check=False)
        calls = log.read_text(encoding="utf-8").splitlines() if log.exists() else []
        builds = [call for call in calls if call.startswith("--build")]
        if not builds:
            return [f"test-bench-jobs asked cmake for no build; it ran: {calls}"]
        for call in builds:
            if "--target cy_bench_jobs_throughput" not in call:
                failures.append(f"test-bench-jobs built more than its runner: cmake {call}")
    return failures


def load_ship_games(root: pathlib.Path):
    """tools/ship/test_ship_games.py as a module, for what it decides without a packaged game."""
    import importlib.util

    path = root / "tools" / "ship" / "test_ship_games.py"
    spec = importlib.util.spec_from_file_location("cy_ship_games_under_test", path)
    ship_games = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = ship_games  # its dataclasses look their module up by name
    spec.loader.exec_module(ship_games)
    return ship_games


def a_library_is_found_under_its_mac_symbol(root: pathlib.Path) -> list[str]:
    """smoke.ship_games finds a packaged game's libraries in ELF's symbols and in Mach-O's.

    A Mac puts an underscore before C's names, which the search did not allow for: every library
    written in C went unseen there, and the suite failed with "the binary's symbols name no
    library".
    """
    libraries_in = load_ship_games(root).libraries_in
    cases = {
        "an ELF binary's": ("0000 T SDL_Init\n0000 t JPH::BodyManager::BodyManager()\n",
                            ["jolt", "sdl3"]),
        "a Mach-O binary's": ("0000 T _SDL_Init\n0000 t JPH::BodyManager::BodyManager()\n",
                              ["jolt", "sdl3"]),
        "a game's own": ("0000 T my_SDL_Init\n0000 T game::play()\n", []),
    }
    return [f"{what} symbols name {found}, and not {wanted}"
            for what, (symbols, wanted) in cases.items()
            if (found := libraries_in(symbols)) != wanted]


def a_traced_packaged_run_checks_no_leaks(root: pathlib.Path) -> list[str]:
    """smoke.ship_games runs a packaged game under strace with LeakSanitizer off, and only then.

    The nightly's AddressSanitizer pass failed smoke.ship_games on its first act: the packaged RTS
    ran its whole script and exited 1 with "LeakSanitizer has encountered a fatal error ... does
    not work under ptrace (strace, gdb, etc)". LeakSanitizer attaches to the process's threads with
    ptrace at exit, and strace already holds them. Where strace and an AddressSanitizer compiler
    exist, the probe below reproduces that exit and shows the traced environment avoiding it.
    """
    ship_games = load_ship_games(root)

    failures = []
    user = pathlib.Path("/nonexistent-user")
    try:
        traced = ship_games.clean_environment(user, traced=True)
    except TypeError:
        return ["tools/ship/test_ship_games.py has one environment for a traced run and an "
                "untraced one, so LeakSanitizer fails every traced run of a sanitized tree"]
    untraced = ship_games.clean_environment(user)
    if "detect_leaks=0" not in traced.get("ASAN_OPTIONS", ""):
        failures.append("a traced packaged run's environment leaves LeakSanitizer on, and it cannot "
                        "attach to a process strace holds")
    if "detect_leaks=0" in untraced.get("ASAN_OPTIONS", ""):
        failures.append("an untraced packaged run's environment turns LeakSanitizer off, so a "
                        "sanitized tree's packaged games are never leak-checked")

    strace = shutil.which("strace") if sys.platform.startswith("linux") else None
    compiler = shutil.which("gcc") or shutil.which("clang")
    if strace is None or compiler is None:
        return failures
    with tempfile.TemporaryDirectory(prefix="cy-traced-lsan-") as scratch:
        probe = pathlib.Path(scratch) / "probe"
        source = pathlib.Path(scratch) / "probe.c"
        source.write_text("int main(void) { return 0; }\n", encoding="utf-8")
        built = subprocess.run([compiler, "-fsanitize=address", str(source), "-o", str(probe)],
                               capture_output=True, text=True, check=False)
        if built.returncode != 0:
            return failures  # no AddressSanitizer runtime on this machine
        command = [strace, "-f", "-qq", "-e", "trace=openat", "-o", os.devnull, str(probe)]
        bare = subprocess.run(command, env={"PATH": untraced["PATH"]}, capture_output=True,
                              text=True, check=False)
        if bare.returncode == 0:
            return failures  # this machine's LeakSanitizer is off by default; nothing to show
        if "LeakSanitizer has encountered a fatal error" not in bare.stderr:
            failures.append(f"the probe under strace failed for another reason: {bare.stderr[-300:]}")
        fixed = subprocess.run(command, env=traced, capture_output=True, text=True, check=False)
        if fixed.returncode != 0:
            failures.append("a sanitized probe under strace still fails in the traced environment: "
                            f"{fixed.stderr[-300:]}")
    return failures


def swift_install_reads_the_keys_swift_org_serves_compressed(root: pathlib.Path) -> list[str]:
    """`just ci-swift-install` saves swift.org's signing keys decoded, so gpg can import them.

    swift.org answers keys/all-keys.asc with `Content-Encoding: gzip`. The recipe's download saved
    those compressed bytes, gpg imported nothing ("no valid OpenPGP data found") and every
    linux-arm64 leg failed before building (run 50288015448). The recipe's own curl line is run
    against a local server that answers the same way.
    """
    import gzip
    import http.server
    import threading

    recipe_text = (root / "just" / "ci.just").read_text(encoding="utf-8")
    lines = [line.strip() for line in recipe_text.splitlines()
             if "curl" in line and "keys.asc" in line and not line.lstrip().startswith("#")]
    if len(lines) != 1:
        return [f"just/ci.just has {len(lines)} curl lines fetching keys.asc, expected one"]
    armored = b"-----BEGIN PGP PUBLIC KEY BLOCK-----\n\nmQINBF0\n-----END PGP PUBLIC KEY BLOCK-----\n"
    body = gzip.compress(armored)

    class Compressed(http.server.BaseHTTPRequestHandler):
        def do_GET(self):  # noqa: N802 - the http.server hook name
            self.send_response(200)
            self.send_header("Content-Type", "text/plain; charset=UTF-8")
            self.send_header("Content-Encoding", "gzip")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def log_message(self, *_arguments):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Compressed)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    try:
        with tempfile.TemporaryDirectory(prefix="cy-swift-keys-") as scratch:
            url = f"http://127.0.0.1:{server.server_address[1]}/keys/all-keys.asc"
            command = re.sub(r"https://\S+all-keys\.asc", url, lines[0])
            command = command.replace("${work}", pathlib.Path(scratch).as_posix())
            result = subprocess.run([_bash(), "-c", command], capture_output=True, text=True,
                                    timeout=60, check=False)
            saved = pathlib.Path(scratch, "keys.asc")
            data = saved.read_bytes() if saved.exists() else b""
    finally:
        server.shutdown()
        server.server_close()
    if result.returncode != 0:
        return [f"the recipe's key download failed: {result.stderr.strip()}"]
    if data != armored:
        return [f"the recipe saved {data[:16]!r}..., not the armored keys: a gzip-encoded answer "
                "must be decoded (curl --compressed)"]
    return []


def the_windows_sdk_module_maps_are_installed_only_when_their_hashes_match(
        root: pathlib.Path) -> list[str]:
    """`just ci-swift-windows-sdk` replaces Swift 6.0.3's C runtime maps only with the pinned ones.

    On windows-2022 (Windows SDK 10.0.26100) Swift 6.0.3's own ucrt map makes importing the C
    runtime cycle through clang's intrinsics (run 50392159306), so the runner installs swiftlang/swift
    4596a04f6a's ucrt and vcruntime maps. The case holds the installer to its contract: the maps
    named by the pinned commit and hashes are written, one source with other content refuses the
    whole install and leaves the SDK as it was, and a directory that is not a Swift SDK is refused.
    """
    import hashlib
    import importlib.util

    path = root / "tools" / "ci" / "swift_windows_sdk.py"
    spec = importlib.util.spec_from_file_location("cy_swift_windows_sdk_under_test", path)
    installer = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(installer)
    failures = []
    if installer.REVISION not in installer.BASE:
        failures.append(f"the download location {installer.BASE} does not name the pinned revision")
    if set(installer.PINNED) != {"ucrt.modulemap", "vcruntime.modulemap"}:
        failures.append(f"the installer pins {sorted(installer.PINNED)}; the ucrt and vcruntime "
                        "maps are only coherent as a pair")
    contents = {"ucrt.modulemap": b"module _malloc [system] {\n  header \"malloc.h\"\n}\n",
                "vcruntime.modulemap": b"module vcruntime [system] {\n  header \"limits.h\"\n}\n"}
    pinned = {name: hashlib.sha256(data).hexdigest() for name, data in contents.items()}
    with tempfile.TemporaryDirectory(prefix="cy-swift-sdk-") as scratch:
        directory = pathlib.Path(scratch)
        share = directory / "sdk" / "usr" / "share"
        share.mkdir(parents=True)
        good, bad = directory / "good", directory / "bad"
        good.mkdir()
        bad.mkdir()
        for name, data in contents.items():
            (share / name).write_bytes(b"the toolchain's own map\n")
            (good / name).write_bytes(data)
            (bad / name).write_bytes(data)
        (bad / "vcruntime.modulemap").write_bytes(contents["vcruntime.modulemap"] + b"// tampered\n")

        problem = installer.install(directory / "sdk", bad.as_uri() + "/", pinned)
        if problem is None or "SHA-256" not in problem:
            failures.append(f"a source with other content was accepted ({problem!r})")
        if any((share / name).read_bytes() != b"the toolchain's own map\n" for name in contents):
            failures.append("a refused install still overwrote one of the SDK's maps")
        problem = installer.install(directory / "sdk", good.as_uri() + "/", pinned)
        if problem is not None or any((share / name).read_bytes() != data
                                      for name, data in contents.items()):
            failures.append(f"the pinned maps were not installed ({problem!r})")
        problem = installer.install(directory, good.as_uri() + "/", pinned)
        if problem is None:
            failures.append("a directory without usr/share/ucrt.modulemap was taken for an SDK")
    return failures


def a_busy_module_map_server_is_asked_again(root: pathlib.Path) -> list[str]:
    """One 503 from the host of the Windows SDK's module maps does not end the run.

    `build windows-x86_64` of run 51835008879 failed on "HTTP Error 503: Backend.max_conn reached",
    asked for once. A busy server is asked again, a bounded number of times; a 404 is an answer. Two
    runs then failed on five 503s in a row, so a mirror is asked each time the host is busy.
    """
    import contextlib
    import http.server
    import importlib.util
    import io
    import threading
    import urllib.error

    path = root / "tools" / "ci" / "swift_windows_sdk.py"
    spec = importlib.util.spec_from_file_location("cy_swift_windows_sdk_busy", path)
    installer = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(installer)
    answers: list[int] = []
    asked: list[str] = []

    class Server(http.server.BaseHTTPRequestHandler):
        def do_GET(self) -> None:  # noqa: N802 - the name http.server calls
            asked.append(self.path)
            self.send_response(answers.pop(0) if answers else 200)
            self.end_headers()
            self.wfile.write(b"map")

        def log_message(self, *_: object) -> None:
            pass

    failures = []
    with http.server.HTTPServer(("127.0.0.1", 0), Server) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        for given, requests, fetched in (([503, 429], 3, True), ([503] * 9, 3, False),
                                         ([404], 1, False)):
            answers[:], asked[:] = given, []
            with contextlib.redirect_stderr(io.StringIO()):
                try:
                    got = installer.fetch(f"http://127.0.0.1:{server.server_port}/map",
                                          (0.0, 0.0)) == b"map"
                except urllib.error.HTTPError:
                    got = False
            if (len(asked), got) != (requests, fetched):
                failures.append(f"a server answering {given} was asked {len(asked)} time(s), "
                                f"fetched={got}; expected {requests}, fetched={fetched}")
        home = f"http://127.0.0.1:{server.server_port}/"
        for given, places in (([503], ["/map", "/mirror"]), ([503, 404], ["/map", "/mirror", "/map"]),
                              ([], ["/map"])):
            answers[:], asked[:] = given, []
            with contextlib.redirect_stderr(io.StringIO()):
                installer.fetch(home + "map", (0.0,), home + "mirror")
            if asked != places:
                failures.append(f"with a mirror, answers {given} asked {asked}; expected {places}")
        server.shutdown()
    if installer.REVISION not in installer.MIRROR:
        failures.append(f"the mirror {installer.MIRROR} does not name the pinned revision")
    if not 0 < len(installer.WAITS) <= 6:
        failures.append(f"{len(installer.WAITS)} further attempts are not a bounded retry")
    return failures


def apt_update_sets_aside_only_third_party_sources(root: pathlib.Path) -> list[str]:
    """`just ci-apt-update` drops the image's third-party apt sources and never an Ubuntu archive.

    Run 49593903674 failed every Linux job in `apt-get update`: the hosted image lists
    packages.microsoft.com, which answered 403. The fixture is that image's layout — the archives
    behind a `mirror+file:` list, the Microsoft source as a one-line `.list` — plus the shapes a
    careless selection would get wrong: the ports archive the cross job adds, a deb822 third-party
    source, a commented-out line, and a file naming both kinds of host.
    """
    import importlib.util

    path = root / "tools" / "ci" / "apt_sources.py"
    if not path.exists():
        return ["tools/ci/apt_sources.py is missing, so nothing chooses the sources ci-apt-update "
                "sets aside"]
    spec = importlib.util.spec_from_file_location("cy_apt_sources_under_test", path)
    apt_sources = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(apt_sources)

    fixture = {
        "ubuntu.sources": "Types: deb\nURIs: mirror+file:/etc/apt/apt-mirrors.txt\n"
                          "Suites: noble noble-updates\nComponents: main universe\n",
        "arm64.sources": "Types: deb\nURIs: http://ports.ubuntu.com/ubuntu-ports\n"
                         "Suites: noble\nArchitectures: arm64\n",
        "microsoft-prod.list": "deb [arch=amd64,arm64,armhf signed-by=/usr/share/keyrings/"
                               "microsoft-prod.gpg] https://packages.microsoft.com/ubuntu/24.04/"
                               "prod noble main\n",
        "azure-cli.sources": "Types: deb\nURIs: https://packages.microsoft.com/repos/azure-cli/\n"
                             "Suites: noble\n",
        "mixed.list": "deb http://azure.archive.ubuntu.com/ubuntu noble main\n"
                      "deb https://example.org/apt noble main\n",
        "commented.list": "# deb https://example.org/apt noble main\n",
        "notes.txt": "deb https://example.org/apt noble main\n",
    }
    with tempfile.TemporaryDirectory(prefix="cy-apt-sources-") as scratch:
        directory = pathlib.Path(scratch)
        for name, text in fixture.items():
            (directory / name).write_text(text, encoding="utf-8")
        chosen = sorted(path.name for path in apt_sources.third_party_files(directory))

    expected = ["azure-cli.sources", "microsoft-prod.list"]
    if chosen != expected:
        return [f"ci-apt-update would set aside {chosen}, expected {expected}: only files naming "
                "third-party hosts alone may go, and an Ubuntu archive never"]
    return []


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

    cases = {
        "a sanitized build tree is never the ordinary build tree": (
            sanitized_tree_is_never_the_build_tree
        ),
        "a sanitized build tree's path survives -Wl,": sanitized_tree_survives_wl,
        "a recipe that parses flags binds them to $@": a_recipe_that_parses_flags_binds_them,
        "a recipe never accepts a flag it then ignores": (
            a_recipe_never_accepts_a_flag_it_then_ignores
        ),
        "a test never writes into the caller's directory": (
            a_test_never_writes_into_the_callers_directory
        ),
        "a recipe that disables an option disables what requires it": (
            a_recipe_that_disables_a_feature_disables_what_needs_it
        ),
        "macOS CI recipes use system Bash syntax": macos_ci_recipes_use_system_bash_syntax,
        "Windows target resolution uses native Python": (
            windows_target_resolution_uses_native_python
        ),
        "Swift package tests cannot be silently omitted": (
            swift_package_tests_cannot_be_silently_omitted
        ),
        "Swift module builds hold one SwiftPM lock": swift_module_builds_hold_one_swiftpm_lock,
        "a Swift toolchain crash is retried, a compile error is not": (
            a_swift_toolchain_crash_is_retried_and_a_compile_error_is_not
        ),
        "Swift builds name the native build system": swift_builds_name_the_native_build_system,
        "SwiftPM state from another toolchain is discarded": (
            swiftpm_state_from_another_toolchain_is_discarded
        ),
        "a Swift toolchain other than the pin fails configure in CI": (
            a_swift_toolchain_other_than_the_pin_fails_configure_in_ci
        ),
        "Windows runs the Swift package and builds no game module": (
            windows_runs_the_swift_package_and_builds_no_game_module
        ),
        "ci-swift-install reads the keys swift.org serves compressed": (
            swift_install_reads_the_keys_swift_org_serves_compressed
        ),
        "the Windows SDK module maps are installed only when their hashes match": (
            the_windows_sdk_module_maps_are_installed_only_when_their_hashes_match
        ),
        "a busy module map server is asked again": a_busy_module_map_server_is_asked_again,
        "the editor is built into the build tree the override names": (
            editor_target_dir_honours_the_override
        ),
        "the authoring driver finds the editor the recipe built": (
            the_authoring_driver_finds_the_editor_the_recipe_built
        ),
        "a build leaves two cores free by default": a_build_leaves_two_cores_free_by_default,
        "no recipe asks for every core": no_recipe_asks_for_every_core,
        "overlapping builds share one machine-wide pool": overlapping_builds_share_one_pool,
        "two builds on one tree take turns, and both finish": two_builds_on_one_tree_take_turns,
        "a link gets no jobserver and a fixed LTO parallelism": (
            a_link_gets_no_jobserver_and_a_fixed_lto_parallelism
        ),
        "an LTO link inside a saturated pool completes": an_lto_link_in_a_saturated_pool_completes,
        "LTO links and compiles together never exceed the pool": (
            lto_links_and_compiles_together_never_exceed_the_pool
        ),
        "the pool reaches every compile and link, and nothing on CI": (
            the_pool_reaches_every_compile_and_link
        ),
        "build-reap keeps the trees the ledger reuses": (
            build_reap_keeps_the_trees_the_ledger_reuses
        ),
        "a criterion that builds matrix rows declares them": (
            matrix_criteria_declare_the_rows_they_build
        ),
        "an authoring session names one engine for one project": (
            an_authoring_session_names_one_engine_for_one_project
        ),
        "apt update sets aside only third-party sources": (
            apt_update_sets_aside_only_third_party_sources
        ),
        "a refusing recipe names a rung that exists and is open": (
            a_refusing_recipe_names_an_open_rung
        ),
        "run-ship leaves the committed stills alone": run_ship_leaves_the_committed_stills_alone,
        "a build tree is trusted only at its own commit": (
            a_build_tree_is_trusted_only_at_its_own_commit
        ),
        "a build tree that arrived short is fetched again, not unpacked": (
            a_build_tree_that_arrived_short_is_fetched_again_not_unpacked
        ),
        "a build tree with a link before its target unpacks on Windows": (
            a_build_tree_with_a_link_before_its_target_unpacks_on_windows
        ),
        "the jobs benchmark builds only its runner": the_jobs_benchmark_builds_only_its_runner,
        "a traced packaged run checks no leaks": a_traced_packaged_run_checks_no_leaks,
        "a library is found under its Mac symbol": a_library_is_found_under_its_mac_symbol,
    }

    failed = 0
    for name, case in cases.items():
        failures = case(root)
        if failures:
            failed += 1
            print(f"fail {name}", file=sys.stderr)
            for failure in failures:
                print(f"       {failure}", file=sys.stderr)
        else:
            print(f"ok   {name}")

    if failed:
        print(f"recipe selftest: {failed} of {len(cases)} cases failed", file=sys.stderr)
        return 1
    print(f"recipe selftest: {len(cases)}/{len(cases)} passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
