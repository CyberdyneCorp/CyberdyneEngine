#!/usr/bin/env python3
"""Check that a workflow file does not duplicate logic a recipe already has — task 2.4.4.

`developer-workflow-and-just` lists "a continuous integration script that duplicates rather than
invokes recipes" among the forbidden patterns, and requires each forbidden pattern to be checkable.
This is that check.

Three rules, applied to every command in every `.github/workflows/*.yml`:

1. The command is a `just` recipe, or it provisions a tool. Provisioning is what continuous
   integration is allowed to add around the recipes — a runner arrives without the OpenSpec CLI, and
   installing it is not build logic. Everything else that is not `just` is a job doing a recipe's
   job. Checkout, caching and artefact upload are `uses:` steps, which are actions rather than
   commands and are not examined here.
2. No command reaches for a build, test or quality tool directly. `cmake`, `ctest`, `clang-tidy` and
   their neighbours each have a recipe; naming one in a workflow is the duplication itself.
3. Every recipe a workflow names exists. A workflow that invokes a recipe nobody kept is a job that
   fails for a reason unrelated to the change under test.
4. Every permanent merge gate declared in `tools/roadmap/gates.toml` is actually run. That file is
   the gate set as data, and it exists because "continuous integration, `just roadmap-gates` and the
   contributor documentation must name the same gates and three hand-maintained copies diverge".
   This is the check that stops the first of those three from drifting: a gate nobody runs is not a
   gate, and the divergence is silent in every other direction.
5. And the job holding that command can actually RUN, and can actually FAIL. Rule 4 asks whether the
   command is in the file; this asks whether the job it sits in is ever scheduled by a trigger the
   workflow declares, and whether a red from it reaches the run. `A COMMAND IS NOT A JOB` and `A JOB
   IS NOT A RUN` are M11.a's repair-2 and repair-3 gates, learned one after the other on this
   repository's own cross-leg jobs; this applies the same two questions to the gate set.

`--list` prints each workflow's jobs and the recipes they invoke: the gate set, read from the
workflows rather than from a document that can fall behind them.

Run through `just ci-check`. Exits 0 when clean, 1 naming every violation with its file and line.

The YAML is read with a deliberately small line scanner rather than a YAML library: this check runs
on every host in the matrix, and a gate that needs a package installed before it can run is a gate
that gets skipped. It only has to find `run:` scalars in files this repository writes.
"""

from __future__ import annotations

import argparse
import pathlib
import re
import subprocess
import sys
import tempfile
import tomllib

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

# The workflow reader, the trigger model and the `if:` evaluator live in cross_leg_audit.py, which
# had to grow all three to answer the same two questions about the cross-leg comparison. They are
# IMPORTED rather than written again: a second reader of this file is how the two would come to
# disagree about which jobs exist, and that module's own selftest already asserts they do not
# (`_reader_agrees_with_check_workflows`).
import cross_leg_audit  # noqa: E402 — after the sys.path line that makes it importable

# Commands a workflow may run that are not recipes. Each provisions a tool, and each is a command
# `just env-doctor` prints as the correction for that tool being absent — so this list stays honest
# by being the same set of answers, given to a runner instead of to a person.
PROVISIONING = (
    "sudo apt-get",
    "sudo apt",
    "brew install",
    "brew update",
    "npm install -g",
    "winget install",
    "choco install",
    "pipx install",
    # The reflection generator's frontend bindings. `reflect_gen.py` prints this exact command when
    # they are absent, and a runner needs the same answer a person gets.
    "pip install",
    "python3 -m pip install",
)

# Tools whose use in a workflow means the workflow is doing a recipe's job, and the recipe that
# already does it. The message names the replacement, because "this is forbidden" without the
# alternative is how a rule gets worked around instead of followed.
DUPLICATED_TOOLS = {
    "cmake": "just build-engine",
    "ctest": "just test-unit, test-integration, test-smoke or test-all",
    "ninja": "just build-engine",
    "clang-format": "just quality-format-check",
    "clang-tidy": "just quality-lint",
    "openspec": "just quality-specs",
    "cargo": "just build-editor",
    "slangc": "just build-shaders",
}

# `apt-get update` reads every source the hosted image ships, and a third-party one the image keeps
# broken fails it for every Linux job (run 49593903674: packages.microsoft.com, 403). The recipe sets
# those sources aside first, so a workflow updates the index through it and never directly.
APT_UPDATE = re.compile(r"^sudo\s+apt(?:-get)?\s+update\b")

RUN_KEY = re.compile(r"^(?P<indent>\s*)(?:-\s+)?run:\s*(?P<inline>.*?)\s*$")
JOB_KEY = re.compile(r"^  (?P<name>[A-Za-z_][\w-]*):\s*$")
BLOCK_SCALAR = re.compile(r"^[|>][+-]?\d*$")
SEPARATORS = re.compile(r"&&|\|\||;")


class Violation:
    def __init__(self, path: pathlib.Path, line: int, message: str, fix: str) -> None:
        self.path, self.line, self.message, self.fix = path, line, message, fix

    def render(self, root: pathlib.Path) -> str:
        return (
            f"  {self.path.relative_to(root)}:{self.line}\n"
            f"      {self.message}\n"
            f"      {self.fix}"
        )


class Command:
    def __init__(self, line: int, text: str, job: str) -> None:
        self.line, self.text, self.job = line, text, job


def commands_in(path: pathlib.Path) -> list[Command]:
    """Every command line of every `run:` step, with the job it belongs to."""
    lines = path.read_text(encoding="utf-8").splitlines()
    found: list[Command] = []
    job = "?"
    index = 0
    while index < len(lines):
        job_match = JOB_KEY.match(lines[index])
        if job_match:
            job = job_match.group("name")
        match = RUN_KEY.match(lines[index])
        if not match:
            index += 1
            continue
        column = lines[index].index("run:")
        inline = match.group("inline")
        index += 1
        if not BLOCK_SCALAR.match(inline):
            if inline:
                found.append(Command(index, inline, job))
            continue
        # A block scalar runs until a line indented no further than the `run:` key itself.
        while index < len(lines):
            body = lines[index]
            if body.strip() and (len(body) - len(body.lstrip())) <= column:
                break
            if body.strip():
                found.append(Command(index + 1, body.strip(), job))
            index += 1
    return found


def known_recipes(root: pathlib.Path) -> set[str]:
    summary = subprocess.run(
        ["just", "--summary"], cwd=root, capture_output=True, text=True, check=True
    )
    return set(summary.stdout.split())


def check_segment(
    path: pathlib.Path, command: Command, segment: str, recipes: set[str]
) -> list[Violation]:
    """The three rules, applied to one command — or to one side of an `&&`."""
    stripped = segment.strip()
    if not stripped or stripped.startswith("#"):
        return []
    if APT_UPDATE.match(stripped):
        return [
            Violation(
                path,
                command.line,
                f"updates the apt index directly: `{stripped}`",
                "Invoke just ci-apt-update, which sets the image's third-party sources aside first.",
            )
        ]
    if stripped.startswith(PROVISIONING):
        return []

    words = stripped.split()
    tool = pathlib.PurePath(words[0]).name
    if tool in DUPLICATED_TOOLS:
        return [
            Violation(
                path,
                command.line,
                f"runs {tool} directly: `{stripped}`",
                f"That is a recipe's job. Invoke {DUPLICATED_TOOLS[tool]} instead, so the check "
                f"reproduces locally with the same command.",
            )
        ]
    if tool != "just":
        return [
            Violation(
                path,
                command.line,
                f"is neither a recipe nor a tool install: `{stripped}`",
                "A workflow invokes recipes. Add a recipe for this and call it.",
            )
        ]

    named = [word for word in words[1:] if not word.startswith("-")]
    if named and named[0] not in recipes:
        return [
            Violation(
                path,
                command.line,
                f"invokes recipe '{named[0]}', which does not exist",
                "`just --list` names the recipes that do.",
            )
        ]
    return []


def recipes_invoked(command: Command, recipes: set[str]) -> list[str]:
    invoked = []
    for segment in SEPARATORS.split(command.text):
        words = segment.split()
        if words and words[0] == "just":
            invoked += [word for word in words[1:] if word in recipes]
    return invoked


def list_gates(root: pathlib.Path, workflows: list[pathlib.Path], recipes: set[str]) -> int:
    for path in workflows:
        print(f"{path.relative_to(root)}")
        jobs: dict[str, list[str]] = {}
        for command in commands_in(path):
            jobs.setdefault(command.job, [])
            for recipe in recipes_invoked(command, recipes):
                if recipe not in jobs[command.job]:
                    jobs[command.job].append(recipe)
        for job, invoked in jobs.items():
            print(f"  {job:<12} {' '.join(invoked) if invoked else '(no recipes)'}")
    return 0


# The milestone ladder, for the rule below. Read from tools/roadmap/record.py rather than repeated
# here, because a second copy of the ladder is how M5.5 came to sort off the end of the first one.
def _ladder(root: pathlib.Path) -> tuple[str, ...]:
    record = root / "tools" / "roadmap" / "record.py"
    if not record.exists():
        return ()
    text = record.read_text(encoding="utf-8")
    start = text.find("MILESTONES = (")
    if start < 0:
        return ()
    end = text.find(")", start)
    body = text[start + len("MILESTONES = (") : end]
    return tuple(part.strip().strip('"\'') for part in body.split(",") if part.strip())


def _rung(ladder: tuple[str, ...], identifier: str) -> int:
    """Where a milestone sits. Off the ladder sorts last, as `criteria.rung` does."""
    return ladder.index(identifier) if identifier in ladder else len(ladder)


def gate_coverage(root: pathlib.Path, workflows: list[pathlib.Path]) -> list[str]:
    """Gates whose commands no workflow runs — permanent ones, and CLOSED MILESTONES.

    --- WHY MILESTONE GATES ARE CHECKED HERE, WHICH IS M6 TASK 10.9 ---------------------------------

    Until M6 this function skipped any gate whose class was not `permanent`, so six milestone gates
    sat at `state = "green"` — M0 through M5.5 — and NO CONTINUOUS-INTEGRATION JOB RAN ANY OF THEM.
    `ci.yml` named `roadmap-milestone` in a comment and nowhere else. `delivery-roadmap` puts a
    closed milestone's criteria into the permanent set the moment it closes and requires them to
    stay green; a set nothing runs cannot regress *visibly*, which is the same failure as M2's
    unpromoted `milestone-m1` gate one level up. It is also the unmet precondition that
    specification sets for reducing the audit at M9, so closing it at M6 is worth more than
    discovering it at M9.

    --- THE RULE, AND WHY IT IS NOT "EVERY GREEN GATE'S COMMAND APPEARS" ----------------------------

    The ledger has been FLAT since M5: `criteria.build_plan` merges the criteria of every green
    milestone gate BELOW the target with the target's own and runs each distinct check once. So one
    job running `just roadmap-milestone m5b` evaluates M0, M1, M2, M3, M4, M5 and M5.5 — and
    demanding seven separate commands would re-run `four-profiles` seven times, which is exactly the
    multiplication the flattening removed.

    A green milestone gate is therefore covered when a workflow runs the ledger of ANY milestone at
    or above its rung. Uncovered gates are reported naming the one command that would cover them
    all, so the fix is one job rather than one job per milestone.
    """
    declaration = root / "tools" / "roadmap" / "gates.toml"
    if not declaration.exists():
        return []
    gates = tomllib.loads(declaration.read_text(encoding="utf-8")).get("gate", [])

    invoked = {
        segment.strip()
        for path in workflows
        for command in commands_in(path)
        for segment in SEPARATORS.split(command.text)
    }
    uncovered = []
    for gate in gates:
        if gate.get("class") != "permanent":
            continue
        missing = [run for run in gate.get("runs", []) if run not in invoked]
        if missing:
            uncovered.append(
                f"gate '{gate['id']}' is declared permanent but no workflow runs: "
                + ", ".join(f"`{command}`" for command in missing)
            )

    ladder = _ladder(root)
    green = [gate for gate in gates
             if gate.get("class") == "milestone" and gate.get("state") == "green"]
    if green:
        # The highest rung any workflow actually evaluates. `just roadmap-milestone <id>` is the
        # only spelling a ledger has, so the command is matched rather than parsed loosely.
        def evaluates(identifier: str) -> bool:
            # `--ci`, `--list` and a profile flag may follow the id, so the command is matched on
            # its first three words rather than compared whole.
            prefix = f"just roadmap-milestone {identifier}"
            return any(text == prefix or text.startswith(prefix + " ") for text in invoked)

        evaluated = [identifier for identifier in ladder if evaluates(identifier)]
        reached = max((_rung(ladder, identifier) for identifier in evaluated), default=-1)
        gap = [gate for gate in green if _rung(ladder, gate.get("milestone", "")) > reached]
        if gap:
            newest = max(gap, key=lambda gate: _rung(ladder, gate.get("milestone", "")))
            names = ", ".join(f"'{gate['id']}'" for gate in gap)
            uncovered.append(
                f"{len(gap)} closed milestone gate(s) — {names} — are green and no workflow "
                f"evaluates them. One job running `just roadmap-milestone "
                f"{newest.get('milestone')}` covers all of them, because a ledger is flat and "
                "inherits every green milestone below it"
            )
    return uncovered


