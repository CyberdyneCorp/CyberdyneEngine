#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The 1.0 record: every capability Complete or deferred, checked rather than asserted.

`delivery-roadmap` (The 1.0 record is a criterion, not a document) requires the 1.0 claim — every
capability is Complete or explicitly deferred — to be evaluated by a check that FAILS NAMING the
capability that is neither. This module is that check, the deferral register it reads, and the
generator of the document a person reads.

    python3 tools/roadmap/one_zero.py check           every offending row and requirement, by name
    python3 tools/roadmap/one_zero.py record          rewrite docs/roadmap/1.0-record.md
    python3 tools/roadmap/one_zero.py record --check  fail when that document is stale

THE DEFERRAL REGISTER is `docs/roadmap/deferrals.toml`. One `[[deferral]]` per capability, carrying
the three parts `delivery-roadmap` (Deferred scope has re-entry points) requires — what is
unmet, why, and the condition that brings it back — plus the rung it re-enters at, the
specification that owns it and the rung that recorded it. `requirements` narrows a deferral to
named requirements of the row; without it the whole row is deferred. A deferral with fewer parts
is REFUSED when the register is read, so a malformed one never reaches the check as a valid one.

WHAT THE CHECK NAMES, and nothing here is judged from prose:

  a capability   below Complete with no deferral; Complete with no M11.e plan criterion expecting it at
                 Complete; Complete while a deferral names it; Complete while an exemption answers
                 one of its requirements — a recorded exemption is a deferral, not an answer
  a requirement  mapped to nothing; mapped to evidence that is not in the tree; exempted to a
                 rung at or before 1.0, which at 1.0 has to be answered rather than parked;
                 exempted past 1.0 with no deferral naming it, or at a different rung than its
                 deferral re-enters at; and a map entry answering a requirement the
                 specification no longer asks

Exit status: 0 nothing is named, 1 something is, 2 the register or the map is malformed.

Standard library only, like the rest of `tools/roadmap/`.

