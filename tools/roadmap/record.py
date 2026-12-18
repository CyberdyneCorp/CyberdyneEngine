"""The status record: docs/roadmap/status.yaml, and its agreement with openspec/specs/.

Task 4.3.1 and 4.3.2. `delivery-roadmap` requires exactly one authoritative record of per-capability
implementation status, reported by a recipe rather than read by hand, and requires that recipe to
fail when the record and the specification set disagree. Drift is a build failure, not a note.

The record is read with a parser written here rather than with a YAML library, because this file is
a gate: it runs on every pull request, on three platforms, and it may not depend on a package that
happens to be installed. status.yaml is deliberately a restricted shape — `schema`, then
`capabilities`, then one two-space block per capability with three scalar keys — and anything
outside that shape is reported with its line number rather than quietly accepted.

Governed by: delivery-roadmap (Implementation status is recorded in one place).
"""

from __future__ import annotations

import re
from dataclasses import dataclass
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
DEFAULT_RECORD = REPO_ROOT / "docs" / "roadmap" / "status.yaml"
DEFAULT_SPECS = REPO_ROOT / "openspec" / "specs"

SCHEMA = 1
TIERS = ("none", "seed", "working", "complete")
TIER_LABEL = {"none": "not started", "seed": "seed", "working": "working", "complete": "complete"}
# The ladder, in order. It is written out rather than generated because it is no longer a range:
# `implement-m5b-operable` INSERTS M5.5 between M5 and M6 rather than renumbering M6 through M11, so
# that every existing reference to a later milestone stays valid. Its identifier is `m5b` and not
# `m5.5` because a milestone id is also a file name under `tools/roadmap/milestones/` and a record
# value, and a dot in either is a needless special case.
#
# The ORDER is the whole point of the tuple. `criteria.rung` reads its index to decide which closed
# milestones a ledger inherits, so `m5b` sitting between `m5` and `m6` is what makes M6's ledger
# inherit M5.5's criteria rather than rank below them. `m5b.toml`'s header asked for exactly this
# edit and said why it could not make it itself.
#
# A capability row in docs/roadmap/status.yaml that M5.5 advanced therefore names `M5B`.
#
# M11 IS SPLIT INTO FIVE, AND THE REASON IS A DIFFERENT ONE FROM M8's. `implement-m11-reach` task
# 0.1 answered the question the matrix had carried since M6: M11 completed SIXTY-FIVE of the
# seventy-six capabilities, seventeen of which arrived at M10's closing gate because a gate refused a
# claim rather than because anyone planned the work there. M8's rule is about RISK — a milestone
# blocked by its own spike contains two. M11's is about JUDGEMENT: a milestone whose scope cannot be
# judged by one closing artefact is several milestones sharing a number, because a gate that cannot
# name what it is looking at is not a gate. The five rungs are `m11a` Foundations (the seven
# inherited gaps and the frame budget), `m11b` Authoring (the editor, and a real game made in it),
# `m11c` Image (materials, shaders, and a beauty shot authored through that editor), `m11d` Desktop
# (the RHI interface, a native platform backend and a packaged sample) and `m11e` Ship (mobile,
# distribution and the 1.0 record). The ORDER is again the whole point, and it is the artefacts'
# dependency order rather than a size ordering.
#
# AND THEN M11.d's SPIKE MADE THE FIVE SIX. `m11d5` Backends sits between `m11d` and `m11e` and
# carries Metal and D3D12, which M11.d was written to deliver and which no machine this project
# works on can compile: this host is Linux, with one GPU vendor and no Apple toolchain. The rule is
# `delivery-roadmap`'s "A spike may resize a milestone as well as redirect it", the shape is M5.5's
# — an insertion rather than a renumbering, so every reference to M11.e stays valid — and the
# criterion no single leg can answer, the three-backend golden-image comparison, moved with its
# subject so the new rung cannot close on "it compiles somewhere".
#
# `m11` IS GONE FROM THIS TUPLE AND THAT IS DELIBERATE. `criteria._check_known_gap` refuses a
# `known_gap_closes` naming an identifier this tuple does not carry, so the seven inherited gaps had
# to be re-pointed at the rung that closes each in the SAME commit that replaced `m11` here. That
# coupling is a forcing function in the right direction: the ledgers stop loading if the two halves
# are separated. "M11" remains the name of the group everywhere it is written in prose.
#
# M8 IS SPLIT THE SAME WAY, and for a reason worth stating rather than repeating by habit.
# `split-m8-authorable-and-systems` divides it into `m8a` — a scene a person builds by hand:
# primitives, import from inside the editor, a body on an object, play mode — and `m8b`, everything
# that lowers through one graph IR. The rule it added to `delivery-roadmap` is the general form: a
# milestone whose artefact cannot be reached without its own risk spike succeeding, when some other
# coherent artefact could be reached without it, contains two. M8's settled half was blocked by an IR
# that seven consumers have to agree on, and nothing in the settled half is architecturally open.
MILESTONES = (
    "m0",
    "m1",
    "m2",
    "m3",
    "m4",
    "m5",
    "m5b",
    "m6",
    "m7",
    "m8a",
    "m8b",
    "m8c",
    "m9",
    "m10",
    "m11a",
    "m11b",
    "m11c",
    "m11d",
    "m11d5",
    "m11e",
    "m12",
    "m13",
    "m14",
)
ENTRY_KEYS = ("tier", "milestone", "change")