# --- A COMMAND IS NOT A JOB, AND A JOB IS NOT A RUN -----------------------------------------------
#
# `gate_coverage` above asks one question: is this gate's command somewhere in this directory. That
# is the question that was worth asking while every job in ci.yml ran on every push and no job in it
# carried a condition. It is not the whole question, and this repository has twice been shown the
# rest of it — both times on the cross-leg comparison, both times with the criteria staying GREEN:
#
#   repair-2, `if: always()` -> `if: false`   the job never runs. GitHub scores a SKIPPED job as
#                                             SUCCESS, so the pipeline is green over nothing.
#   repair-3, `continue-on-error: true`       the job runs, the command exits 1, the job's
#                                             conclusion is SUCCESS, and the red reaches nobody.
#
# Neither is visible to a check that greps for a command, and both are one line. The milestone
# ledger is now the job in this file that depends on a condition being TRUE — it runs nightly and on
# demand rather than on every push, because it is hours long — so the condition is load-bearing in a
# way no gate command in this file used to be, and this is the rule that holds it.
#
# WHAT IT ASKS, per job that holds a declared gate's command:
#
#   * at least one trigger the workflow declares actually schedules the job, its `needs:` chain
#     included. A job gated on `github.event_name == 'schedule'` in a workflow with no `schedule:`
#     is dead code that reads exactly like a gate.
#   * nothing forgives its failure — no `continue-on-error` on the job, and none on the step that
#     runs the gate.
#
# An `if:` the evaluator cannot read is a FINDING and never a pass, which is the rule cross_leg_audit
# arrived at after "forgiveness behind an unreadable expression" was one of its seventeen fixtures.
#
# WITH ONE EXCEPTION, AND IT IS NAMED RATHER THAN GENERAL. A condition reaching for `vars.`,
# `secrets.` or `inputs.` asks a question about the REPOSITORY'S CONFIGURATION, which is not in this
# file and is not this check's to answer. `editor-window` is the live instance: it targets a
# self-hosted `[self-hosted, linux, x11]` runner and is guarded by `vars.CY_EDITOR_WINDOW_RUNNER`,
# set where such a runner exists and unset everywhere else — and the comment above that job argues
# the guard is what makes it honest, because a job targeting a label nobody has QUEUES FOREVER
# rather than failing. The criteria it covers carry `requires = "display"`, so a machine that cannot
# judge them reports NOT EVALUATED rather than green; that is the mechanism holding this case, and it
# is a different one from this rule. Every OTHER unreadable condition — a function call, an operator
# this reader does not know — is a finding, and a fixture below proves the exception does not widen
# to cover it. The known weakness is order: `vars.X && github.event_name == 'schedule'` stops being
# read at `vars.X`, so a dead event test hiding to the RIGHT of a deployment context is not seen.
# That is a false GREEN this check cannot close from the file alone, and it is written down here
# rather than left to be discovered.
#
# WHAT IT DOES NOT ASK is whether the gate is run OFTEN ENOUGH. `delivery-roadmap` requires a closed
# milestone's criteria to stay green and gates.toml declares the set; neither says per-commit, and
# the ledger of every closed milestone takes hours. Cadence is a decision recorded in the workflow
# file beside the job. Liveness is not a decision, and that is what is checked here.


#: An `if:` reaching for one of these asks about the repository's configuration rather than about
#: this file. See the exception paragraph above.
DEPLOYMENT_CONTEXT = re.compile(r"`(vars|secrets|inputs)\.")


def _forgiven(job) -> str:
    """Empty unless something lets this job fail without failing the run."""
    if job.continues and job.continues.strip().lower() != "false":
        return f"the job carries `continue-on-error: {job.continues.strip()}`"
    for step in job.steps:
        forgiveness = str(step.get("continue-on-error", "")).strip()
        if forgiveness and forgiveness.lower() != "false":
            name = str(step.get("name", step.get("run", "?"))).splitlines()[0][:60]
            return f"the step `{name}` carries `continue-on-error: {forgiveness}`"
    return ""


def gate_jobs_are_live(root: pathlib.Path, workflows: list[pathlib.Path]) -> list[str]:
    """Every job holding a declared gate's command is scheduled by something, and is not forgiven."""
    declaration = root / "tools" / "roadmap" / "gates.toml"
    gates = (tomllib.loads(declaration.read_text(encoding="utf-8")).get("gate", [])
             if declaration.exists() else [])
    declared = {run.strip() for gate in gates for run in gate.get("runs", [])}

    problems: list[str] = []
    for path in workflows:
        jobs = cross_leg_audit.jobs_of(path)
        index = cross_leg_audit.index_of(jobs)
        by_name = {job.name: job for job in jobs}

        holders: dict[str, str] = {}
        for command in commands_in(path):
            for segment in SEPARATORS.split(command.text):
                text = segment.strip()
                if text in declared or text.startswith("just roadmap-milestone "):
                    holders.setdefault(command.job, text)

        for name, gate_command in sorted(holders.items()):
            job = by_name.get(name)
            if job is None:
                problems.append(
                    f"{path.name}: `{gate_command}` is in a job named '{name}' that the workflow "
                    "reader cannot find, so whether it runs cannot be answered")
                continue
            if not job.events:
                problems.append(
                    f"{path.name}: job '{name}' runs the gate `{gate_command}` and the workflow "
                    "declares no trigger at all, so nothing ever schedules it")
                continue
            stoppers = []
            for event in job.events:
                try:
                    stopped = cross_leg_audit.blocked_on(job, event, index)
                except cross_leg_audit.Unreadable as unreadable:
                    if DEPLOYMENT_CONTEXT.search(str(unreadable)):
                        stoppers = []  # a question about the configuration, not about this file
                        break
                    stopped = (f"{job.label} carries an `if:` this reader cannot evaluate on "
                               f"{event} ({unreadable})")
                if not stopped:
                    stoppers = []
                    break
                stoppers.append(stopped)
            if stoppers:
                problems.append(
                    f"{path.name}: job '{name}' runs the gate `{gate_command}` and NONE of the "
                    f"{len(job.events)} trigger(s) this workflow declares ever schedules it — "
                    f"{stoppers[0]}. A skipped job is scored SUCCESS, so this is a gate that cannot "
                    "go red")
            forgiveness = _forgiven(job)
            if forgiveness:
                problems.append(
                    f"{path.name}: job '{name}' runs the gate `{gate_command}` and "
                    f"{forgiveness}. The command exits non-zero and the run stays green, which is "
                    "the same green as a gate that passed")
    return problems


def permanent_gates_run_on_every_pull_request(root: pathlib.Path,
                                               workflows: list[pathlib.Path]) -> list[str]:
    """Every job holding a permanent gate's command runs on EVERY pull request.

    `gate_jobs_are_live` asks whether some trigger schedules the job; a `pull_request` trigger with a
    `paths` filter schedules it too, on some pull requests. That is how the iOS leg stayed green on a
    change to src/ that broke the iOS build: mobile.yml ran only when an iOS path changed. A
    permanent gate is a merge gate, so a filter that lets a pull request skip it is refused here.
    """
    declaration = root / "tools" / "roadmap" / "gates.toml"
    gates = (tomllib.loads(declaration.read_text(encoding="utf-8")).get("gate", [])
             if declaration.exists() else [])
    permanent = {run.strip() for gate in gates if gate.get("class") == "permanent"
                 for run in gate.get("runs", [])}
    problems: list[str] = []
    for path in workflows:
        holders: dict[str, str] = {}
        for command in commands_in(path):
            for segment in SEPARATORS.split(command.text):
                if segment.strip() in permanent:
                    holders.setdefault(command.job, segment.strip())
        if not holders:
            continue
        triggers = cross_leg_audit.parse_workflow(path.read_text(encoding="utf-8")).get("on", {})
        names = triggers if isinstance(triggers, dict) else cross_leg_audit._as_list(triggers)
        pull_request = triggers.get("pull_request") if isinstance(triggers, dict) else None
        filters = sorted(key for key in ("paths", "paths-ignore", "branches", "branches-ignore")
                         if isinstance(pull_request, dict) and key in pull_request)
        for job, gate_command in sorted(holders.items()):
            if "pull_request" not in names:
                problems.append(f"{path.name}: job '{job}' runs the permanent gate "
                                f"`{gate_command}` and the workflow has no pull_request trigger, "
                                "so a change merges without it")
            elif filters:
                problems.append(f"{path.name}: job '{job}' runs the permanent gate "
                                f"`{gate_command}` and the pull_request trigger is filtered by "
                                f"{', '.join(filters)}, so a pull request outside the filter "
                                "merges without it")
    return problems


# The recipes that will not run without the pinned LLVM tooling, and so may not appear in a job that
# has not installed it. `env-doctor` is here because it requires the pin rather than merely using it.
NEEDS_PINNED_LLVM = ("just env-doctor", "just quality-format-check", "just quality-lint")

PINNED_INSTALL = re.compile(r"\b(clang-format|clang-tidy)==(?P<version>[0-9][0-9.]*)")
PIN_IN_JUSTFILE = re.compile(r"^llvm_pin_version\s*:=\s*'(?P<version>[^']+)'", re.MULTILINE)


def pinned_version(root: pathlib.Path) -> str | None:
    """The LLVM version the justfile pins, which is the one the workflows must install."""
    justfile = root / "justfile"
    if not justfile.exists():
        return None
    match = PIN_IN_JUSTFILE.search(justfile.read_text(encoding="utf-8"))
    return match.group("version") if match else None