Governed by: delivery-roadmap (The 1.0 record is a criterion, not a document; Deferred scope has
re-entry points; A deferral names a rung, not a date), testing-and-quality.
"""

from __future__ import annotations

import argparse
import re
import sys
import tomllib
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import criteria as criteria_module  # noqa: E402
import debts as debts_module  # noqa: E402
import record as record_module  # noqa: E402
import requirements as requirements_module  # noqa: E402

REPO_ROOT = record_module.REPO_ROOT
DEFERRALS = REPO_ROOT / "docs" / "roadmap" / "deferrals.toml"
DOCUMENT = REPO_ROOT / "docs" / "roadmap" / "1.0-record.md"
GATES = REPO_ROOT / "tools" / "roadmap" / "gates.toml"
LEDGERS = REPO_ROOT / "tools" / "roadmap" / "milestones"
CHANGES = REPO_ROOT / "openspec" / "changes"
CMAKE = REPO_ROOT / "CMakeLists.txt"

#: The rung that ships 1.0, and the only one permitted to record a deferral.
ONE_POINT_OH = "m11e"
SCHEMA = 1
REQUIRED = ("capability", "unmet", "reason", "returns_when", "reenters_at", "owner", "recorded_at")
OPTIONAL = ("requirements",)
PROSE = ("unmet", "reason", "returns_when")
#: The same floor `requirements.py` puts on an exemption's note: a sentence, not a word.
MINIMUM_TEXT = requirements_module.MINIMUM_NOTE

#: A reason that is a schedule. `delivery-roadmap`: "exhausting a milestone is a schedule and not a
#: reason". Matched case-insensitively; each is a phrase nobody writes when naming a measurement.
SCHEDULE_ONLY = re.compile(r"\b(ran out of|out of time|no time|not enough time|time ran out|"
                           r"deadline|milestone ended|did not get to)\b", re.IGNORECASE)
#: A condition that is a date. "A state of the world rather than a date."
DATE_LIKE = re.compile(r"\b(after 1\.0|or later|someday|eventually|next (quarter|year|release)|"
                       r"(by|in|before|after) (the end of )?(19|20)\d\d|\d{4}-\d{2}|"
                       r"january|february|march|april|june|july|august|september|october|"
                       r"november|december)\b", re.IGNORECASE)


class DeferralError(Exception):
    """The deferral register is malformed. Every refusal it found is in the message."""


@dataclass(frozen=True)
class Deferral:
    capability: str
    requirements: tuple[str, ...]
    unmet: str
    reason: str
    returns_when: str
    reenters_at: str
    owner: str
    recorded_at: str

    @property
    def whole_row(self) -> bool:
        return not self.requirements

    def covers(self, requirement: str) -> bool:
        return self.whole_row or requirement in self.requirements


@dataclass(frozen=True)
class Ladder:
    """What a re-entry point is checked against: the rungs and the four attachments of each."""

    milestones: tuple[str, ...]
    gated: frozenset[str]
    green: frozenset[str]
    ledgers: frozenset[str]
    changes: frozenset[str]

    @classmethod
    def read(cls) -> "Ladder":
        gates = tomllib.loads(GATES.read_text(encoding="utf-8")).get("gate", [])
        milestone_gates = [gate for gate in gates if gate.get("milestone")]
        changes = {path.name.split("-")[1] for path in CHANGES.glob("implement-*-*")
                   if path.is_dir()}
        return cls(milestones=record_module.MILESTONES,
                   gated=frozenset(gate["milestone"] for gate in milestone_gates),
                   green=frozenset(gate["milestone"] for gate in milestone_gates
                                   if gate.get("state") == "green"),
                   ledgers=frozenset(path.stem for path in LEDGERS.glob("*.toml")),
                   changes=frozenset(changes))

    def rank(self, rung: str) -> int:
        return self.milestones.index(rung) if rung in self.milestones else -1

    def after_one_point_oh(self, rung: str) -> bool:
        return self.rank(rung) > self.rank(ONE_POINT_OH)

    def unusable_reentry(self, rung: str) -> str:
        """Why `rung` cannot be a re-entry point, or "" when it can."""
        if rung not in self.milestones:
            return f"`{rung}` is not a rung on the ladder ({', '.join(self.milestones)})"
        if not self.after_one_point_oh(rung):
            return f"`{rung}` is not after {label(ONE_POINT_OH)}, so it is not a re-entry point"
        attachments = (("a gate in gates.toml", self.gated),
                       ("a ledger in tools/roadmap/milestones/", self.ledgers),
                       ("a change directory in openspec/changes/", self.changes))
        missing = [name for name, held in attachments if rung not in held]
        if missing:
            return f"`{rung}` lacks {', and '.join(missing)}"
        if rung in self.green:
            return f"`{rung}`'s gate is already green; a deferral cannot re-enter at a closed rung"
        return ""


def label(identifier: str) -> str:
    """`m11e` as a person reads it, through the one function the roadmap tooling shares."""
    return debts_module.milestone_label(identifier)


# --- The register ---------------------------------------------------------------------------------


def load_deferrals(path: Path, ladder: Ladder, rows: dict[str, list[str]],
                   specs: Path = record_module.DEFAULT_SPECS) -> tuple[Deferral, ...]:
    """Read and validate the register. `rows` maps every capability to its requirement titles."""
    if not path.is_file():
        raise DeferralError(f"{record_module.display(path)}: the deferral register does not exist")
    loaded = tomllib.loads(path.read_text(encoding="utf-8"))
    if loaded.get("schema") != SCHEMA:
        raise DeferralError(f"{record_module.display(path)}: schema is {loaded.get('schema')!r}, "
                            f"this tool reads schema {SCHEMA}")
    problems: list[str] = []
    deferrals: list[Deferral] = []
    for index, table in enumerate(loaded.get("deferral", []), start=1):
        where = f"deferral {index} ({table.get('capability', '?')})"
        found = _table_problems(table) or _content_problems(table, ladder, rows, specs)
        problems.extend(f"{where}: {problem}" for problem in found)
        if not found:
            deferrals.append(_deferral(table))
    problems.extend(_duplicates(deferrals))
    if problems:
        raise DeferralError(f"{record_module.display(path)} refuses {len(problems)} entr(ies):\n  "
                            + "\n  ".join(problems))
    return tuple(deferrals)


def _deferral(table: dict) -> Deferral:
    return Deferral(capability=table["capability"],
                    requirements=tuple(table.get("requirements", ())),
                    unmet=table["unmet"].strip(), reason=table["reason"].strip(),
                    returns_when=table["returns_when"].strip(),
                    reenters_at=table["reenters_at"].strip().lower(),
                    owner=table["owner"], recorded_at=table["recorded_at"].strip().lower())


def _table_problems(table: dict) -> list[str]:
    """The shape: every key known, every required one present, every value of the right type."""
    unknown = sorted(set(table) - set(REQUIRED) - set(OPTIONAL))
    problems = [f"unknown key `{key}`" for key in unknown]
    problems += [f"`{key}` is required" for key in REQUIRED if not str(table.get(key, "")).strip()]
    problems += [f"`{key}` must be a string" for key in REQUIRED
                 if key in table and not isinstance(table[key], str)]
    listed = table.get("requirements", [])
    if not isinstance(listed, list) or not all(isinstance(item, str) for item in listed):
        problems.append("`requirements` must be a list of requirement titles")
    return problems


def _content_problems(table: dict, ladder: Ladder, rows: dict[str, list[str]],
                      specs: Path) -> list[str]:
    """What the values say: three parts that mean something, and names that resolve."""
    problems = [f"`{key}` is {len(table[key].strip())} characters; it needs at least "
                f"{MINIMUM_TEXT} — a sentence, not a word" for key in PROSE
                if len(table[key].strip()) < MINIMUM_TEXT]
    if SCHEDULE_ONLY.search(table["reason"]):
        problems.append("`reason` is a schedule, not a measurement or a decision")
    if DATE_LIKE.search(table["returns_when"]):
        problems.append("`returns_when` is a date, not a state of the world that brings it back")
    problems += _name_problems(table, ladder, rows, specs)
    return problems


def _name_problems(table: dict, ladder: Ladder, rows: dict[str, list[str]],
                   specs: Path) -> list[str]:
    capability = table["capability"]
    if capability not in rows:
        return [f"`{capability}` is not a capability in the status record"]
    problems = [f"`{capability}` has no requirement {title!r}"
                for title in table.get("requirements", []) if title not in rows[capability]]
    if not (specs / table["owner"] / "spec.md").is_file():
        problems.append(f"owner `{table['owner']}` is not a specification under openspec/specs/")
    recorded_at = table["recorded_at"].strip().lower()
    if recorded_at != ONE_POINT_OH:
        problems.append(f"recorded at `{recorded_at}`: only {label(ONE_POINT_OH)}, the final rung "
                        "before 1.0, may record a deferral; an earlier rung demotes instead")
    reentry = ladder.unusable_reentry(table["reenters_at"].strip().lower())
    if reentry:
        problems.append(f"re-entry point: {reentry}")
    return problems


def _duplicates(deferrals: list[Deferral]) -> list[str]:
    seen: dict[str, Deferral] = {}
    problems = []
    for deferral in deferrals:
        if deferral.capability in seen:
            problems.append(f"`{deferral.capability}` is deferred twice; one capability, one "
                            "deferral, listing every requirement it defers")
        seen[deferral.capability] = deferral
    return problems


# --- The check ------------------------------------------------------------------------------------


@dataclass(frozen=True)
class Finding:
    subject: str
    detail: str

    def __str__(self) -> str:
        return f"{self.subject}: {self.detail}"


@dataclass(frozen=True)
class Audit:
    capabilities: tuple[Finding, ...]
    requirements: tuple[Finding, ...]

    def __bool__(self) -> bool:
        return bool(self.capabilities or self.requirements)


def expected_complete(ladder: Ladder, directory: Path = LEDGERS) -> frozenset[str]:
    """Every row the M11.e closing plan expects at Complete, not a later ledger's promise."""
    plan = criteria_module.build_plan(ONE_POINT_OH, ladder.green, directory=directory)
    return frozenset(row for entry in plan.entries
                     for row, tier in entry.criterion.expect_tiers.items() if tier == "complete")