class RecordError(Exception):
    """A record that cannot be trusted to answer 'what is implemented today'."""


@dataclass(frozen=True)
class Entry:
    """One capability's line in the record."""

    capability: str
    tier: str
    milestone: str | None
    change: str | None

    @property
    def started(self) -> bool:
        return self.tier != "none"


@dataclass(frozen=True)
class Drift:
    """Where the record and the specification set disagree."""

    unrecorded: tuple[str, ...]  # a capability has a spec and no entry
    unspecified: tuple[str, ...]  # an entry names a capability with no spec

    def __bool__(self) -> bool:
        return bool(self.unrecorded or self.unspecified)


def _strip_comment(line: str) -> str:
    """Remove a trailing comment. A '#' only starts one at the beginning of a line or after space."""
    quote = ""
    for index, character in enumerate(line):
        if quote:
            quote = "" if character == quote else quote
        elif character in "\"'":
            quote = character
        elif character == "#" and (index == 0 or line[index - 1] in " \t"):
            return line[:index]
    return line


def _scalar(value: str) -> str | None:
    value = value.strip()
    if value in ("", "null", "~"):
        return None
    if len(value) >= 2 and value[0] == value[-1] and value[0] in "\"'":
        return value[1:-1]
    return value


class _Parser:
    """The line-by-line reader for the restricted shape status.yaml is written in.

    Three indents and nothing else: a top-level key, a capability at two spaces, one of its fields
    at four. Everything the shape does not allow is an error naming the line it was on.
    """

    def __init__(self) -> None:
        self.schema: int | None = None
        self.capabilities: dict[str, dict[str, str | None]] = {}
        self._current: str | None = None
        self._in_capabilities = False

    def feed(self, line: str, where: str) -> None:
        indent = len(line) - len(line.lstrip())
        key, separator, value = line.strip().partition(":")
        if not separator:
            raise RecordError(f"{where}: expected 'key: value', found {line.strip()!r}")
        if indent == 0:
            self._top_level(key, value, where)
        elif indent == 2 and self._in_capabilities:
            self._capability(key, where)
        elif indent == 4 and self._current is not None:
            self.capabilities[self._current][key] = _scalar(value)
        else:
            raise RecordError(f"{where}: unexpected indentation for {key!r}")

    def _top_level(self, key: str, value: str, where: str) -> None:
        self._in_capabilities = key == "capabilities"
        self._current = None
        if key == "schema":
            self.schema = int(_scalar(value) or 0)
        elif not self._in_capabilities:
            raise RecordError(f"{where}: unknown top-level key {key!r}")

    def _capability(self, key: str, where: str) -> None:
        if key in self.capabilities:
            raise RecordError(f"{where}: capability {key!r} is listed twice")
        self._current = key
        self.capabilities[key] = {}


def _parse(text: str, source: str) -> tuple[int | None, dict[str, dict[str, str | None]]]:
    parser = _Parser()
    for number, raw in enumerate(text.splitlines(), start=1):
        line = _strip_comment(raw).rstrip()
        if line.strip():
            parser.feed(line, f"{source}:{number}")
    return parser.schema, parser.capabilities


def _entry(capability: str, fields: dict[str, str | None], source: str) -> Entry:
    unknown = sorted(set(fields) - set(ENTRY_KEYS))
    if unknown:
        raise RecordError(f"{source}: {capability}: unknown key(s) {', '.join(unknown)}")
    missing = [key for key in ENTRY_KEYS if key not in fields]
    if missing:
        raise RecordError(f"{source}: {capability}: missing key(s) {', '.join(missing)}")

    tier = fields["tier"] or "none"
    if tier not in TIERS:
        raise RecordError(f"{source}: {capability}: tier {tier!r} is not one of {', '.join(TIERS)}")

    milestone, change = fields["milestone"], fields["change"]
    if milestone is not None and milestone.lower() not in MILESTONES:
        raise RecordError(f"{source}: {capability}: milestone {milestone!r} is not on the ladder")

    # A tier claim is traceable: delivery-roadmap requires the record to name the change that
    # advanced a capability, so an entry above 'none' that names neither is not a claim, it is a
    # rumour.
    if tier != "none" and (milestone is None or change is None):
        raise RecordError(
            f"{source}: {capability}: tier {tier!r} names no "
            f"{'milestone' if milestone is None else 'change'}"
        )
    if tier == "none" and (milestone is not None or change is not None):
        raise RecordError(f"{source}: {capability}: tier 'none' cannot name a milestone or a change")

    return Entry(capability=capability, tier=tier, milestone=milestone, change=change)