def pin_drift(root: pathlib.Path, workflows: list[pathlib.Path]) -> list[str]:
    """The workflows install the version the justfile pins, in every job that needs it.

    `developer-workflow-and-just` requires continuous integration to use the same pinned versions as
    developers. The pin lives in the justfile, `just env-doctor` enforces it, and a workflow that
    installed a different version would produce a gate result nobody can reproduce — which is
    exactly the failure the pin exists to prevent, reintroduced one edit later.
    """
    pin = pinned_version(root)
    if pin is None:
        return ["the justfile declares no llvm_pin_version, so the workflows cannot be checked"]

    problems = []
    for path in workflows:
        installed: set[str] = set()
        needed: dict[str, tuple[int, str]] = {}
        for command in commands_in(path):
            for tool, version in PINNED_INSTALL.findall(command.text):
                if version != pin:
                    problems.append(
                        f"{path.name}:{command.line} installs {tool}=={version}, but the justfile "
                        f"pins {pin}"
                    )
                else:
                    installed.add(command.job)
            for recipe in NEEDS_PINNED_LLVM:
                if recipe in command.text and command.job not in needed:
                    needed[command.job] = (command.line, recipe)
        for job, (line, recipe) in needed.items():
            if job not in installed:
                problems.append(
                    f"{path.name}:{line} job '{job}' runs `{recipe}` without installing the pinned "
                    f"LLVM tooling (pip install clang-format=={pin} clang-tidy=={pin})"
                )
    return problems



# The OpenSpec CLI is pinned like the LLVM tooling: `just quality-specs` runs `--strict`, and 1.14.1
# turned a new warning into 75 failed capabilities overnight on an unpinned `npm install`. Every
# install in a workflow must name the version the justfile pins; a bare or `@latest` one is drift.
OPENSPEC_INSTALL = re.compile(r"@fission-ai/openspec(?:@(?P<version>\S+))?")
OPENSPEC_PIN_IN_JUSTFILE = re.compile(
    r"^openspec_pin_version\s*:=\s*'(?P<version>[^']+)'", re.MULTILINE
)


def openspec_pinned_version(root: pathlib.Path) -> str | None:
    """The OpenSpec CLI version the justfile pins, which is the one the workflows must install."""
    justfile = root / "justfile"
    if not justfile.exists():
        return None
    match = OPENSPEC_PIN_IN_JUSTFILE.search(justfile.read_text(encoding="utf-8"))
    return match.group("version") if match else None


def openspec_drift(root: pathlib.Path, workflows: list[pathlib.Path]) -> list[str]:
    """Every workflow install of the OpenSpec CLI names the version the justfile pins."""
    pin = openspec_pinned_version(root)
    if pin is None:
        return ["the justfile declares no openspec_pin_version, so the workflows cannot be checked"]
    problems = []
    for path in workflows:
        for command in commands_in(path):
            for match in OPENSPEC_INSTALL.finditer(command.text):
                version = match.group("version")
                if version != pin:
                    problems.append(
                        f"{path.name}:{command.line} installs @fission-ai/openspec"
                        f"{'@' + version if version else ' unpinned'}, but the justfile pins {pin}"
                    )
    return problems


# The Swift toolchain is pinned like the LLVM tooling, and for a reason measured rather than argued:
# the jobs with no `setup-swift` step built the game modules with the runner image's own Swift, the
# image moved to 6.4, and 6.4's default build system crashes intermittently with signal 11 inside
# libdispatch. Every setup-swift step must install the justfile's version, and every x86_64 Linux
# job that builds the tree must have one. linux-arm64 is outside the rule because the action cannot
# install there; the build driver's `--build-system native` is what protects it.
SETUP_SWIFT = "swift-actions/setup-swift"
# compnerd/gha-setup-swift, the Windows install, names the same version twice in swift.org's own
# spellings: `swift-version: swift-6.0.3-release` and `swift-build: 6.0.3-RELEASE`. Both are held.
SWIFT_VERSION_KEY = re.compile(
    r"^\s*swift-(?:version|build):\s*['\"]?(?:swift-)?(?P<version>[^'\"\s]+?)(?:-release|-RELEASE)?['\"]?\s*$")
# A leg whose image ships its own Swift and that setup-swift does not serve: the pinned toolchain
# comes from swift.org through `just ci-swift-install`, and a job there that builds the tree without
# it builds with the image's (6.4.3 on linux-arm64, run 50234944920).
ARM_LINUX_RUNNER = re.compile(r"ubuntu-24\.04-arm")
SWIFT_INSTALL_RECIPE = "just ci-swift-install"
# gha-setup-swift's `update-sdk-modules: true` replaces the toolchain's Windows SDK module maps
# with swiftlang/swift main's, which name headers (SwiftUCRT.h) the pinned 6.0.3 SDK does not ship,
# so every import of the C runtime fails ("header 'SwiftUCRT.h' not found", run 50288015448). The
# pinned toolchain's own maps are the ones it was released with.
# And the one map 6.0.3 needs for the image's Windows SDK 10.0.26100, from a pinned commit
# (tools/ci/swift_windows_sdk.py): a job that installs Swift on Windows without it cannot import
# the C runtime.
WINDOWS_SWIFT_INSTALL = "compnerd/gha-setup-swift"
WINDOWS_SDK_RECIPE = "just ci-swift-windows-sdk"
SDK_MODULES_REPLACED = re.compile(r"^\s*update-sdk-modules:\s*['\"]?true", re.IGNORECASE)
SWIFT_PIN_IN_JUSTFILE = re.compile(r"^swift_pin_version\s*:=\s*'(?P<version>[^']+)'", re.MULTILINE)
X86_LINUX_RUNNER = re.compile(r"ubuntu-24\.04(?!-arm)")
# A recipe that configures and builds the engine tree, and so builds the Swift game modules when a
# toolchain is present. The digest comparison reads artefacts and builds nothing.
BUILDS_THE_TREE = re.compile(
    r"\bjust (?:build-engine|run-|roadmap-milestone|test-(?!determinism --compare-legs))"
)
# A cross build for ARM64 Linux builds no Swift: its toolchain file makes the Swift probe decline,
# because SwiftPM on this runner builds for the host (cmake/toolchains/linux-aarch64.cmake).
CROSS_BUILD = re.compile(r"--platform[ =]linux-arm64\b")


def swift_pinned_version(root: pathlib.Path) -> str | None:
    """The Swift version the justfile pins, which is the one the workflows must install."""
    justfile = root / "justfile"
    if not justfile.exists():
        return None
    match = SWIFT_PIN_IN_JUSTFILE.search(justfile.read_text(encoding="utf-8"))
    return match.group("version") if match else None


def _job_blocks(path: pathlib.Path) -> dict[str, tuple[int, list[str]]]:
    """Each job under `jobs:`, with the line it starts on and its lines."""
    blocks: dict[str, tuple[int, list[str]]] = {}
    inside = False
    current: list[str] | None = None
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
        if not line.startswith(" ") and line.strip():
            inside = line.rstrip() == "jobs:"
            current = None
            continue
        job = JOB_KEY.match(line) if inside else None
        if job:
            current = []
            blocks[job.group("name")] = (number, current)
        elif current is not None:
            current.append(line)
    return blocks


def swift_drift(root: pathlib.Path, workflows: list[pathlib.Path]) -> list[str]:
    """Every setup-swift step installs the pinned version, and every job that needs one has one."""
    pin = swift_pinned_version(root)
    if pin is None:
        return ["the justfile declares no swift_pin_version, so the workflows cannot be checked"]
    problems = []
    for path in workflows:
        for job, (line, body) in _job_blocks(path).items():
            # Comments are skipped: the prose above the next job sits in this job's block.
            text = "\n".join(entry for entry in body if not entry.lstrip().startswith("#")
                             and not CROSS_BUILD.search(entry))
            for entry in body:
                version = SWIFT_VERSION_KEY.match(entry)
                if version and version.group("version") != pin:
                    problems.append(f"{path.name}: job '{job}' installs Swift "
                                    f"{version.group('version')}, but the justfile pins {pin}")
                if SDK_MODULES_REPLACED.match(entry):
                    problems.append(f"{path.name}: job '{job}' sets update-sdk-modules: true, which "
                                    f"replaces Swift {pin}'s Windows SDK module maps with "
                                    "swiftlang/swift main's")
            if (X86_LINUX_RUNNER.search(text) and BUILDS_THE_TREE.search(text)
                    and SETUP_SWIFT not in text):
                problems.append(f"{path.name}:{line} job '{job}' builds the tree on x86_64 Linux "
                                f"without installing the pinned Swift ({SETUP_SWIFT} with "
                                f"swift-version '{pin}'), so it builds with the image's own")
            if WINDOWS_SWIFT_INSTALL in text and WINDOWS_SDK_RECIPE not in text:
                problems.append(f"{path.name}:{line} job '{job}' installs Swift on Windows without "
                                f"`{WINDOWS_SDK_RECIPE}`, so Swift {pin} cannot import the C "
                                "runtime against Windows SDK 10.0.26100")
            if (ARM_LINUX_RUNNER.search(text) and BUILDS_THE_TREE.search(text)
                    and SWIFT_INSTALL_RECIPE not in text):
                problems.append(f"{path.name}:{line} job '{job}' builds the tree on arm64 Linux "
                                f"without `{SWIFT_INSTALL_RECIPE}`, so it builds with the image's "
                                f"own Swift rather than {pin}")
    return problems


# --- The build tree reaches the jobs that test it -----------------------------------------------
#
# MEASURED BEFORE IT WAS RULED. On windows-x86_64 the `test` leg took 59 of its 60 minutes in run
# 37730586551: the build job's tree had been evicted from the repository cache — every push wrote
# a new multi-gigabyte entry for each of a dozen jobs into a cache GitHub caps at 10 GB — so the leg
# rebuilt the engine from nothing, and even with an exact hit it recompiled every engine target,
# because a fresh checkout dates each source after each object. The structure that fixes both: the
# build job packs its tree as an artefact of the run, and a job that needs the build unpacks it at
# the commit it was built from, after anything it rebuilds from an older cache.
BUILD_JOB = "build"
PACK = "just ci-build-tree-pack"
UNPACK = "just ci-build-tree-unpack"
#: A download of the tree can end short and pass (nightly runs 40059896233, 40159825948 and
#: 40266516833 lost ten jobs to it), so a job checks what arrived and downloads it again when it is
#: not what the build job packed, before it unpacks.
VERIFY = "just ci-build-tree-verify"
#: And fetches it again by another transport: a second `actions/download-artifact` ended short too.
FETCH = "just ci-build-tree-fetch"
TREE_ARTEFACT = "build-tree-"
#: A hosted runner can start with too little free disk for the archive and the tree it expands to,
#: held at once while it unpacks: on 2026-11-03 about one hosted ubuntu job in seven died with `No
#: space left on device` there, and the crash took the job's log with it. So a job that unpacks on a
#: hosted runner frees the image's unused SDKs first.
FREE_DISK = "just ci-free-disk"
RUNS_ON = re.compile(r"^    runs-on:\s*(?P<runner>.+?)\s*$")
STEP_START = re.compile(r"^      - ")
NEEDS_KEY = re.compile(r"^    needs:\s*(?P<inline>.*?)\s*$")
CACHE_ACTION = re.compile(r"uses:\s*actions/cache(?:/restore)?@")
EDITOR_BUILD = re.compile(r"\bjust build-editor(?![\w-])")


def _steps(body: list[str]) -> list[str]:
    """Each step of a job, as its lines joined, comments dropped."""
    steps: list[list[str]] = []
    inside = False
    for line in body:
        if re.match(r"^    \S", line):
            inside = line.strip() == "steps:"
            continue
        if not inside or line.lstrip().startswith("#"):
            continue
        if STEP_START.match(line):
            steps.append([])
        if steps:
            steps[-1].append(line)
    return ["\n".join(step) for step in steps]


def _needs(body: list[str]) -> set[str]:
    """The jobs a job's `needs:` names, inline or as a block list."""
    for index, line in enumerate(body):
        match = NEEDS_KEY.match(line)
        if not match:
            continue
        inline = match.group("inline")
        if inline:
            return {name.strip() for name in inline.strip("[]").split(",") if name.strip()}
        names = set()
        for entry in body[index + 1:]:
            item = re.match(r"^      -\s*(\S+)\s*$", entry)
            if not item:
                break
            names.add(item.group(1))
        return names
    return set()