def audit(entries, deferrals: tuple[Deferral, ...], rows: dict[str, list[str]],
          coverage: list[requirements_module.Entry], resolver, ladder: Ladder,
          evaluated: frozenset[str]) -> Audit:
    """Everything that stands between this tree and 1.0, each finding naming its row."""
    by_row = {deferral.capability: deferral for deferral in deferrals}
    exempted = exempted_counts(coverage)
    capabilities = [finding for entry in sorted(entries, key=lambda item: item.capability)
                    for finding in _capability(entry, by_row.get(entry.capability),
                                               exempted.get(entry.capability, 0), evaluated)]
    found = [finding for row in sorted(rows)
             for finding in _row_requirements(row, rows[row], coverage, resolver, ladder,
                                              by_row.get(row))]
    return Audit(capabilities=tuple(capabilities), requirements=tuple(found))


def exempted_counts(coverage: list[requirements_module.Entry]) -> dict[str, int]:
    counts: dict[str, int] = {}
    for entry in coverage:
        if entry.kind == "exempt":
            counts[entry.row] = counts.get(entry.row, 0) + 1
    return counts


def _capability(entry, deferral: Deferral | None, exempted: int,
                evaluated: frozenset[str]) -> list[Finding]:
    name = f"`{entry.capability}`"
    if entry.tier != "complete":
        if deferral is None:
            return [Finding(name, f"recorded {entry.tier}, and no deferral names it")]
        return []
    findings = []
    if entry.capability not in evaluated:
        findings.append(Finding(name, "recorded complete, and no ledger criterion in the M11.e plan "
                                      "expects it at complete — an unevaluated tier is a claim, "
                                      "not a record"))
    if deferral is not None:
        findings.append(Finding(name, f"recorded complete, yet a deferral to "
                                      f"{label(deferral.reenters_at)} names it"))
    if exempted:
        findings.append(Finding(name, f"recorded complete, yet {exempted} requirement(s) are "
                                      "answered by an exemption — an exemption is a deferral"))
    return findings