def load(record: Path = DEFAULT_RECORD) -> tuple[Entry, ...]:
    """Read and validate the record. Raises RecordError with a line reference on anything wrong."""
    if not record.is_file():
        raise RecordError(f"{record}: the status record does not exist")
    source = display(record)
    schema, capabilities = _parse(record.read_text(encoding="utf-8"), source)
    if schema != SCHEMA:
        raise RecordError(f"{source}: schema is {schema!r}, this tool reads schema {SCHEMA}")
    if not capabilities:
        raise RecordError(f"{source}: no capabilities are recorded")
    return tuple(_entry(name, fields, source) for name, fields in capabilities.items())


def specified(specs: Path = DEFAULT_SPECS) -> tuple[str, ...]:
    """Every capability with a specification: a directory under openspec/specs/ holding a spec.md."""
    if not specs.is_dir():
        raise RecordError(f"{specs}: the specification directory does not exist")
    return tuple(sorted(path.name for path in specs.iterdir() if (path / "spec.md").is_file()))


def drift(entries: tuple[Entry, ...], capabilities: tuple[str, ...]) -> Drift:
    """A capability added, renamed or removed without a record entry."""
    recorded = {entry.capability for entry in entries}
    return Drift(
        unrecorded=tuple(sorted(set(capabilities) - recorded)),
        unspecified=tuple(sorted(recorded - set(capabilities))),
    )


def display(path: Path) -> str:
    """A repository-relative path where possible: absolute paths in gate output are noise."""
    try:
        return str(path.resolve().relative_to(REPO_ROOT))
    except ValueError:
        return str(path)


# --- The three lists, generated rather than hand-maintained ----------------------------------------
#
# M9 TASK 7.6. `docs/roadmap/capability-matrix.md` carried three lists — Complete, Working, Seed —
# written out by hand at each gate. They were last refreshed at M7's, and by M9 they were three
# milestones stale: M8.b moved eleven capabilities and M8.c three, and none of it was in them.
# M8.c's closing gate found that by running `just roadmap-status` and reading, recorded it as a
# finding, and could not fix it inside its own scope; the fix it named is this one.
#
# A list a person retypes is a list that goes stale silently. A list a recipe renders is either
# current or a failing gate, and `just roadmap-status` is the recipe that already reads this record.
LISTS_BEGIN = "<!-- BEGIN generated by `just roadmap-status` — do not edit between these markers -->"
LISTS_END = "<!-- END generated -->"
LISTS_WIDTH = 100


def newest_rung(entries: tuple[Entry, ...]) -> str:
    """The furthest milestone any entry names. Derived, so the heading cannot be forgotten."""
    named = [entry.milestone.lower() for entry in entries if entry.milestone]
    known = [name for name in named if name in MILESTONES]
    return max(known, key=MILESTONES.index).upper() if known else "M0"


def render_lists(entries: tuple[Entry, ...]) -> str:
    """The Complete/Working/Seed lists, exactly as the matrix must carry them."""
    import textwrap

    rung = newest_rung(entries)
    started = [entry for entry in entries if entry.started]
    complete = [entry for entry in entries if entry.tier == "complete"]
    lines = [
        LISTS_BEGIN,
        "",
        f"As of {rung} {len(started)} capabilities have left `—`, and {len(complete)} have "
        "reached Complete.",
        "",
    ]
    for tier in ("complete", "working", "seed"):
        named = sorted(entry.capability for entry in entries if entry.tier == tier)
        body = ", ".join(f"`{name}`" for name in named) + "."
        head = f"- **{TIER_LABEL[tier].capitalize()} ({len(named)})**: "
        lines.extend(textwrap.wrap(head + body, width=LISTS_WIDTH, subsequent_indent="  ",
                                   break_long_words=False, break_on_hyphens=False))
    lines.extend(["", LISTS_END])
    return "\n".join(lines)