def _first(steps: list[str], predicate) -> int:
    return next((index for index, step in enumerate(steps) if predicate(step)), -1)


def _hosted(body: list[str]) -> bool:
    """Whether a job runs on a GitHub-hosted runner, where `ci-free-disk` may delete the image's
    SDKs. A self-hosted machine is somebody's own, and the recipe must never run there."""
    for line in body:
        match = RUNS_ON.match(line)
        if match:
            return "self-hosted" not in match.group("runner")
    return True


def build_tree_handoff(root: pathlib.Path, workflows: list[pathlib.Path]) -> list[str]:
    """The build job hands its tree on as an artefact, and nothing that needs it rebuilds it."""
    problems: list[str] = []
    for path in workflows:
        jobs = _job_blocks(path)
        if BUILD_JOB not in jobs:
            continue
        build_line, build_body = jobs[BUILD_JOB]
        steps = _steps(build_body)
        built = _first(steps, lambda step: "just build-engine" in step)
        packed = _first(steps, lambda step: PACK in step)
        uploaded = _first(steps, lambda step: "actions/upload-artifact" in step
                          and TREE_ARTEFACT in step)
        if built >= 0 and not built < packed < uploaded:
            problems.append(f"{path.name}:{build_line} job '{BUILD_JOB}' does not run `{PACK}` "
                            f"after its build and upload the `{TREE_ARTEFACT}<label>` artefact, so "
                            "the jobs that test the build must rebuild it")
        for job, (line, body) in jobs.items():
            steps = _steps(body)
            cached = [index for index, step in enumerate(steps)
                      if CACHE_ACTION.search(step) and "build/dev" in step]
            if BUILD_JOB in _needs(body) and cached:
                problems.append(f"{path.name}:{line} job '{job}' needs '{BUILD_JOB}' and restores "
                                "build/dev from the cache, which is evicted under load and is "
                                "rebuilt in full even on a hit; unpack the build job's "
                                f"`{TREE_ARTEFACT}` artefact with `{UNPACK}` instead")
            unpacked = _first(steps, lambda step: UNPACK in step)
            if job == "test" and BUILD_JOB in _needs(body) and unpacked < 0:
                problems.append(f"{path.name}:{line} job 'test' does not run `{UNPACK}`, so it "
                                "tests a tree it rebuilt rather than the one the build job built")
            if unpacked < 0:
                continue
            downloaded = _first(steps, lambda step: "actions/download-artifact" in step
                                and TREE_ARTEFACT in step)
            if not 0 <= downloaded < unpacked:
                problems.append(f"{path.name}:{line} job '{job}' runs `{UNPACK}` without first "
                                f"downloading a `{TREE_ARTEFACT}` artefact")
            freed = _first(steps, lambda step: FREE_DISK in step)
            if _hosted(body) and not 0 <= freed < downloaded:
                problems.append(f"{path.name}:{line} job '{job}' downloads and unpacks the tree on "
                                f"a hosted runner without `{FREE_DISK}` before the download, so a "
                                "runner that starts with less free disk dies part way through the "
                                "unpack")
            verified = _first(steps, lambda step: VERIFY in step)
            again = [index for index, step in enumerate(steps)
                     if verified < index < unpacked and FETCH in step]
            if not (downloaded < verified < unpacked and again):
                problems.append(f"{path.name}:{line} job '{job}' unpacks the tree without "
                                f"`{VERIFY}` after its download and `{FETCH}` after that, "
                                "so a download that ended short fails the job instead of being "
                                "fetched again")
            late = [index for index, step in enumerate(steps)
                    if index > unpacked and (CACHE_ACTION.search(step)
                                             or EDITOR_BUILD.search(step))]
            if late:
                problems.append(f"{path.name}:{line} job '{job}' restores a cache or builds the "
                                f"editor after `{UNPACK}`, which dates the sources back: whatever "
                                "that cache held from an older commit would then look current")
    return problems


# --- Every hosted job that builds frees the disk first ------------------------------------------
#
# MEASURED BEFORE IT WAS RULED. Nightly run 41858296638 lost `profiles` and `m8b:feature-options-off`
# to `No space left on device`; the rule above covered only the jobs that unpack the build job's
# tree, and a job that compiles a tree of its own fills the same disk. So every job on a hosted
# runner that builds, tests, packages or unpacks a tree, or runs the ledger, frees the image's SDKs
# before the first step that does. A job that only reads files (the specification check, the
# ledger's merge, the cross-leg comparison of digest files) needs no tree and is not held to it.
BUILDS = re.compile(
    r"\bjust (?:build-engine|build-editor(?!-toolchain)[\w-]*|test-(?!determinism --compare-legs)"
    r"[\w-]+|package|roadmap-milestone|ci-build-tree-unpack|ci-ledger-rows-unpack|quality-lint"
    r"|quality-identity|generate-[\w-]+|run-[\w-]+)\b"
    r"|\bmatrix\.py build\b")


#: The ledger's quiet-host criteria fail on a hosted runner whose crash reporter is live: apport
#: took up to three of four cores outside the suite's session (probe run 48100607207).
QUIET_RUNNER = "just ci-quiet-runner"


def _maybe_linux(body: list[str]) -> bool:
    """Whether a job may run on Linux, the one system `ci-free-disk` frees: an `ubuntu-*` runner,
    or a runner a matrix chooses."""
    for line in body:
        match = RUNS_ON.match(line)
        if match:
            runner = match.group("runner")
            return "ubuntu" in runner or "${{" in runner
    return True


def free_disk_before_build(root: pathlib.Path, workflows: list[pathlib.Path]) -> list[str]:
    """Every hosted job that builds or unpacks runs `just ci-free-disk` before it does."""
    problems: list[str] = []
    for path in workflows:
        for job, (line, body) in _job_blocks(path).items():
            if not (_hosted(body) and _maybe_linux(body)):
                continue
            steps = _steps(body)
            built = _first(steps, lambda step: BUILDS.search(step) is not None)
            if built < 0:
                continue
            freed = _first(steps, lambda step: FREE_DISK in step)
            if not 0 <= freed < built:
                culprit = BUILDS.search(steps[built]).group(0)
                problems.append(f"{path.name}:{line} job '{job}' runs `{culprit}` on a hosted "
                                f"runner without `{FREE_DISK}` before it, so a runner image that "
                                "starts with less free disk fails the job part way through")
            ledger = _first(steps, lambda step: "just roadmap-milestone" in step)
            quieted = _first(steps, lambda step: QUIET_RUNNER in step)
            if ledger >= 0 and not 0 <= quieted < ledger:
                problems.append(f"{path.name}:{line} job '{job}' runs the ledger on a hosted "
                                f"runner without `{QUIET_RUNNER}` before it, so the image's crash "
                                "reporter fails every quiet-host criterion as `host too busy`")
    return problems


# --- The nightly ledger runs in shards, and one job merges them ----------------------------------
#
# MEASURED BEFORE IT WAS RULED. The full ledger in ONE hosted job never finished: GitHub cancels a
# hosted job at six hours, and run 38687291984 had reached 134 of 484 criteria when it did. So the
# ledger runs as `--shard i/n` in a matrix of n jobs, and `just roadmap-merge` turns their records
# into one verdict. Each part of that structure can be lost in one line, and every loss but one reads
# GREEN: a shard dropped from the matrix is a set of criteria nobody evaluates, a merge that does not
# run when a shard failed is a skipped job (scored SUCCESS), a count that differs between the matrix
# and the merge is records the merge refuses or shards it never waits for. This rule holds the shape.
LEDGER = re.compile(r"\bjust roadmap-milestone (?P<id>[a-z0-9]+)(?P<rest>[^\n]*)")
SHARD_ARGUMENT = re.compile(r"--shard \$\{\{\s*matrix\.shard\s*\}\}/(?P<count>\d+)(?:\s|$)")
PLATFORM_ARGUMENT = re.compile(
    r"--shard \$\{\{\s*matrix\.platform\s*\}\}/(?P<count>\d+)(?:\s|$)")
PLATFORM_ENTRY = re.compile(r"^\s+-\s*\{[^}]*\bplatform:\s*(?P<platform>[a-z]+)")
MERGE = re.compile(r"\bjust roadmap-merge (?P<id>[a-z0-9]+)(?P<rest>[^\n]*)")
MERGE_COUNT = re.compile(r"--shards (?P<count>\d+)(?:\s|$)")
SHARD_MATRIX = re.compile(r"^\s+shard:\s*\[(?P<values>[^\]]*)\]\s*$")
TIMEOUT_KEY = re.compile(r"^    timeout-minutes:\s*(?P<minutes>\d+)\s*$")
IF_KEY = re.compile(r"^    if:\s*(?P<condition>.+?)\s*$")
#: GitHub cancels a job on a hosted runner at 360 minutes. A shard must stop itself first, so that
#: its overrun is this job's report rather than the platform's cancellation.
HOSTED_JOB_LIMIT_MINUTES = 360


def _ledger_runs(body: list[str]) -> list[re.Match]:
    text = "\n".join(line for line in body if not line.lstrip().startswith("#"))
    return [match for match in LEDGER.finditer(text)
            if "--list" not in match.group("rest") and "--incremental" not in match.group("rest")]


def _job_key(body: list[str], pattern: re.Pattern) -> re.Match | None:
    return next((match for match in map(pattern.match, body) if match), None)


def _common_shard_problems(where: str, body: list[str], run: re.Match) -> list[str]:
    """What every shard job owes the merge, Linux or another system's."""
    problems: list[str] = []
    if "--shard-record" not in run.group("rest"):
        problems.append(f"{where} writes no `--shard-record`, so the merge has nothing to read")
    if not any(re.search(r"^\s+fail-fast:\s*false\s*$", entry) for entry in body):
        problems.append(f"{where} does not set `fail-fast: false`: one red shard would cancel the "
                        "rest, and their findings with them")
    timeout = _job_key(body, TIMEOUT_KEY)
    if timeout is None or int(timeout.group("minutes")) >= HOSTED_JOB_LIMIT_MINUTES:
        problems.append(f"{where} sets no `timeout-minutes` under the hosted job limit of "
                        f"{HOSTED_JOB_LIMIT_MINUTES}: a shard that overruns must be reported by "
                        "the job, not cancelled by the platform")
    uploads = [step for step in _steps(body) if "actions/upload-artifact" in step]
    if not any(re.search(r"if:\s*always\(\)", step) for step in uploads):
        problems.append(f"{where} does not upload its record under `if: always()`: a red shard's "
                        "record is the evidence the merge reads")
    return problems


def pinned_platforms(root: pathlib.Path) -> set[str]:
    """The systems tools/roadmap/shard-platforms.toml pins a criterion to."""
    table = root / "tools" / "roadmap" / "shard-platforms.toml"
    if not table.exists():
        return set()
    return set(tomllib.loads(table.read_text(encoding="utf-8")).get("runner", {}).values())


def _platform_job_problems(root: pathlib.Path, where: str, body: list[str],
                           run: re.Match) -> list[str]:
    problems = _common_shard_problems(where, body, run)
    declared = {match.group("platform") for match in map(PLATFORM_ENTRY.match, body) if match}
    wanted = pinned_platforms(root)
    if declared != wanted:
        problems.append(f"{where} runs the platform shards {sorted(declared)} and "
                        f"tools/roadmap/shard-platforms.toml pins criteria to {sorted(wanted)}: a "
                        "pinned system with no job is a set of criteria no job evaluates")
    return problems


