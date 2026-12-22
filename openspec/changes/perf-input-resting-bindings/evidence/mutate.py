#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Mutation driver for `perf-input-resting-bindings`.

The change lets `InputUser::finish_tick` skip a binding at rest. Each mutation below breaks one
condition of that rule in src/servers/input/src/user.cpp (replacing one exact snippet, which must
occur once), rebuilds `integration.input_resting` in build/<profile>, runs it, restores the file and
verifies its md5. The suite is deterministic, so one run decides: a mutation is KILLED when the run
is red. A green run is SURVIVED and makes the driver exit non-zero. Output: falsification.txt beside
this file.

Run after building the suite:
    just build-engine --target cy_test_integration_input_resting
    python3 openspec/changes/perf-input-resting-bindings/evidence/mutate.py [--profile p] [name...]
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
TARGET = "cy_test_integration_input_resting"
TIMEOUT_S = 300
USER = "src/servers/input/src/user.cpp"

# (name, what it breaks, before, after)
MUTATIONS = [
    ("r01_second_binding_skipped",
     "the only-binding condition dropped: a binding of an action with two bindings is skipped too",
     "    return runtime.steady_flags == 0 && resolved_[index].sole_binding_of_action &&\n",
     "    return runtime.steady_flags == 0 &&\n"),
    ("r02_held_binding_skipped",
     "the nothing-to-republish condition dropped: a steady binding still pressed or triggered is "
     "skipped, so its level is not published",
     "    return runtime.steady_flags == 0 && resolved_[index].sole_binding_of_action &&\n",
     "    return resolved_[index].sole_binding_of_action &&\n"),
    ("r03_unsteady_binding_skipped",
     "the steadiness condition dropped: an unactuated binding whose phase still has to settle "
     "(Completed to Idle, a hold's Cancelled) is skipped",
     "    return runtime.steady_flags == 0 && resolved_[index].sole_binding_of_action &&\n"
     "           may_reuse_steady(runtime);\n",
     "    return runtime.actuation == 0.0F && resolved_[index].sole_binding_of_action &&\n"
     "           !force_full_pass_;\n"),
    ("r04_waiting_hold_skipped",
     "a hold short of its duration taken for resting, so it reaches its duration only on an event",
     "    const BindingRuntime& runtime = runtime_[index];\n"
     "    // A level trigger, idle and not actuated: only an event can move it.\n",
     "    const BindingRuntime& runtime = runtime_[index];\n"
     "    if (resolved_[index].binding.trigger.kind == TriggerKind::Hold &&\n"
     "        runtime.phase == TriggerPhase::Ongoing) {\n"
     "        return true;\n"
     "    }\n"
     "    // A level trigger, idle and not actuated: only an event can move it.\n"),
    ("r05_skip_while_tracing",
     "the skip taken while the inspector traces, so a skipped binding leaves no trace stages",
     "    return runtime.steady && !force_full_pass_ && !trace_.enabled() &&\n",
     "    return runtime.steady && !force_full_pass_ &&\n"),
]


def md5(path):
    return hashlib.md5(path.read_bytes()).hexdigest()


def build(build_dir, env):
    targets = [TARGET, "cy_test_unit_input_actions"]
    command = ["cmake", "--build", str(build_dir), "-j", env.get("CY_JOBS", "4")]
    for target in targets:
        command += ["--target", target]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, env=env)
    return result.returncode == 0, result.stdout + result.stderr


def run_suites(build_dir):
    """Both suites that hold trigger behaviour; red if either is."""
    failed = []
    summaries = []
    code = 0
    for binary in (TARGET, "cy_test_unit_input_actions"):
        try:
            result = subprocess.run([str(build_dir / binary)], cwd=ROOT, capture_output=True,
                                    text=True, timeout=TIMEOUT_S)
        except subprocess.TimeoutExpired:
            return 1, [f"{binary}: timed out after {TIMEOUT_S} s"], []
        text = result.stdout + result.stderr
        code = code or result.returncode
        summary = re.findall(r"^\[doctest\] test cases:.*$", text, re.MULTILINE)
        summaries.append(f"{binary}: {summary[-1] if summary else '(no summary)'}")
        failed += [f"{binary}: {line}" for line in
                   re.findall(r"^\S+:\d+: (?:ERROR|FATAL ERROR): .*$", text, re.MULTILINE)
                   if "over budget" not in line]
    return code, failed, summaries


def run_one(build_dir, env, mutation, out):
    name, what, before, after = mutation
    path = ROOT / USER
    source = path.read_text(encoding="utf-8")
    if source.count(before) != 1:
        raise SystemExit(f"{name}: expected one occurrence of the snippet in {USER}, "
                         f"found {source.count(before)}")
    digest = md5(path)
    path.write_text(source.replace(before, after), encoding="utf-8")
    try:
        built, log = build(build_dir, env)
        code, failed, summaries = run_suites(build_dir) if built else (0, [], [])
    finally:
        path.write_text(source, encoding="utf-8")
    restored = md5(path) == digest
    out.write(f"== {name}: {USER}\n   {what}\n")
    for line in before.rstrip("\n").splitlines():
        out.write(f"<  {line}\n")
    for line in after.rstrip("\n").splitlines():
        out.write(f">  {line}\n")
    if not built:
        out.write("DID NOT BUILD — not a kill\n")
        sys.stderr.write(log[-3000:])
        verdict = "SURVIVED"
    else:
        verdict = "KILLED" if code != 0 and failed else "SURVIVED"
        out.write(f"{verdict}\n")
        for line in summaries:
            out.write(f"   {line}\n")
        for line in failed[:4]:
            out.write(f"     {line}\n")
    out.write(f"RESTORED md5 {'ok' if restored else 'MISMATCH'}\n\n")
    out.flush()
    if not restored:
        raise SystemExit(f"{name}: {USER} did not restore")
    return verdict


def main(argv):
    argv = list(argv)
    profile = "dev"
    if "--profile" in argv:
        at = argv.index("--profile")
        profile = argv[at + 1]
        del argv[at:at + 2]
    build_dir = ROOT / "build" / profile
    env = dict(os.environ)
    env.setdefault("CY_JOBS", "4")
    chosen = [m for m in MUTATIONS if not argv or m[0] in argv]
    survived = []
    with OUT.open("w", encoding="utf-8") as out:
        out.write(f"Mutations of the resting-binding rule, `{profile}` profile, Linux. Each was\n"
                  "applied, integration.input_resting and unit.input_actions rebuilt and run, the\n"
                  "file restored and md5-verified. KILLED: a suite went red.\n\n")
        for mutation in chosen:
            if run_one(build_dir, env, mutation, out) != "KILLED":
                survived.append(mutation[0])
            print(f"{mutation[0]}: done", flush=True)
        built, log = build(build_dir, env)
        if not built:
            sys.stderr.write(log[-3000:])
            raise SystemExit("the unmutated suites do not build")
        code, failed, summaries = run_suites(build_dir)
        out.write(f"== unmutated\n{'GREEN' if code == 0 else 'RED'}\n")
        for line in summaries:
            out.write(f"   {line}\n")
        out.write(f"\n{len(chosen) - len(survived)} of {len(chosen)} killed\n")
    if survived or code != 0:
        print("SURVIVED: " + ", ".join(survived) if survived else "unmutated suites red")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