def lists_drift(document: Path, entries: tuple[Entry, ...]) -> str | None:
    """None when the document's generated block is current; otherwise what it should say."""
    if not document.is_file():
        raise RecordError(f"{document}: the document carrying the generated lists does not exist")
    text = document.read_text(encoding="utf-8")
    if LISTS_BEGIN not in text or LISTS_END not in text:
        raise RecordError(
            f"{display(document)}: the generated-list markers are gone. The block between "
            f"{LISTS_BEGIN!r} and {LISTS_END!r} is rendered from the record and may not be removed."
        )
    start = text.index(LISTS_BEGIN)
    end = text.index(LISTS_END) + len(LISTS_END)
    expected = render_lists(entries)
    return None if text[start:end] == expected else expected


def write_lists(document: Path, entries: tuple[Entry, ...]) -> bool:
    """Replace the generated block in place. Returns True when the document changed."""
    expected = lists_drift(document, entries)
    if expected is None:
        return False
    text = document.read_text(encoding="utf-8")
    start = text.index(LISTS_BEGIN)
    end = text.index(LISTS_END) + len(LISTS_END)
    document.write_text(text[:start] + expected + text[end:], encoding="utf-8")
    return True


# --- The README's headline counts, checked against the record ---------------------------------------
#
# README.md opens with how large the contract is and how much of it is done: "76 capabilities, 1,274
# requirements and 2,878 scenarios … Today 20 are Complete, 52 Working, 3 Seed and 1 not started".
# Every pull request that moved a tier retyped those numbers by hand, and a sentence a person retypes
# is a sentence that goes stale silently — the same failure the lists above were rendered to end.
# The numbers stay in prose rather than behind markers, so each one is located by the words around it,
# and a README that no longer carries one of these sentences is refused rather than skipped.
DEFAULT_README = REPO_ROOT / "README.md"

#: Each headline sentence: a pattern whose named groups are the counts it states, in any wrapping.
_README_SENTENCES = (
    r"\*\*(?P<capabilities>[\d,]+)\s+capabilities,\s+(?P<requirements>[\d,]+)\s+requirements\s+and"
    r"\s+(?P<scenarios>[\d,]+)\s+scenarios\*\*",
    r"Today\s+(?P<complete>\d+)\s+are\s+Complete,\s+(?P<working>\d+)\s+Working,\s+(?P<seed>\d+)"
    r"\s+Seed\s+and\s+(?P<none>\d+)\s+not\s+started",
    r"The\s+(?P<capabilities>\d+)\s+capabilities,\s+in\s+reading\s+order",
    r"specs/\s+\((?P<capabilities>\d+)\s+capabilities,",
)


def headline_counts(entries: tuple[Entry, ...], specs: Path = DEFAULT_SPECS) -> dict[str, int]:
    """What the README's headline must say: specification sizes, and how many rows hold each tier."""
    texts = [(specs / name / "spec.md").read_text(encoding="utf-8") for name in specified(specs)]
    counts = {
        "capabilities": len(texts),
        "requirements": sum(text.count("\n### Requirement:") for text in texts),
        "scenarios": sum(text.count("\n#### Scenario:") for text in texts),
    }
    counts.update({tier: sum(1 for entry in entries if entry.tier == tier) for tier in TIERS})
    return counts


def _render_count(stated: str, value: int) -> str:
    """The value written the way the README writes it: thousands separated once they appear."""
    return f"{value:,}" if "," in stated or value >= 1000 else str(value)


def _rewritten(text: str, counts: dict[str, int], source: str) -> tuple[str, list[str]]:
    """The README with every headline count replaced, and a line per count that was wrong."""
    stale: list[str] = []
    for sentence in _README_SENTENCES:
        match = re.search(sentence, text)
        if match is None:
            raise RecordError(f"{source}: the headline sentence matching {sentence!r} is gone; the "
                              "README's counts are checked against the record and may not be removed")
        pieces, cursor = [], match.start()
        for key, stated in match.groupdict().items():
            wanted = _render_count(stated, counts[key])
            if stated != wanted:
                stale.append(f"{key}: the README says {stated}, the record and specs say {wanted}")
            pieces.extend([text[cursor:match.start(key)], wanted])
            cursor = match.end(key)
        pieces.append(text[cursor:match.end()])
        text = text[:match.start()] + "".join(pieces) + text[match.end():]
    return text, stale


def readme_drift(readme: Path, counts: dict[str, int]) -> list[str]:
    """Every headline count the README states wrongly; empty when it is current."""
    if not readme.is_file():
        raise RecordError(f"{readme}: the README carrying the headline counts does not exist")
    return _rewritten(readme.read_text(encoding="utf-8"), counts, display(readme))[1]


def write_readme(readme: Path, counts: dict[str, int]) -> bool:
    """Rewrite the README's headline counts in place. Returns True when the document changed."""
    if not readme_drift(readme, counts):
        return False
    text = readme.read_text(encoding="utf-8")
    readme.write_text(_rewritten(text, counts, display(readme))[0], encoding="utf-8")
    return True