def _shard_job_problems(path: pathlib.Path, job: str, line: int, body: list[str],
                        run: re.Match) -> tuple[list[str], int | None]:
    """The shard job's own shape; returns the problems and the count it declares."""
    problems: list[str] = []
    where = f"{path.name}:{line} job '{job}'"
    argument = SHARD_ARGUMENT.search(run.group("rest"))
    if argument is None:
        return [f"{where} runs `just roadmap-milestone {run.group('id')}` unsharded: the full "
                "ledger does not finish inside one hosted job (run 38687291984 reached 134 of 484 "
                "criteria in six hours). Run it as `--shard ${{ matrix.shard }}/<n>` over a matrix "
                "of shards, and merge them with `just roadmap-merge`"], None
    count = int(argument.group("count"))
    matrix = _job_key(body, SHARD_MATRIX)
    values = ([value.strip() for value in matrix.group("values").split(",") if value.strip()]
              if matrix else [])
    if values != [str(index) for index in range(1, count + 1)]:
        problems.append(f"{where} runs shard i of {count} and its matrix lists "
                        f"`shard: [{', '.join(values)}]`, not 1..{count}: a shard absent from the "
                        "matrix is a set of criteria no job evaluates")
    problems.extend(_common_shard_problems(where, body, run))
    return problems, count


def ledger_shards(root: pathlib.Path, workflows: list[pathlib.Path]) -> list[str]:
    """The full ledger runs only as a matrix of shards, and a merge waits for every one of them."""
    problems: list[str] = []
    for path in workflows:
        jobs = _job_blocks(path)
        platform_jobs: list[tuple[str, int]] = []
        linux_jobs: list[tuple[str, re.Match, int]] = []
        for job, (line, body) in jobs.items():
            for run in _ledger_runs(body):
                platform = PLATFORM_ARGUMENT.search(run.group("rest"))
                if platform is not None:
                    where = f"{path.name}:{line} job '{job}'"
                    problems.extend(_platform_job_problems(root, where, body, run))
                    platform_jobs.append((job, int(platform.group("count"))))
                    continue
                found, count = _shard_job_problems(path, job, line, body, run)
                problems.extend(found)
                if count is not None:
                    linux_jobs.append((job, run, count))
        for job, run, count in linux_jobs:
            problems.extend(_merge_problems(path, job, jobs, run, count))
            problems.extend(_platform_coverage(root, path, job, jobs, run, count, platform_jobs))
    return problems


def _platform_coverage(root: pathlib.Path, path: pathlib.Path, job: str, jobs, run: re.Match,
                       count: int, platform_jobs: list[tuple[str, int]]) -> list[str]:
    """The pinned systems' shards exist, count the same run, and the merge waits for them."""
    if not pinned_platforms(root):
        return []
    if not platform_jobs:
        return [f"{path.name}: tools/roadmap/shard-platforms.toml pins criteria to another system "
                f"and no job runs `just roadmap-milestone {run.group('id')} --shard "
                "${{ matrix.platform }}/<n>`, so those criteria are evaluated by nobody"]
    problems = []
    for name, platform_count in platform_jobs:
        if platform_count != count:
            problems.append(f"{path.name}: job '{name}' runs platform shards of {platform_count} "
                            f"and job '{job}' runs {count}: the merge refuses one or the other")
        for merger, (line, body) in jobs.items():
            text = "\n".join(entry for entry in body if not entry.lstrip().startswith("#"))
            if MERGE.search(text) and name not in _needs(body):
                problems.append(f"{path.name}:{line} job '{merger}' does not `needs: {name}`, so "
                                "it can merge before the platform shards have reported")
    return problems


def _merge_problems(path: pathlib.Path, shard_job: str, jobs, run: re.Match,
                    count: int) -> list[str]:
    """Some job merges THIS ledger's shards: same id, same count, same --ci, and it always runs."""
    merges = [(name, line, body, match) for name, (line, body) in jobs.items()
              for match in MERGE.finditer("\n".join(entry for entry in body
                                                    if not entry.lstrip().startswith("#")))
              if match.group("id") == run.group("id")]
    if not merges:
        return [f"{path.name}: job '{shard_job}' runs ledger shards and no job runs `just "
                f"roadmap-merge {run.group('id')}`, so no job ever sees all of them"]
    problems: list[str] = []
    for name, line, body, merge in merges:
        where = f"{path.name}:{line} job '{name}'"
        merged = MERGE_COUNT.search(merge.group("rest"))
        if merged is None or int(merged.group("count")) != count:
            problems.append(f"{where} merges `--shards {merged.group('count') if merged else '?'}` "
                            f"and job '{shard_job}' runs {count}: the merge would refuse every "
                            "record or stop waiting for shards it was never told about")
        if ("--ci" in run.group("rest").split()) != ("--ci" in merge.group("rest").split()):
            problems.append(f"{where} and job '{shard_job}' disagree about `--ci`")
        if shard_job not in _needs(body):
            problems.append(f"{where} does not `needs: {shard_job}`, so it can merge before the "
                            "shards have reported")
        condition = _job_key(body, IF_KEY)
        if condition is None or "always()" not in condition.group("condition"):
            problems.append(f"{where} does not run under `always()`: when a shard fails or times "
                            "out it would be SKIPPED, and a skipped job is scored SUCCESS — the "
                            "one night the verdict matters")
        if not any("actions/download-artifact" in step for step in _steps(body)):
            problems.append(f"{where} downloads no shard records")
    return problems


# The documented Linux dependency set, and the check M9's closing gate had to write.
#
# SIXTY-THREE CI RUNS, NOT ONE OF THEM GREEN, AND THE CAUSE WAS FOUR PACKAGES. Every Linux job in
# ci.yml died at CONFIGURE — "Couldn't find dependency package for XCURSOR" — because the workflow
# installed `libx11-dev libxext-dev libwayland-dev libxkbcommon-dev` while README.md's own "System
# libraries SDL3 builds against" list, the one a human runs on a fresh clone, also names
# `libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev`. `cmake/dependencies.cmake` says which X11
# extensions the engine keeps on and why; SDL3 refuses to configure when one of them has no header.
#
# So the invariant is: THE RUNNER GETS WHAT THE DEVELOPER IS TOLD TO INSTALL. Compared over the X11
# packages only, which are the ones SDL3 turns into a hard configure failure — an audio or IME
# package that is missing degrades a feature, an X11 one stops the build.
README_APT = re.compile(r"^sudo apt(?:-get)? install -y (?P<packages>.+?)$", re.MULTILINE)
X11_PACKAGE = re.compile(r"^libx[a-z0-9.-]*-dev$")
# Where the Linux build prerequisites live: README.md until it was condensed, then the build guide.
BUILD_GUIDE = "docs/guides/building.md"
# The one paragraph of the build guide this compares against. Named by its own comment rather than by
# position, so that inserting a section above it does not silently change what is checked — and so
# that the Swift toolchain's apt line, which also installs a `libx*-dev` (libxml2-dev, which has
# nothing to do with X11), is not mistaken for it.
README_SECTION = "# System libraries SDL3 builds against"


def _packages(text: str) -> set[str]:
    """Every package named by an apt install line, continuations included."""
    found: set[str] = set()
    for line in text.replace("\\\n", " ").splitlines():
        match = README_APT.match(line.strip())
        if match:
            found.update(match.group("packages").split())
    return found


def documented_dependencies(root: pathlib.Path) -> set[str]:
    """The X11 development packages the build guide tells a Linux developer to install."""
    readme = root / BUILD_GUIDE
    if not readme.exists():
        return set()
    text = readme.read_text(encoding="utf-8")
    _, marker, rest = text.partition(README_SECTION)
    if not marker:
        return set()
    section = rest.split("```", 1)[0]
    return {p for p in _packages(section) if X11_PACKAGE.match(p)}


def system_dependencies(root: pathlib.Path, workflows: list[pathlib.Path]) -> list[str]:
    """Every Linux job installs the documented X11 set, or the difference is named here."""
    documented = documented_dependencies(root)
    if not documented:
        return [f"{BUILD_GUIDE} documents no X11 development packages, so the workflows cannot "
                "be checked against it"]

    problems = []
    for path in workflows:
        for command in commands_in(path):
            if "apt-get install" not in command.text and "apt install" not in command.text:
                continue
            installed = _packages(command.text)
            if not any(X11_PACKAGE.match(package) for package in installed):
                continue  # a step installing something else entirely, such as libclang
            missing = sorted(documented - installed)
            if missing:
                problems.append(
                    f"{path.name}:{command.line} installs {len(installed)} package(s) and omits "
                    f"{', '.join(missing)}, which {BUILD_GUIDE} names as a system library SDL3 builds "
                    "against. Every Linux job failed at the SDL3 configure for exactly this reason "
                    "from M0 to M9"
                )
    return problems


# --- The check's own negative fixtures -------------------------------------------------------------
#
# A gate that has never been seen to fire is a gate nobody should trust. Each case below is a
# workflow step that must be rejected, and the last is one that must not be, so that a rule which
# stopped firing fails here rather than passing everything.
SELFTEST_CASES = (
    ("- run: cmake --build build/dev", "runs cmake directly"),
    ("- run: ctest --test-dir build/dev", "runs ctest directly"),
    ("- run: clang-tidy -p build/dev src/core/base/src/error.cpp", "runs clang-tidy directly"),
    ("- run: openspec validate --specs --strict", "runs openspec directly"),
    ("- run: ./scripts/build.sh", "is neither a recipe nor a tool install"),
    ("- run: python3 samples/05b-editor-window/test_mcp_window.py",
     "is neither a recipe nor a tool install"),
    ("- run: just build-engine && ninja -C build/dev", "runs ninja directly"),
    ("- run: just build-everything", "invokes recipe 'build-everything', which does not exist"),
    ("- run: |\n          sudo apt-get update\n          sudo apt-get install -y ninja-build",
     "updates the apt index directly"),
    ("- run: sudo apt update", "updates the apt index directly"),
)

SELFTEST_LEGAL = (
    "- run: just build-all",
    "- run: just quality-editor-mcp-client",
    "- run: npm install -g @fission-ai/openspec",
    "- run: |\n          just ci-apt-update\n          sudo apt-get install -y ninja-build",
)


def declared_gate_command(root: pathlib.Path) -> str:
    """One permanent gate's command, so the fixtures below name a gate this tree really declares."""
    declaration = root / "tools" / "roadmap" / "gates.toml"
    if not declaration.exists():
        return ""
    for gate in tomllib.loads(declaration.read_text(encoding="utf-8")).get("gate", []):
        if gate.get("class") == "permanent" and gate.get("runs"):
            return str(gate["runs"][0]).strip()
    return ""


