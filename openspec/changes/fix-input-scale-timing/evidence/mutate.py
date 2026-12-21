#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for `fix-input-scale-timing`.

The change makes `integration.input_scale`'s frame-budget figure the fastest of twelve short rounds'
medians. A best-of measurement must still fail when the code gets slower or allocates, so each
mutation below slows or allocates in the resolve path (replacing one exact snippet, which must occur
once), rebuilds the suite in `build/dev`, runs the full-tilt case alone RUNS times, restores the file
and verifies its md5. A mutation is KILLED only when every run fails; one green run is SURVIVED and
makes the driver exit non-zero. Output: falsification.txt beside this file.

Run after building the suite:
    just build-engine --target cy_test_integration_input_scale
    python3 openspec/changes/fix-input-scale-timing/evidence/mutate.py [name...]
"""
import hashlib
import os
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[3]
OUT = HERE / "falsification.txt"
BUILD = ROOT / "build/dev"
TARGET = "cy_test_integration_input_scale"
CASE = "input scale: eight players at full tilt resolve with no allocation, in a sliver of a frame"
RUNS = 5
TIMEOUT_S = 300

SERVER = "src/servers/input/src/server.cpp"


def spin(microseconds):
    """A busy wait of `microseconds` added to every resolution, after the counter."""
    return ("    ++resolutions_;\n"
            "    {\n"
            "        const auto until =\n"
            f"            std::chrono::steady_clock::now() + std::chrono::microseconds({microseconds});\n"
            "        while (std::chrono::steady_clock::now() < until) {\n"
            "        }\n"
            "    }\n")


# (name, what it injects, file, before, after)
#
# Not here: reverting a single optimisation of the resolve path (tasks 4.2a and 4.2b of
# close-m11e-input-camera-physics, or a full pass every tick). Each costs about 1.5x, 150 to 165 us
# on this host against an idle 103 us, far under the absolute 333 us budget whichever median is
# taken. The budget is a claim about a frame, not a ratio, and this change does not alter what it
# can see; what holds those optimisations is the suite's evaluation counter, which is not timed.
MUTATIONS = [
    ("t01_allocation_per_tick",
     "one heap allocation per resolution",
     SERVER,
     "    ++resolutions_;\n",
     "    ++resolutions_;\n"
     "    {\n"
     "        static int* volatile sink = nullptr;\n"
     "        sink = new int(0);\n"
     "        delete sink;\n"
     "    }\n"),
    ("t02_tick_far_over_budget",
     "every resolution held for 400 us more, past the 333 us budget in every round",
     SERVER,
     "    ++resolutions_;\n",
     spin(400)),
    ("t03_tick_just_over_budget",
     "every resolution held for 240 us more: about 103 + 240 = 343 us on this host idle, just past "
     "the budget, so the fastest round is over it too",
     SERVER,
     "    ++resolutions_;\n",
     spin(240)),
]


def md5(path):
    return hashlib.md5(path.read_bytes()).hexdigest()


def build(env):
    result = subprocess.run(["cmake", "--build", str(BUILD), "--target", TARGET, "-j",
                             env.get("CY_JOBS", "4")], cwd=ROOT, capture_output=True, text=True,
                            env=env)
    return result.returncode == 0, result.stdout + result.stderr


def run_case():
    pattern = CASE.replace(",", "\\,")
    try:
        result = subprocess.run([str(BUILD / TARGET), f"--test-case={pattern}"], cwd=ROOT,
                                capture_output=True, text=True, timeout=TIMEOUT_S)
    except subprocess.TimeoutExpired:
        return 1, f"(timed out after {TIMEOUT_S} s)", [], ""
    text = result.stdout + result.stderr
    summary = re.findall(r"^\[doctest\] test cases:.*$", text, re.MULTILINE)
    failed = re.findall(r"^\S+:\d+: (?:ERROR|FATAL ERROR): .*$", text, re.MULTILINE)
    figure = re.findall(r"^input scale: .*$", text, re.MULTILINE)
    return (result.returncode, summary[-1] if summary else "(no summary)", failed,
            figure[0] if figure else "")


def write_snippet(out, marker, snippet):
    for line in snippet.rstrip("\n").splitlines():
        out.write(f"{marker}  {line}\n")


def run_one(env, mutation, out):
    name, what, relative, before, after = mutation
    path = ROOT / relative
    source = path.read_text(encoding="utf-8")
    if source.count(before) != 1:
        raise SystemExit(f"{name}: expected one occurrence of the snippet in {relative}, "
                         f"found {source.count(before)}")
    digest = md5(path)
    patched = source.replace(before, after)
    if "std::chrono" in after and "#include <chrono>" not in patched:
        patched = patched.replace("#include <utility>", "#include <chrono>\n#include <utility>", 1)
    path.write_text(patched, encoding="utf-8")
    results = []
    try:
        built, log = build(env)
        if built:
            results = [run_case() for _ in range(RUNS)]
    finally:
        path.write_text(source, encoding="utf-8")
    restored = md5(path) == digest
    out.write(f"== {name}: {relative}\n   {what}\n   case: {CASE}\n")
    write_snippet(out, "<", before)
    write_snippet(out, ">", after)
    reds = sum(1 for code, _, _, _ in results if code != 0)
    if not built:
        out.write("DID NOT BUILD — not a kill\n")
        sys.stderr.write(log[-3000:])
        verdict = "SURVIVED"
    else:
        verdict = "KILLED" if reds == RUNS else "SURVIVED"
        out.write(f"{verdict}  red in {reds} of {RUNS} runs\n")
        for _, summary, failed, figure in results:
            out.write(f"          {figure}\n")
            for line in failed[:2]:
                out.write(f"            {line}\n")
    out.write(f"RESTORED md5 {'ok' if restored else 'MISMATCH'}\n\n")
    out.flush()
    if not restored:
        raise SystemExit(f"{name}: {relative} did not restore")
    return verdict


def unmutated(env, out):
    built, log = build(env)
    if not built:
        sys.stderr.write(log[-3000:])
        raise SystemExit("the unmutated suite does not build")
    results = [run_case() for _ in range(RUNS)]
    greens = sum(1 for code, _, _, _ in results if code == 0)
    out.write(f"== unmutated\nGREEN in {greens} of {RUNS} runs\n")
    for _, _, _, figure in results:
        out.write(f"          {figure}\n")
    out.write("\n")
    return greens == RUNS


def main(argv):
    env = dict(os.environ)
    env.setdefault("CY_JOBS", "4")
    chosen = [m for m in MUTATIONS if not argv or m[0] in argv]
    survived = []
    with OUT.open("w", encoding="utf-8") as out:
        out.write("Mutations that turn integration.input_scale's full-tilt case red, Development\n"
                  "profile, Linux. Each was applied, the suite rebuilt, the case run alone\n"
                  f"{RUNS} times, the file restored and md5-verified.\n\n")
        for mutation in chosen:
            if run_one(env, mutation, out) != "KILLED":
                survived.append(mutation[0])
            print(f"{mutation[0]}: done", flush=True)
        clean = unmutated(env, out)
        out.write(f"{len(chosen) - len(survived)} of {len(chosen)} killed\n")
    if survived or not clean:
        print("SURVIVED: " + ", ".join(survived) if survived else "unmutated case red")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