def _row_requirements(row: str, titles: list[str], coverage, resolver, ladder: Ladder,
                      deferral: Deferral | None) -> list[Finding]:
    answers = {entry.requirement: entry for entry in coverage if entry.row == row}
    findings = []
    for title in titles:
        problem = _requirement(answers.get(title), resolver, ladder, deferral, title)
        if problem:
            findings.append(Finding(f"`{row}` / {title}", problem))
    findings += [Finding(f"`{row}` / {title}", "the map answers a requirement the specification "
                                               "no longer asks")
                 for title in sorted(set(answers) - set(titles))]
    return findings


def _requirement(entry, resolver, ladder: Ladder, deferral: Deferral | None, title: str) -> str:
    """Why this requirement is not answered at 1.0, or "" when it is."""
    if entry is None:
        return "mapped to no test, gate or recorded exemption"
    broken = resolver.unresolved(entry)
    if broken:
        return f"{entry.evidence} does not resolve: {broken}"
    if entry.kind != "exempt":
        return ""
    return _exemption(entry.subject.lower(), ladder, deferral, title)


def _exemption(rung: str, ladder: Ladder, deferral: Deferral | None, title: str) -> str:
    if not ladder.after_one_point_oh(rung):
        return (f"exempted to {label(rung)}, a rung at or before 1.0 — answer it with evidence, "
                "or defer it past 1.0 with a deferral")
    if deferral is None or not deferral.covers(title):
        return f"exempted to {label(rung)}, and no deferral in docs/roadmap/deferrals.toml names it"
    if deferral.reenters_at != rung:
        return (f"exempted to {label(rung)}, but its deferral re-enters at "
                f"{label(deferral.reenters_at)}")
    return ""


def report(result: Audit, entries, deferrals: tuple[Deferral, ...]) -> int:
    complete = sum(1 for entry in entries if entry.tier == "complete")
    print(f"1.0 record: {len(entries)} capabilities — {complete} complete, {len(deferrals)} "
          f"carrying a deferral")
    _section("CAPABILITIES NEITHER COMPLETE NOR VALIDLY DEFERRED", result.capabilities)
    _section("REQUIREMENTS NOT ANSWERED AT 1.0", result.requirements)
    rows = len({finding.subject for finding in result.capabilities})
    print(f"\n{rows} capability row(s) and {len(result.requirements)} requirement(s) stand between "
          "this tree and 1.0")
    return 1 if result else 0


def _section(heading: str, findings: tuple[Finding, ...]) -> None:
    if not findings:
        return
    print(f"\n{heading} ({len(findings)}):")
    for finding in findings:
        print(f"  {finding}")


# --- The document ---------------------------------------------------------------------------------

GENERATED = ("<!-- Generated by `just roadmap-one-zero record` from docs/roadmap/status.yaml, "
             "docs/roadmap/deferrals.toml and CMakeLists.txt. Do not edit by hand: "
             "`just roadmap-status` fails when it is stale. -->")


def release_version(cmake: Path = CMAKE) -> str:
    """The engine version the release recipes stamp, read as `tools/release/release.py` reads it."""
    found = re.search(r"project\(CyberdyneEngine\s+VERSION\s+([^\s)]+)", cmake.read_text())
    return found.group(1) if found else "unknown"