def selftest(root: pathlib.Path) -> int:
    """Run the rules over deliberately bad steps, and over legal ones."""
    recipes = known_recipes(root)
    failed = 0
    with tempfile.TemporaryDirectory() as directory:
        scratch = pathlib.Path(directory) / "case.yml"

        def violations_of(step: str) -> list[Violation]:
            scratch.write_text(f"jobs:\n  case:\n    steps:\n      {step}\n", encoding="utf-8")
            found: list[Violation] = []
            for command in commands_in(scratch):
                for segment in SEPARATORS.split(command.text):
                    found.extend(check_segment(scratch, command, segment, recipes))
            return found

        for step, expected in SELFTEST_CASES:
            found = violations_of(step)
            if any(expected in violation.message for violation in found):
                print(f"ok   rejected: {step.strip()}")
            else:
                failed += 1
                messages = [violation.message for violation in found] or ["nothing"]
                print(f"fail {step.strip()}\n       expected {expected!r}, got {messages}",
                      file=sys.stderr)

        for step in SELFTEST_LEGAL:
            found = violations_of(step)
            if found:
                failed += 1
                print(f"fail accepted step was rejected: {step.strip()}\n"
                      f"       {[violation.message for violation in found]}", file=sys.stderr)
            else:
                print(f"ok   accepted: {step.splitlines()[0].strip()}")

        # The pin's own negative fixtures. A workflow that installs the wrong version, and one that
        # runs a gate needing the pinned tooling without installing it, must both be rejected; the
        # correct one must not be.
        pin = pinned_version(root) or "0.0.0"
        pin_cases = (
            (
                f"run: |\n          pip install clang-format==1.2.3 clang-tidy=={pin}\n"
                f"      - run: just quality-lint",
                "but the justfile pins",
            ),
            ("run: just quality-lint", "without installing the pinned LLVM tooling"),
        )
        for step, expected in pin_cases:
            scratch.write_text(
                f"jobs:\n  case:\n    steps:\n      - {step}\n", encoding="utf-8"
            )
            found = pin_drift(root, [scratch])
            if any(expected in problem for problem in found):
                print(f"ok   rejected: {expected}")
            else:
                failed += 1
                print(f"fail expected {expected!r}, got {found or ['nothing']}", file=sys.stderr)

        # The Swift pin's negative fixtures: a step installing another version, and an x86_64 Linux
        # job that builds the tree with no step at all, must both be rejected; the pinned one not.
        swift_pin = swift_pinned_version(root) or "0.0.0"
        install = ("      - uses: swift-actions/setup-swift@v2\n        with:\n"
                   "          swift-version: '{version}'\n")
        swift_cases = (
            (install.format(version="6.4"), "but the justfile pins", True),
            ("", "without installing the pinned Swift", True),
            (install.format(version=swift_pin), "", False),
        )
        for steps, expected, rejected in swift_cases:
            scratch.write_text(
                "jobs:\n  case:\n    runs-on: ubuntu-24.04\n    steps:\n"
                f"{steps}      - run: just test-unit -R ecs\n",
                encoding="utf-8",
            )
            found = swift_drift(root, [scratch])
            if rejected and any(expected in problem for problem in found):
                print(f"ok   rejected: {expected}")
            elif not rejected and not found:
                print("ok   accepted: a Linux job that installs the pinned Swift")
            else:
                failed += 1
                print(f"fail Swift pin case {expected or 'accepted'!r}, got "
                      f"{found or ['nothing']}", file=sys.stderr)

        # The other two installs: an arm64 Linux job that builds the tree with the image's Swift,
        # and compnerd/gha-setup-swift naming another version in either of its spellings.
        windows = ("      - uses: compnerd/gha-setup-swift@v0.5.1\n        with:\n"
                   "          swift-version: swift-{version}-release\n"
                   "          swift-build: {build}-RELEASE\n"
                   "      - run: just ci-swift-windows-sdk\n")
        windows_bare = ("      - uses: compnerd/gha-setup-swift@v0.5.1\n        with:\n"
                        "          swift-version: swift-{version}-release\n"
                        "          swift-build: {build}-RELEASE\n")
        other_cases = (
            ("ubuntu-24.04-arm", "", "without `just ci-swift-install`", True),
            ("ubuntu-24.04-arm", "      - run: just ci-swift-install\n", "", False),
            ("windows-2022", windows.format(version="6.4.3", build=swift_pin),
             "installs Swift 6.4.3", True),
            ("windows-2022", windows.format(version=swift_pin, build="6.4.3"),
             "installs Swift 6.4.3", True),
            ("windows-2022", windows.format(version=swift_pin, build=swift_pin), "", False),
            ("windows-2022", windows_bare.format(version=swift_pin, build=swift_pin),
             "without `just ci-swift-windows-sdk`", True),
            ("windows-2022", windows.format(version=swift_pin, build=swift_pin)
             + "          update-sdk-modules: true\n", "update-sdk-modules: true", True),
            ("windows-2022", windows.format(version=swift_pin, build=swift_pin)
             + "          update-sdk-modules: false\n", "", False),
        )
        for runner, steps, expected, rejected in other_cases:
            scratch.write_text(
                f"jobs:\n  case:\n    runs-on: {runner}\n    steps:\n"
                f"{steps}      - run: just test-unit -R ecs\n",
                encoding="utf-8",
            )
            found = swift_drift(root, [scratch])
            if rejected and any(expected in problem for problem in found):
                print(f"ok   rejected: {expected}")
            elif not rejected and not found:
                print(f"ok   accepted: a {runner} job that installs the pinned Swift")
            else:
                failed += 1
                print(f"fail Swift pin case {runner} {expected or 'accepted'!r}, got "
                      f"{found or ['nothing']}", file=sys.stderr)

        scratch.write_text(
            "jobs:\n  case:\n    steps:\n"
            f"      - run: pip install clang-format=={pin} clang-tidy=={pin}\n"
            "      - run: just quality-lint\n",
            encoding="utf-8",
        )
        found = pin_drift(root, [scratch])
        if found:
            failed += 1
            print(f"fail accepted workflow was rejected: {found}", file=sys.stderr)
        else:
            print("ok   accepted: a job that installs the pinned tooling before the gate")

        # The OpenSpec pin's fixtures: an unpinned install, `@latest` and another version are drift;
        # the pinned one is not.
        openspec_pin = openspec_pinned_version(root) or "0.0.0"
        for install, expected in (
            ("npm install -g @fission-ai/openspec", "unpinned"),
            ("npm install -g @fission-ai/openspec@latest", "openspec@latest, but"),
            ("npm install -g @fission-ai/openspec@0.0.1", "openspec@0.0.1, but"),
            (f"npm install -g @fission-ai/openspec@{openspec_pin}", None),
        ):
            scratch.write_text(
                f"jobs:\n  case:\n    steps:\n      - run: {install}\n", encoding="utf-8"
            )
            found = openspec_drift(root, [scratch])
            if expected is None and not found:
                print(f"ok   accepted: {install}")
            elif expected is not None and any(expected in problem for problem in found):
                print(f"ok   rejected: {install}")
            else:
                failed += 1
                print(f"fail {install}: expected {expected or 'no problem'!r}, "
                      f"got {found or ['nothing']}", file=sys.stderr)

        # --- M9's OWN NEGATIVE FIXTURE ------------------------------------------------------------
        #
        # THE DEFECT, RESTORED: a Linux step that installs a subset of the documented X11 set. That
        # was this repository's actual state from M0 to M9 — sixty-three continuous-integration
        # runs, not one green, every Linux leg dead at an SDL3 configure asking for XCURSOR.
        documented = sorted(documented_dependencies(root))
        if len(documented) < 2:
            failed += 1
            print(f"fail {BUILD_GUIDE} documents fewer than two X11 packages to check against",
                  file=sys.stderr)
        else:
            scratch.write_text(
                "jobs:\n  case:\n    steps:\n"
                f"      - run: sudo apt-get install -y ninja-build {documented[0]}\n",
                encoding="utf-8",
            )
            found = system_dependencies(root, [scratch])
            if any(f"{BUILD_GUIDE} names as a system library" in problem for problem in found):
                print(f"ok   rejected: a Linux job installing 1 of {len(documented)} documented "
                      "X11 packages")
            else:
                failed += 1
                print(f"fail a short package list was accepted: {found or ['nothing']}",
                      file=sys.stderr)

            scratch.write_text(
                "jobs:\n  case:\n    steps:\n"
                f"      - run: sudo apt-get install -y ninja-build {' '.join(documented)}\n",
                encoding="utf-8",
            )
            found = system_dependencies(root, [scratch])
            if found:
                failed += 1
                print(f"fail the documented list itself was rejected: {found}", file=sys.stderr)
            else:
                print("ok   accepted: a Linux job installing every documented X11 package")

        # --- M6 TASK 10.9's OWN NEGATIVE FIXTURE -------------------------------------------------
        #
        # THE DEFECT, RESTORED: a workflow that runs every permanent gate and no milestone ledger.
        # That was this repository's actual state from M0 to M6 — seven green milestone gates and no
        # job that evaluated one — and it passed this check, because the check skipped any gate whose
        # class was not `permanent`. It must not pass now.
        gate_set = tomllib.loads(
            (root / "tools" / "roadmap" / "gates.toml").read_text(encoding="utf-8")
        ).get("gate", [])
        permanent_commands = [
            command
            for gate in gate_set
            if gate.get("class") == "permanent"
            for command in gate.get("runs", [])
        ]
        newest_green = [
            gate.get("milestone", "")
            for gate in gate_set
            if gate.get("class") == "milestone" and gate.get("state") == "green"
        ]
        ladder = _ladder(root)
        newest = max(newest_green, key=lambda name: _rung(ladder, name), default="")

        def coverage_of(commands: list[str]) -> list[str]:
            body = "".join(f"      - run: {command}\n" for command in commands)
            scratch.write_text(f"jobs:\n  case:\n    steps:\n{body}", encoding="utf-8")
            return gate_coverage(root, [scratch])

        if newest:
            gaps = coverage_of(permanent_commands)
            if any("closed milestone gate" in gap for gap in gaps):
                print("ok   rejected: every permanent gate run and no milestone ledger evaluated")
            else:
                failed += 1
                print("fail a workflow that evaluates no closed milestone's criteria was accepted",
                      file=sys.stderr)

            gaps = coverage_of([*permanent_commands, f"just roadmap-milestone {newest} --ci"])
            if gaps:
                failed += 1
                print(f"fail the newest closed milestone's ledger did not cover the ones below it: "
                      f"{gaps}", file=sys.stderr)
            else:
                print(f"ok   accepted: one job running `just roadmap-milestone {newest}` covers "
                      f"every green milestone gate, because a ledger is flat")
        else:
            failed += 1
            print("fail no milestone gate is green, so the coverage rule cannot be tested",
                  file=sys.stderr)

        # --- THE LIVENESS RULE'S OWN NEGATIVE FIXTURES ---------------------------------------------
        #
        # THE TWO DEFECTS, RESTORED. Each was shipped here once, on the cross-leg jobs, and each left
        # its criteria GREEN: a gate job that never runs, and a gate job whose failure is forgiven.
        # The fifth case is the shape this repository's own `milestone` job now has — nightly and on
        # demand, scheduled by a `schedule:` the file declares — and it must NOT be rejected, or the
        # rule would forbid the cadence it exists to make safe.
        gate = declared_gate_command(root) or "just quality-layers"
        live_cases = (
            (
                f"on:\n  push:\n\njobs:\n  gate:\n    if: false\n    runs-on: ubuntu-24.04\n"
                f"    steps:\n      - run: {gate}\n",
                "NONE of the",
                "a gate job that can never be scheduled",
            ),
            (
                f"on:\n  push:\n\njobs:\n  gate:\n"
                f"    if: github.event_name == 'schedule'\n    runs-on: ubuntu-24.04\n"
                f"    steps:\n      - run: {gate}\n",
                "NONE of the",
                "a nightly gate job in a workflow that declares no schedule",
            ),
            (
                f"on:\n  push:\n\njobs:\n  gate:\n"
                f"    if: fromJSON('true')\n    runs-on: ubuntu-24.04\n"
                f"    steps:\n      - run: {gate}\n",
                "cannot evaluate",
                "a gate job behind a condition nobody can read that is not a deployment fact",
            ),
            (
                f"on:\n  push:\n\njobs:\n  gate:\n    continue-on-error: true\n"
                f"    runs-on: ubuntu-24.04\n    steps:\n      - run: {gate}\n",
                "continue-on-error",
                "a gate job allowed to fail without failing the run",
            ),
            (
                f"on:\n  push:\n\njobs:\n  upstream:\n    if: false\n    runs-on: ubuntu-24.04\n"
                f"    steps:\n      - run: just env-doctor\n"
                f"  gate:\n    needs: upstream\n    runs-on: ubuntu-24.04\n"
                f"    steps:\n      - run: {gate}\n",
                "NONE of the",
                "a gate job whose `needs:` can never be scheduled",
            ),
        )
        for document, expected, description in live_cases:
            scratch.write_text(document, encoding="utf-8")
            found = gate_jobs_are_live(root, [scratch])
            if any(expected in problem for problem in found):
                print(f"ok   rejected: {description}")
            else:
                failed += 1
                print(f"fail {description} was accepted: {found or ['nothing']}", file=sys.stderr)

        scratch.write_text(
            "on:\n  schedule:\n    - cron: '41 3 * * *'\n  workflow_dispatch:\n\n"
            "jobs:\n  gate:\n"
            "    if: github.event_name == 'schedule' || github.event_name == 'workflow_dispatch'\n"
            "    runs-on: ubuntu-24.04\n"
            f"    steps:\n      - run: {gate}\n",
            encoding="utf-8",
        )
        found = gate_jobs_are_live(root, [scratch])
        if found:
            failed += 1
            print(f"fail a nightly gate job on a declared schedule was rejected: {found}",
                  file=sys.stderr)
        else:
            print("ok   accepted: a gate job that runs nightly and on demand, on triggers the "
                  "workflow declares")

        # AND THE NAMED EXCEPTION, exercised rather than asserted: a gate job guarded by a repository
        # variable is a question about the configuration, not dead code in this file. This is
        # `editor-window`'s shape, and without this case the exemption would be a branch nobody runs.
        scratch.write_text(
            "on:\n  push:\n\njobs:\n  gate:\n"
            "    if: vars.CY_SOME_RUNNER == 'true'\n    runs-on: [self-hosted, linux]\n"
            f"    steps:\n      - run: {gate}\n",
            encoding="utf-8",
        )
        found = gate_jobs_are_live(root, [scratch])
        if found:
            failed += 1
            print(f"fail a gate job guarded by a repository variable was rejected: {found}",
                  file=sys.stderr)
        else:
            print("ok   accepted: a gate job guarded by a repository variable, which is a fact "
                  "about the configuration and not about this file")


        # A PERMANENT GATE RUNS ON EVERY PULL REQUEST: mobile.yml's paths filter, restored, and a
        # workflow with no pull_request trigger at all must be refused; an unfiltered one must not.
        every_pr_cases = (
            ("on:\n  push:\n  pull_request:\n    paths:\n      - platform/ios/**\n", True,
             "a permanent gate behind a pull_request paths filter"),
            ("on:\n  push:\n", True, "a permanent gate in a workflow no pull request triggers"),
            ("on:\n  push:\n  pull_request:\n", False,
             "a permanent gate on an unfiltered pull_request trigger"),
        )
        for triggers, refused, description in every_pr_cases:
            scratch.write_text(f"{triggers}\njobs:\n  gate:\n    runs-on: ubuntu-24.04\n"
                               f"    steps:\n      - run: {gate}\n", encoding="utf-8")
            found = permanent_gates_run_on_every_pull_request(root, [scratch])
            if bool(found) == refused:
                print(f"ok   {'rejected' if refused else 'accepted'}: {description}")
            else:
                failed += 1
                print(f"fail {description} was {'accepted' if refused else 'rejected'}: "
                      f"{found or ['nothing']}", file=sys.stderr)

        # --- THE BUILD-TREE HAND-OFF'S OWN NEGATIVE FIXTURES ---------------------------------------
        #
        # THE DEFECT, RESTORED in each of its shapes: a build job that hands nothing on, a test job
        # that restores build/dev from the cache (this file's state until October 2026), one that
        # never unpacks, one that unpacks with nothing downloaded, and one that builds the editor or
        # restores a cache after the unpack has dated the sources back. The legal shape, with
        # `needs:` written as a block list, must pass.
        build_job = ("  build:\n    runs-on: ubuntu-24.04\n    steps:\n"
                     "      - run: just build-engine\n{pack}")
        pack = ("      - run: just ci-build-tree-pack\n      - uses: actions/upload-artifact@v5\n"
                "        with:\n          name: build-tree-x\n")
        download = ("      - uses: actions/download-artifact@v5\n        with:\n"
                    "          name: build-tree-x\n")
        unpack = "      - run: just ci-build-tree-unpack\n"
        verify = ("      - id: build-tree\n        run: just ci-build-tree-verify\n"
                  "      - if: steps.build-tree.outputs.intact != 'true'\n"
                  "        run: just ci-build-tree-fetch build-tree-x\n")
        cache = "      - uses: actions/cache@v5\n        with:\n          path: build/dev\n"
        editor = "      - run: just build-editor\n"
        free = "      - run: just ci-free-disk\n"

        def handoff_of(build_steps: str, test_steps: str) -> list[str]:
            scratch.write_text(
                "jobs:\n" + build_job.format(pack=build_steps)
                + "  test:\n    needs:\n      - build\n    runs-on: ubuntu-24.04\n    steps:\n"
                + test_steps + "      - run: just test-all\n",
                encoding="utf-8",
            )
            return build_tree_handoff(root, [scratch])

        handoff_cases = (
            ("", download + unpack, "does not run `just ci-build-tree-pack`",
             "a build job that hands no tree on"),
            (pack, cache, "restores build/dev from the cache",
             "a test job that restores build/dev from the cache"),
            (pack, "", "does not run `just ci-build-tree-unpack`",
             "a test job that rebuilds rather than unpacks"),
            (pack, unpack, "without first downloading",
             "an unpack with no artefact downloaded"),
            (pack, download + unpack, "a download that ended short",
             "an unpack of a download nobody verified"),
            (pack, download + verify.split("      - if:")[0] + unpack, "a download that ended short",
             "a verified download with no fetch to fall back on"),
            (pack, download + verify + unpack + editor, "after `just ci-build-tree-unpack`",
             "an editor build after the sources were dated back"),
            (pack, download + verify + unpack + cache.replace("build/dev", "build/editor"),
             "after `just ci-build-tree-unpack`",
             "a cache restored after the sources were dated back"),
            (pack, download + verify + unpack, "without `just ci-free-disk`",
             "an unpack on a hosted runner whose disk nothing freed"),
            (pack, download + free + verify + unpack, "without `just ci-free-disk`",
             "a disk freed only after the download it had to make room for"),
        )
        for build_steps, test_steps, expected, description in handoff_cases:
            found = handoff_of(build_steps, test_steps)
            if any(expected in problem for problem in found):
                print(f"ok   rejected: {description}")
            else:
                failed += 1
                print(f"fail {description} was accepted: {found or ['nothing']}",
                      file=sys.stderr)
        found = handoff_of(pack, editor + free + download + verify + unpack)
        if found:
            failed += 1
            print(f"fail the hand-off itself was rejected: {found}", file=sys.stderr)
        else:
            print("ok   accepted: a build job that packs its tree and a test job that builds the "
                  "editor, then downloads and unpacks it")

        # --- EVERY HOSTED BUILD ON A FREED DISK -------------------------------------------------
        def disk_of(job_text: str) -> list[str]:
            scratch.write_text("jobs:\n" + job_text, encoding="utf-8")
            return free_disk_before_build(root, [scratch])

        hosted = "  nightly:\n    runs-on: ubuntu-24.04\n    steps:\n"
        disk_cases = (
            (hosted + "      - run: just build-engine --profile debug\n",
             "a hosted job that compiles a tree on an unfreed disk"),
            (hosted + "      - run: just roadmap-milestone m11d5 --ci --shard 1/12\n" + free,
             "a ledger shard that frees the disk only after the ledger ran"),
            (hosted + free + "      - run: just roadmap-milestone m11d5 --ci --shard 1/12\n",
             "a ledger shard on a runner whose crash reporter is live"),
            (hosted + "      - run: python3 tools/roadmap/matrix.py build dev-default\n",
             "a matrix row built on an unfreed disk"),
            (hosted.replace("ubuntu-24.04", "${{ matrix.os }}")
             + "      - run: just build-editor-check\n",
             "a matrix job that builds the editor on an unfreed disk"),
        )
        for job_text, description in disk_cases:
            if disk_of(job_text):
                print(f"ok   rejected: {description}")
            else:
                failed += 1
                print(f"fail {description} was accepted", file=sys.stderr)
        light = (hosted + "      - run: just quality-specs\n"
                 "      - run: just test-determinism --compare-legs --digests d\n"
                 "      - run: just roadmap-merge m11d5 --ci --shards 12 --records r\n")
        freed_first = (hosted + free + "      - run: just test-all --profile release\n"
                       "      - run: just ci-quiet-runner\n"
                       "      - run: just roadmap-milestone m11d5 --ci --shard 1/12\n")
        self_hosted = ("  window:\n    runs-on: [self-hosted, linux, x11]\n    steps:\n"
                       "      - run: just run-editor-window\n")
        windows = hosted.replace("ubuntu-24.04", "windows-2022") + "      - run: just test-all\n"
        for job_text, description in (
                (light, "a job that only reads files"),
                (windows, "a Windows-only job, which the recipe does not free"),
                (freed_first, "a job that frees the disk before it builds"),
                (self_hosted, "a self-hosted job, where the recipe must never run")):
            found = disk_of(job_text)
            if found:
                failed += 1
                print(f"fail {description} was rejected: {found}", file=sys.stderr)
            else:
                print(f"ok   accepted: {description}")

        # --- THE LEDGER'S SHARDS -------------------------------------------------------------
        #
        # Every way the sharded nightly can read green over criteria nobody evaluated, restored one
        # at a time against the shape ci.yml has, which must itself be accepted.
        shard_cases = (
            ("shard: [1, 2, 3]", "shard: [1, 2]", "not 1..3",
             "a shard dropped from the matrix"),
            ("--shards 3 --records", "--shards 2 --records", "merges `--shards 2`",
             "a merge counting fewer shards than run"),
            ("    if: always()\n", "    if: success()\n", "always()",
             "a merge skipped when a shard failed"),
            ("      - ledger\n      - elsewhere\n", "      - elsewhere\n", "needs: ledger",
             "a merge that does not wait for the shards"),
            ("      - ledger\n      - elsewhere\n", "      - ledger\n", "needs: elsewhere",
             "a merge that does not wait for the platform shards"),
            ("          - { platform: windows, os: any }\n", "",
             "a pinned system with no job",
             "a pinned system with no platform shard"),
            ("${{ matrix.platform }}/3", "${{ matrix.platform }}/2", "runs platform shards of 2",
             "platform shards counting another run"),
            ("--shard ${{ matrix.platform }}/3", "--shard 1/3", "evaluated by nobody",
             "the platform shards' job turned into one more Linux shard"),
            ("      - run: just roadmap-merge m11d5 --ci --shards 3 --records ledger\n",
             "      - run: just env-doctor\n", "no job runs `just roadmap-merge",
             "shards that no job merges"),
            ("    timeout-minutes: 330\n", "", "timeout-minutes",
             "a shard with no timeout under the hosted limit"),
            ("    timeout-minutes: 330\n", "    timeout-minutes: 400\n", "timeout-minutes",
             "a shard whose timeout is past the hosted limit"),
            ("      fail-fast: false\n", "", "fail-fast",
             "one red shard cancelling the rest"),
            (" --shard-record r/s.json", "", "--shard-record",
             "a shard that writes no record"),
            ("      - if: always()\n        uses: actions/upload-artifact@v5",
             "      - uses: actions/upload-artifact@v5", "under `if: always()`",
             "a record uploaded only when the shard passed"),
            ("m11d5 --ci --shards", "m11d5 --shards", "disagree about `--ci`",
             "a merge without --ci over shards run with it"),
            (" --shard ${{ matrix.shard }}/3", "", "unsharded",
             "the whole ledger in one job"),
        )
        shard_workflow = (
            "jobs:\n"
            "  ledger:\n    runs-on: ubuntu-24.04\n    timeout-minutes: 330\n"
            "    strategy:\n      fail-fast: false\n      matrix:\n        shard: [1, 2, 3]\n"
            "    steps:\n"
            "      - run: just roadmap-milestone m11d5 --ci --shard ${{ matrix.shard }}/3"
            " --shard-record r/s.json\n"
            "      - if: always()\n        uses: actions/upload-artifact@v5\n"
            "  elsewhere:\n    runs-on: ${{ matrix.os }}\n    timeout-minutes: 120\n"
            "    strategy:\n      fail-fast: false\n      matrix:\n        include:\n"
            + "".join(f"          - {{ platform: {platform}, os: any }}\n"
                      for platform in sorted(pinned_platforms(root))) +
            "    steps:\n"
            "      - run: just roadmap-milestone m11d5 --ci --shard ${{ matrix.platform }}/3"
            " --shard-record r/p.json\n"
            "      - if: always()\n        uses: actions/upload-artifact@v5\n"
            "  verdict:\n    needs:\n      - ledger\n      - elsewhere\n    if: always()\n"
            "    runs-on: ubuntu-24.04\n"
            "    steps:\n      - uses: actions/download-artifact@v5\n"
            "      - run: just roadmap-merge m11d5 --ci --shards 3 --records ledger\n"
        )

        def shards_of(text: str) -> list[str]:
            scratch.write_text(text, encoding="utf-8")
            return ledger_shards(root, [scratch])

        found = shards_of(shard_workflow)
        if found:
            failed += 1
            print(f"fail the sharded ledger itself was rejected: {found}", file=sys.stderr)
        else:
            print("ok   accepted: a ledger in a matrix of shards and a merge that always runs")
        for before, after, expected, description in shard_cases:
            if before not in shard_workflow:
                failed += 1
                print(f"fail the fixture for {description} no longer applies", file=sys.stderr)
                continue
            found = shards_of(shard_workflow.replace(before, after))
            if any(expected in problem for problem in found):
                print(f"ok   rejected: {description}")
            else:
                failed += 1
                print(f"fail {description} was accepted: {found or ['nothing']}", file=sys.stderr)

        group_failed, group_cases = selftest_nightly_group(directory)
        failed += group_failed

    total = (len(SELFTEST_CASES) + len(SELFTEST_LEGAL) + 5 + len(live_cases) + 2 + 3
             + len(handoff_cases) + 1 + len(shard_cases) + 1 + group_cases)
    if failed:
        print(f"check-workflows selftest: {failed} of {total} cases failed", file=sys.stderr)
        return 1
    print(f"check-workflows selftest: {total}/{total} passed")
    return 0


