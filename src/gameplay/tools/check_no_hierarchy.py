#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""No game-object hierarchy in src/gameplay/: no engine type to derive a game entity from.

`gameplay-framework` — "Gameplay concepts are data and services":

    Gameplay structure SHALL be expressed as ECS components, lightweight scoped services, and
    compiled definitions. It SHALL NOT introduce a runtime object hierarchy that game objects
    inherit from. There SHALL be no mandatory base class for a game entity, and no engine-required
    derivation chain of the form actor, pawn, character.

The requirement is about what the engine OFFERS, so it is checked on the engine's headers. Three
rules, over every header under src/gameplay/ (abilities, fog, play and live included):

  1. NO HIERARCHY NAMES. No class or struct is called Actor, Pawn, Character, GameObject or
     GameEntity. Those are the names a derivation chain starts from; a role in this engine is a
     component set, and `unit.gameplay_core`'s "a character is a composition" case queries one.
  2. NO VIRTUAL PER-OBJECT TICK. No virtual member is called tick, update, fixed_update, on_tick,
     on_update, begin_play or think. A virtual tick is what makes an object hierarchy run: the engine
     walks objects and calls each one, which is the opposite of a system over chunks.
  3. NOTHING MEANT TO BE DERIVED FROM. A class or struct that declares a virtual member and is not
     `final` is an invitation to derive. The engine has two such interfaces in gameplay, and both
     are host seams, one per session rather than one per game object; they are listed in
     HOST_INTERFACES with the reason, and the list is checked in both directions — an entry whose
     class no longer exists is itself a failure, so the exemption cannot outlive its subject.