def standing(entry, deferral: Deferral | None, exempted: int) -> str:
    """What the row is at 1.0, from the record, the register and the map's exemptions."""
    if deferral is not None and entry.tier == "complete":
        return "**Unresolved**: recorded complete, yet deferred"
    if deferral is not None:
        scope = f" ({len(deferral.requirements)} requirement(s))" if deferral.requirements else ""
        return f"Deferred to {label(deferral.reenters_at)}{scope}"
    if entry.tier == "complete" and not exempted:
        return "Complete"
    if entry.tier == "complete":
        return f"**Unresolved**: recorded complete, {exempted} requirement(s) exempted"
    return "**Unresolved**"


def render(entries, deferrals: tuple[Deferral, ...], exempted: dict[str, int], version: str) -> str:
    by_row = {deferral.capability: deferral for deferral in deferrals}
    ordered = sorted(entries, key=lambda entry: entry.capability)
    standings = {entry.capability: standing(entry, by_row.get(entry.capability),
                                            exempted.get(entry.capability, 0))
                 for entry in ordered}
    complete = [name for name, verdict in standings.items() if verdict == "Complete"]
    unresolved = [name for name, verdict in standings.items() if verdict.startswith("**Unresolved")]
    lines = ["# The 1.0 record", "", GENERATED, "",
             f"Release version: **{version}**, as `just release-version` reports it.", ""]
    lines += _is_section(len(ordered), complete)
    lines += _is_not_section(deferrals, unresolved)
    lines += ["## Every capability", "", "| Capability | Tier | Last advanced | At 1.0 |",
              "|---|---|---|---|"]
    lines += [f"| `{entry.capability}` | {entry.tier} | {_advanced(entry)} "
              f"| {standings[entry.capability]} |" for entry in ordered]
    lines += ["", "## Deferrals", ""]
    lines += [line for deferral in sorted(deferrals, key=lambda item: item.capability)
              for line in _deferral_lines(deferral)]
    if not deferrals:
        lines += ["None are recorded.", ""]
    return "\n".join(lines).rstrip() + "\n"


def _advanced(entry) -> str:
    return label(entry.milestone.lower()) if entry.milestone else "—"


def _is_section(total: int, complete: list[str]) -> list[str]:
    names = ", ".join(f"`{name}`" for name in complete) or "none"
    return ["## What 1.0 is", "",
            f"1.0 is the engine as {label(ONE_POINT_OH)} closes it. Of its {total} capabilities, "
            f"{len(complete)} are Complete with no requirement answered by an exemption: {names}.",
            "",
            "Complete means the status record says so and every requirement of the row is "
            "answered by a test case, a gate or a criterion proven able to fail — an exemption is "
            "a deferral, not an answer. `just roadmap-one-zero check` is what decides it, and it "
            "also requires a ledger criterion to expect the row at Complete and every exemption to "
            "name a deferral. This document is generated from what that check reads and claims "
            "nothing beyond it.", ""]


def _is_not_section(deferrals: tuple[Deferral, ...], unresolved: list[str]) -> list[str]:
    lines = ["## What 1.0 is not", "",
             "- It is not a game. 1.0 is the engine; M12 proves it by building one.",
             "- It is not any capability, or any requirement, listed under Deferrals below. Each "
             "names what is unmet, why, and the condition and rung that bring it back. Do not "
             "adopt this engine expecting them."]
    lines += [f"- It is not `{deferral.capability}`"
              + (f" ({len(deferral.requirements)} requirement(s))" if deferral.requirements else "")
              + f": deferred to {label(deferral.reenters_at)}."
              for deferral in sorted(deferrals, key=lambda item: item.capability)]
    if unresolved:
        lines.append(f"- **It is not yet 1.0.** {len(unresolved)} capabilities are neither "
                     "Complete nor deferred, and the table below marks each one **Unresolved**.")
    return lines + [""]


def _deferral_lines(deferral: Deferral) -> list[str]:
    scope = ("the whole row" if deferral.whole_row
             else "; ".join(f"*{title}*" for title in deferral.requirements))
    return [f"### `{deferral.capability}` — re-enters at {label(deferral.reenters_at)}", "",
            f"- **Deferred**: {scope}",
            f"- **What is unmet**: {deferral.unmet}",
            f"- **Why**: {deferral.reason}",
            f"- **What brings it back**: {deferral.returns_when}",
            f"- **Owner**: [`{deferral.owner}`](../../openspec/specs/{deferral.owner}/spec.md)",
            f"- **Recorded at**: {label(deferral.recorded_at)}", ""]


def expected_document(entries, deferrals: tuple[Deferral, ...]) -> str:
    return render(entries, deferrals, exempted_counts(requirements_module.coverage()),
                  release_version())