def long_run_cancellation(root: pathlib.Path,
                          workflows: list[pathlib.Path]) -> list[str]:
    """A workflow that runs for hours on `main` must not cancel its own in-progress runs.

    MEASURED, NOT REASONED. On 2026-09-11 `gh run list` reported SIXTY-FIVE of sixty-six runs in
    this repository's history ending `cancelled` — no `success`, and no honest `failure` either,
    because no run lived long enough to reach a verdict. The median survived 115 minutes and the
    longest reached 14 hours 31 before the next push killed it.

    `cancel-in-progress: true` is ordinary good practice and is right for a pull request: it stops
    stale runs piling up on a branch somebody is pushing to repeatedly. It is wrong for a long
    workflow on a trunk that is pushed to many times a day, which is exactly this project — milestone
    workflows commit their agents' work mid-flight on purpose.

    The cost was not a red badge. `delivery-roadmap` makes "continuous integration has actually
    executed" a precondition for a milestone's audit ever shrinking, so this one setting is why every
    gate from M0 to M9 ran in full, by hand, for six to twelve hours each.

    The rule: if a workflow triggers on a push to a branch, its `cancel-in-progress` must not be the
    bare literal `true`. An expression that distinguishes the trunk from a branch is what this looks
    like when it is right, and an explicit `false` is also fine.
    """
    problems: list[str] = []
    for path in workflows:
        text = path.read_text(encoding="utf-8")
        if not re.search(r"^on:\s*$", text, re.M):
            continue
        # Only workflows that actually run on a push to a branch can be cancelled by the next push.
        if not re.search(r"^\s*push:\s*$", text, re.M):
            continue
        match = re.search(r"^\s*cancel-in-progress:\s*(.+?)\s*$", text, re.M)
        if match is None:
            continue
        value = match.group(1)
        if value == "true":
            problems.append(
                f"{path.relative_to(root)}: `cancel-in-progress: true` on a workflow that runs on "
                "push. A run that takes hours is then killed by the next commit, and this "
                "repository's first sixty-five runs all died that way without ever reaching a "
                "verdict. Make it an expression that spares the trunk, or false."
            )
    return problems