`--selftest` runs each rule against a fixture that breaks it and one that does not, so a checker
that had stopped firing would fail its own run. CTest runs both: `unit.gameplay_no_hierarchy`.
"""

from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path

HIERARCHY_NAMES = frozenset({"Actor", "Pawn", "Character", "GameObject", "GameEntity"})
TICK_NAMES = frozenset({"tick", "update", "fixed_update", "on_tick", "on_update", "begin_play",
                        "think"})

#: Polymorphic, non-final classes that are host seams rather than game-object bases. Each is
#: implemented by the engine's runtime or editor, once per play session; no game entity is one.
HOST_INTERFACES = {
    "PlayDriver": "the editor's Play bridge: one per play session, in process or out of it. Its "
                  "tick() steps a whole session, not an object.",
    "LiveEditHost": "the live-edit compiler's seam to the asset system, implemented by the host "
                    "that owns a play session.",
}

_COMMENT = re.compile(r"//[^\n]*|/\*.*?\*/", re.DOTALL)
_STRING = re.compile(r'"(?:\\.|[^"\\])*"')
_TYPE_HEAD = re.compile(
    r"\b(class|struct)\s+(?:\[\[[^\]]*\]\]\s*)?([A-Za-z_]\w*)\s*(final\b)?\s*(?::[^;{]*)?\{")
_VIRTUAL = re.compile(r"\bvirtual\b[^;{]*?\b(~?[A-Za-z_]\w*)\s*\(")


@dataclass(frozen=True)
class Finding:
    path: str
    type_name: str
    message: str

    def __str__(self) -> str:
        return f"{self.path}: {self.type_name}: {self.message}"


def _strip(text: str) -> str:
    return _STRING.sub('""', _COMMENT.sub(" ", text))


def _body(text: str, open_brace: int) -> str:
    depth = 0
    for index in range(open_brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[open_brace + 1:index]
    return text[open_brace + 1:]


def _own_members(body: str) -> str:
    """The body with nested type bodies removed, so a member of an inner class is not counted twice."""
    out = []
    depth = 0
    for char in body:
        if char == "{":
            depth += 1
        if depth == 0:
            out.append(char)
        if char == "}":
            depth -= 1
    return "".join(out)


def _check_type(path: str, name: str, final: bool, body: str) -> list[Finding]:
    findings = []
    if name in HIERARCHY_NAMES:
        findings.append(Finding(path, name, "a game-object hierarchy name; a role is a component "
                                            "set, not an engine type"))
    virtuals = [match.group(1) for match in _VIRTUAL.finditer(_own_members(body))]
    for member in virtuals:
        if member in TICK_NAMES and name not in HOST_INTERFACES:
            findings.append(Finding(path, name, f"declares a virtual per-object `{member}`; game "
                                                "logic runs as systems over components"))
    if virtuals and not final and name not in HOST_INTERFACES:
        findings.append(Finding(path, name, "is polymorphic and not final, so it is meant to be "
                                            "derived from; mark it final or make it data"))
    return findings


def check_text(path: str, text: str, seen: set[str]) -> list[Finding]:
    stripped = _strip(text)
    findings = []
    for match in _TYPE_HEAD.finditer(stripped):
        name = match.group(2)
        seen.add(name)
        body = _body(stripped, match.end() - 1)
        findings.extend(_check_type(path, name, match.group(3) is not None, body))
    return findings


def check_tree(root: Path) -> list[Finding]:
    seen: set[str] = set()
    findings = []
    for header in sorted(root.rglob("*.h")):
        if "tests" in header.relative_to(root).parts:
            continue
        findings.extend(check_text(str(header.relative_to(root.parent.parent)),
                                   header.read_text(encoding="utf-8"), seen))
    for stale in sorted(set(HOST_INTERFACES) - seen):
        findings.append(Finding("check_no_hierarchy.py", stale,
                                "is exempted as a host interface but no header declares it; "
                                "remove the exemption"))
    return findings


SELFTEST = [
    # (fixture, expected number of findings, what it proves)
    ("struct Character { int health; };", 1, "rule 1 fires on a hierarchy name"),
    ("class Pawn final { };", 1, "rule 1 fires even on a final type"),
    ("class Unit final { public: virtual void tick() noexcept; };", 1, "rule 2 fires on a final type"),
    ("class Base { public: virtual ~Base(); };", 1, "rule 3 fires on a non-final polymorphic type"),
    ("class Base { public: virtual void update(); };", 2, "rules 2 and 3 both fire"),
    ("class Host final : public Seam { void run() noexcept override; };", 0,
     "a final implementation without `virtual` is accepted"),
    ("struct Health { int points = 0; }; class Registry final { int x; };", 0,
     "plain data and a final service are accepted"),
    ("// class Actor { virtual void tick(); };\nstruct Ok {};", 0, "comments are ignored"),
    ("class PlayDriver { public: virtual Status tick() noexcept = 0; };", 0,
     "a declared host interface is exempt"),
    ("class Outer final { class Inner { virtual void think(); }; };", 2,
     "a nested type is checked as itself, and only once"),
]


def selftest() -> int:
    failures = 0
    for fixture, expected, claim in SELFTEST:
        found = check_text("fixture.h", fixture, set())
        if len(found) != expected:
            failures += 1
            print(f"selftest FAILED: {claim}: expected {expected} finding(s), got {len(found)}: "
                  f"{[str(f) for f in found]}", file=sys.stderr)
    if failures == 0:
        print(f"selftest: {len(SELFTEST)} fixtures, every rule fires and every control passes")
    return 1 if failures else 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parent.parent,
                        help="the gameplay source directory (default: src/gameplay)")
    parser.add_argument("--selftest", action="store_true")
    args = parser.parse_args(argv)
    if args.selftest:
        return selftest()
    findings = check_tree(args.root)
    for finding in findings:
        print(finding, file=sys.stderr)
    if findings:
        print(f"{len(findings)} finding(s): src/gameplay/ offers a game-object hierarchy",
              file=sys.stderr)
        return 1
    print(f"src/gameplay/: no hierarchy name, no virtual per-object tick, nothing meant to be "
          f"derived from but the {len(HOST_INTERFACES)} declared host interfaces")
    return 0


if __name__ == "__main__":
    sys.exit(main())