def document_drift(document: Path, expected: str) -> bool:
    return not document.is_file() or document.read_text(encoding="utf-8") != expected


#: The two halves `delivery-roadmap` requires of the 1.0 record, as the generator writes them.
SECTIONS = ("## What 1.0 is", "## What 1.0 is not", "## Every capability", "## Deferrals")


def missing_parts(text: str, entries) -> list[str]:
    """What the committed record lacks of the 1.0 record's required content, or [] when whole.

    Checked against the document rather than trusted to the generator: a generator that stopped
    writing a half would otherwise regenerate a current, conforming-looking record without it.
    """
    lines = set(text.splitlines())
    missing = [f"no `{heading}` section" for heading in SECTIONS if heading not in lines]
    missing += [f"no row for `{entry.capability}`" for entry in entries
                if not any(line.startswith(f"| `{entry.capability}` |") for line in lines)]
    return missing


# --- Entry point ----------------------------------------------------------------------------------


def status_problem(entries, record_dir: Path, specs: Path, write: bool) -> str:
    """What `roadmap-status` refuses about the register and the document, or "".

    The register is validated on every pull request so a malformed deferral is refused when it is
    written, not when 1.0 is judged; the document is regenerated with the matrix's lists, by
    `just roadmap-status --write-lists`, because both are views over the same record.
    """
    rows = rows_of(entries)
    deferrals = load_deferrals(record_dir / DEFERRALS.name, Ladder.read(), rows, specs)
    document = record_dir / DOCUMENT.name
    expected = expected_document(entries, deferrals)
    if not document_drift(document, expected):
        return ""
    if write:
        document.write_text(expected, encoding="utf-8")
        return ""
    return (f"{record_module.display(document)} does not match the record and the deferral "
            "register. Regenerate it with `just roadmap-status --write-lists`.")


def rows_of(entries) -> dict[str, list[str]]:
    return {entry.capability: requirements_module.requirements(entry.capability)
            for entry in entries}


def current(path: Path = DEFERRALS):
    """The real record, its requirement titles, and the validated register."""
    entries = record_module.load()
    rows = rows_of(entries)
    return entries, rows, load_deferrals(path, Ladder.read(), rows)


def command_check(arguments: argparse.Namespace) -> int:
    entries, rows, deferrals = current(arguments.deferrals)
    ladder = Ladder.read()
    result = audit(entries, deferrals, rows, requirements_module.coverage(),
                   requirements_module.Resolver(), ladder, expected_complete(ladder))
    return report(result, entries, deferrals)


def command_record(arguments: argparse.Namespace) -> int:
    entries, _, deferrals = current(arguments.deferrals)
    expected = expected_document(entries, deferrals)
    shown = record_module.display(arguments.document)
    if arguments.check and document_drift(arguments.document, expected):
        print(f"{shown} is stale. Regenerate it with `just roadmap-one-zero record`.",
              file=sys.stderr)
        return 1
    if document_drift(arguments.document, expected):
        arguments.document.write_text(expected, encoding="utf-8")
        print(f"{shown} rewritten from the record")
    missing = missing_parts(arguments.document.read_text(encoding="utf-8"), entries)
    for part in missing:
        print(f"{shown}: {part}", file=sys.stderr)
    if missing:
        return 1
    print(f"{shown} is current: what 1.0 is, what it is not, and all {len(entries)} capabilities")
    return 0


def command_validate(arguments: argparse.Namespace) -> int:
    _, _, deferrals = current(arguments.deferrals)
    print(f"{record_module.display(arguments.deferrals)}: {len(deferrals)} deferral(s), each with "
          "what is unmet, why, what brings it back, and a re-entry rung that can take it")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--deferrals", type=Path, default=DEFERRALS, help="the deferral register")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("check", help="name every row and requirement short of 1.0") \
        .set_defaults(handler=command_check)
    commands.add_parser("validate", help="refuse a malformed deferral register") \
        .set_defaults(handler=command_validate)
    record = commands.add_parser("record", help="write docs/roadmap/1.0-record.md")
    record.add_argument("--check", action="store_true", help="fail if the document is stale")
    record.add_argument("--document", type=Path, default=DOCUMENT)
    record.set_defaults(handler=command_record)
    arguments = parser.parse_args(argv)
    try:
        return arguments.handler(arguments)
    except (DeferralError, requirements_module.CoverageError, record_module.RecordError,
            criteria_module.CriteriaError) as error:
        print(f"one-zero: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