NIGHTLY_EVENTS = re.compile(r"^\s*(schedule|workflow_dispatch):", re.M)


def nightly_concurrency_group(root: pathlib.Path,
                              workflows: list[pathlib.Path]) -> list[str]:
    """A scheduled run must not share a concurrency group with the pushes it waits behind.

    A group holds one running and at most ONE PENDING run, and a new run replaces the pending one
    whatever `cancel-in-progress` says. With one group for all of main, a nightly queued behind an
    hours-long push run is dropped by the next push: dispatch 48188943897 waited 2h46m behind push
    run 48188619150 and was cancelled, without starting a job, when a5bb1827 landed.

    The rule: a workflow triggered by a push AND by a schedule or a dispatch must put
    `github.event_name` in its concurrency group, so that the nightly queues in a group of its own.
    """
    problems: list[str] = []
    for path in workflows:
        text = path.read_text(encoding="utf-8")
        if not re.search(r"^\s*push:\s*$", text, re.M) or not NIGHTLY_EVENTS.search(text):
            continue
        group = re.search(r"^concurrency:\s*\n\s+group:\s*(.+?)\s*$", text, re.M)
        if group is None or "github.event_name" in group.group(1):
            continue
        problems.append(
            f"{path.relative_to(root)}: concurrency group `{group.group(1)}` is shared by push "
            "and scheduled runs. A group keeps one pending run, so the next push replaces a "
            "nightly still queued behind a push run. Put `github.event_name` in the group."
        )
    return problems


def selftest_nightly_group(directory: str) -> tuple[int, int]:
    """The nightly-group rule over a shared group, a split group, and a push-only workflow."""
    scratch = pathlib.Path(directory) / "concurrency.yml"
    split = ("ci-${{ github.ref }}-${{ github.event_name == 'schedule' && 'nightly' "
             "|| 'commit' }}")
    cases = (
        ("schedule", "ci-${{ github.ref }}", True, "a nightly sharing the pushes' group"),
        ("workflow_dispatch", "ci-${{ github.ref }}", True,
         "a dispatch sharing the pushes' group"),
        ("schedule", split, False, "a nightly in a group of its own"),
        ("pull_request", "ci-${{ github.ref }}", False, "a workflow with no nightly"),
    )
    failed = 0
    for trigger, group, rejected, description in cases:
        scratch.write_text(
            f"on:\n  push:\n    branches: [main]\n  {trigger}:\n"
            f"concurrency:\n  group: {group}\n  cancel-in-progress: false\n",
            encoding="utf-8")
        found = nightly_concurrency_group(scratch.parent, [scratch])
        if bool(found) == rejected:
            print(f"ok   {'rejected' if rejected else 'accepted'}: {description}")
        else:
            failed += 1
            print(f"fail {description}: {found or ['nothing']}", file=sys.stderr)
    return failed, len(cases)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        type=pathlib.Path,
        default=pathlib.Path(__file__).resolve().parents[2],
        help="repository root (default: this file's repository)",
    )
    parser.add_argument(
        "--selftest",
        action="store_true",
        help="run the rules over deliberately bad steps, proving the check still fires",
    )
    parser.add_argument(
        "--list",
        action="store_true",
        help="print each job and the recipes it invokes instead of checking",
    )
    arguments = parser.parse_args()
    root = arguments.root.resolve()

    if arguments.selftest:
        return selftest(root)

    workflows = sorted((root / ".github" / "workflows").glob("*.y*ml"))
    if not workflows:
        print("check-workflows: no workflow files in .github/workflows/", file=sys.stderr)
        return 1

    recipes = known_recipes(root)
    if arguments.list:
        return list_gates(root, workflows, recipes)

    violations: list[Violation] = []
    total = 0
    for path in workflows:
        for command in commands_in(path):
            total += 1
            for segment in SEPARATORS.split(command.text):
                violations.extend(check_segment(path, command, segment, recipes))

    uncovered = gate_coverage(root, workflows)
    dead = gate_jobs_are_live(root, workflows)
    dead += permanent_gates_run_on_every_pull_request(root, workflows)
    drift = pin_drift(root, workflows)
    spec_drift = openspec_drift(root, workflows)
    swift = swift_drift(root, workflows)
    system = system_dependencies(root, workflows)
    cancellation = long_run_cancellation(root, workflows)
    nightly_group = nightly_concurrency_group(root, workflows)
    handoff = build_tree_handoff(root, workflows)
    disk = free_disk_before_build(root, workflows)
    shards = ledger_shards(root, workflows)

    if (violations or uncovered or dead or drift or spec_drift or swift or system
            or cancellation or nightly_group or handoff or disk or shards):
        print("check-workflows: the workflows and the recipes disagree", file=sys.stderr)
        for violation in violations:
            print(violation.render(root), file=sys.stderr)
        for gap in uncovered:
            print(f"  {gap}\n      `just roadmap-gates` prints the declared set.", file=sys.stderr)
        for gap in dead:
            print(f"  {gap}\n      a command is not a job, and a job is not a run: M11.a's "
                  "repair-2 and repair-3 gates.", file=sys.stderr)
        for gap in drift:
            print(f"  {gap}\n      the pin is `llvm_pin_version` in the justfile.", file=sys.stderr)
        for gap in spec_drift:
            print(f"  {gap}\n      the pin is `openspec_pin_version` in the justfile.",
                  file=sys.stderr)
        for gap in swift:
            print(f"  {gap}\n      the pin is `swift_pin_version` in the justfile.",
                  file=sys.stderr)
        for gap in system:
            print(f"  {gap}\n      {BUILD_GUIDE}'s list is the one a developer is told to run.",
                  file=sys.stderr)
        for gap in cancellation:
            print(f"  {gap}\n      measured: 65 of this repository's first 66 runs were "
                  "cancelled, none ever succeeded.", file=sys.stderr)
        for gap in nightly_group:
            print(f"  {gap}\n      measured: dispatch 48188943897 was replaced while pending "
                  "behind push run 48188619150.", file=sys.stderr)
        for gap in handoff:
            print(f"  {gap}\n      measured: run 37730586551's windows-x86_64 test leg spent 59 "
                  "of its 60 minutes rebuilding the build job's tree.", file=sys.stderr)
        for gap in disk:
            print(f"  {gap}\n      measured: nightly run 41858296638's `profiles` job and "
                  "`m8b:feature-options-off` ran out of disk.", file=sys.stderr)
        for gap in shards:
            print(f"  {gap}\n      measured: run 38687291984's single ledger job reached 134 of "
                  "484 criteria before the six-hour limit.", file=sys.stderr)
        return 1

    print(
        f"check-workflows: clean — {len(workflows)} workflow(s), {total} command(s), "
        "every one a recipe or a tool install, every permanent gate run, every closed "
        "milestone's criteria evaluated, every gate's job actually scheduled by a declared "
        "trigger and forgiven by nothing, every Linux job given the documented system "
        "libraries, no long workflow cancelling its own runs on the trunk, the nightly queued "
        "apart from the pushes, the build "
        "job's tree handed to the jobs that test it, every hosted build on a freed disk, and the "
        "ledger run in shards one job merges"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
