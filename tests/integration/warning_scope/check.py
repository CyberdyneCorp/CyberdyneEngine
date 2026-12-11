#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""A dependency's warnings, suppressed where they belong and nowhere else.

`build-system-and-platforms`, Compiler support: "a documented, narrowly-scoped suppression mechanism
for third-party headers", with two scenarios. A dependency's headers are included as system
headers, so a warning inside one does not fail the build. And a dependency's macro that warns where
it is EXPANDED — where the system include path does not reach — is suppressed by a BEGIN/END pair
scoped to that expansion and to compilers that know the warning, without changing the project's
warning flags.

The fixture is a profiler-style named-zone macro (`fixture_dependency.h`) that declares a local the
caller names, and `warning_scope.h`, the engine-side bracket in the shape cy/test/test.h uses for
doctest's `__COUNTER__`. Each translation unit is compiled syntax-only with the compiler the build
uses and the flags `cy::compile-options` carries (`--flags-file`, generated at configure time from
the target itself, so the flags tested are the flags the engine builds with):

  header_warns.cpp      compiles: the dependency's own warning is inside a system header
  raw_expansion.cpp     FAILS on the shadowing warning: the bare expansion warns at its line
  scoped_expansion.cpp  compiles: the same expansion, bracketed
  scope_ends.cpp        FAILS on the shadowing warning: the bracket does not outlive the expansion

and the flags must hold the shadowing warning and warnings-as-errors and silence neither. A build
with CY_WARNINGS_AS_ERRORS=OFF has no failure to observe, and the test is skipped (exit 77).
"""

from __future__ import annotations

import argparse
import pathlib
import subprocess
import sys

SKIP = 77
CASES = (
    ("header_warns.cpp", True, "a warning inside a dependency's header does not fail the build"),
    ("raw_expansion.cpp", False, "a dependency macro expanded bare warns at its expansion site"),
    ("scoped_expansion.cpp", True, "the same expansion, bracketed, compiles"),
    ("scope_ends.cpp", False, "the suppression ends with the expansion it brackets"),
)


def is_msvc(compiler: str) -> bool:
    return pathlib.Path(compiler).name.lower() in ("cl", "cl.exe")


def flag_problems(flags: list[str], msvc: bool) -> list[str]:
    """The project's own flags must raise the warning, make it an error, and silence nothing."""
    if msvc:
        needed, errors, silencers = ("/W4",), "/WX", ("/wd4456", "/wd4457")
    else:
        needed, errors, silencers = ("-Wshadow",), "-Werror", ("-Wno-shadow", "-Wno-error=shadow")
    problems = [f"the project's flags lack {flag}" for flag in needed if flag not in flags]
    problems += [f"the project's flags carry {flag}" for flag in silencers if flag in flags]
    if errors not in flags:
        problems.append(errors)  # the caller turns this one into a skip
    return problems


def command(compiler: str, flags: list[str], fixture: pathlib.Path, source: str) -> list[str]:
    if is_msvc(compiler):
        return [compiler, "/nologo", "/std:c++20", "/Zs", "/external:W0",
                "/external:I", str(fixture / "dependency"), "/I", str(fixture), *flags,
                str(fixture / source)]
    return [compiler, "-std=c++20", "-fsyntax-only", "-isystem", str(fixture / "dependency"),
            "-I", str(fixture), *flags, str(fixture / source)]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--compiler", required=True)
    parser.add_argument("--flags-file", type=pathlib.Path,
                        help="cy::compile-options' INTERFACE_COMPILE_OPTIONS, one per line, as "
                             "tests/integration/CMakeLists.txt generates them")
    parser.add_argument("--flag", action="append", default=[], help="one more flag")
    arguments = parser.parse_args()
    fixture = pathlib.Path(__file__).resolve().parent
    listed = arguments.flags_file.read_text(encoding="utf-8").splitlines() if arguments.flags_file else []
    flags = [flag.strip() for flag in listed + arguments.flag if flag.strip()]
    msvc = is_msvc(arguments.compiler)

    problems = flag_problems(flags, msvc)
    if problems == [("/WX" if msvc else "-Werror")]:
        print("warning scope: warnings are not errors in this build (CY_WARNINGS_AS_ERRORS=OFF); "
              "there is no failure to observe")
        return SKIP
    if problems:
        print("warning scope: " + "; ".join(problems), file=sys.stderr)
        return 1

    marker = ("C4456", "C4457") if msvc else ("shadow",)
    failures = 0
    for source, must_compile, description in CASES:
        result = subprocess.run(command(arguments.compiler, flags, fixture, source),
                                capture_output=True, text=True, check=False)
        output = (result.stdout + result.stderr).strip()
        compiled = result.returncode == 0
        right_reason = compiled or any(word in output for word in marker)
        if compiled == must_compile and right_reason:
            print(f"ok   {source}: {description}")
            continue
        failures += 1
        why = "compiled" if compiled else "failed" + ("" if right_reason else ", not on shadowing")
        print(f"FAIL {source}: {description} — it {why}\n{output}", file=sys.stderr)

    print("warning scope: PASS" if failures == 0 else f"warning scope: {failures} failure(s)")
    return 0 if failures == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
