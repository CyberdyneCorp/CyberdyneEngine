# The 1.0 record: a deferral register and the check that reads it

## Why

M11.e's exit criteria require every capability to be Complete or deferred with a re-entry point,
"checked by a criterion that names the offending row rather than by a document asserting it", and
every requirement to map to a test, a gate or a recorded exemption. The check written into
`m11e.toml` did neither. `m11e:one-point-oh-record` counted a row as deferred when its name appeared
in backticks anywhere in `docs/roadmap/risks.md`, so prose about a row counted as deferring it.
`m11e:one-point-oh-record-states-what-it-is-not` looked for a hand-written
`docs/roadmap/release-1.0.md`. And `m11e:every-requirement-maps` ran `just quality-requirements
--all`, which `requirements.py` refused at argument parsing because it took only named rows.

There was also nowhere to record a deferral as data. A sweep that defers a requirement could only
write `exempt:m11e` beside it, which parks it at the rung that has to close it.

## What changes

- **`docs/roadmap/deferrals.toml`, the deferral register.** One `[[deferral]]` per capability
  holds the three parts `delivery-roadmap` requires: `unmet`, `reason` and `returns_when`. It also
  holds `reenters_at`, `owner` and `recorded_at`, and an optional `requirements` list that narrows
  the deferral to named requirements of the row. `tools/roadmap/one_zero.py` refuses an entry that:
  - misses a part, or has a part under 40 characters;
  - gives a schedule as its reason, or a date as its condition;
  - names a requirement the row does not have, or an owner with no specification;
  - re-enters at a rung that is not after M11.e, lacks a gate, a ledger or a change directory, or
    whose gate is already green;
  - was recorded by a rung below M11.e;
  - repeats a capability another entry already defers.
  `just roadmap-status` validates the register on every pull request.
- **`just roadmap-one-zero check`, the 1.0 gate**, now the body of `m11e:one-point-oh-record`. It
  names each capability that is:
  - below Complete with no deferral;
  - Complete with no ledger criterion expecting it at Complete;
  - Complete while a deferral names it, or while an exemption answers one of its requirements.

  It also names each requirement that is:
  - mapped to nothing, or to evidence that is not in the tree;
  - exempted to a rung at or before 1.0;
  - exempted past 1.0 with no deferral naming it, or at a rung other than the one its deferral
    re-enters at;
  - answered by a map entry for a requirement the specification no longer asks.

  It is an M11.e exit criterion and not a merge gate, and it is red today.
- **`docs/roadmap/1.0-record.md` is generated** from the status record, the register, the
  requirement map's exemptions and the release version. It states what 1.0 is and what it is not,
  lists every row with its tier and its standing at 1.0, and gives every deferral in full.
  `just roadmap-status --write-lists` rewrites it with the matrix's lists, and `roadmap-status`
  fails when it is stale. `m11e:one-point-oh-record-states-what-it-is-not` checks the committed
  document: it must be current, carry both halves, and hold a row for every capability.
- **`m11e:every-deferral-carries-its-three-parts`** now validates the register beside the debt
  register it already checked.
- **`m11e:xr-prerequisites-still-pass`** named suites that do not exist (`unit.xr`,
  `integration.xr_prerequisites`), so it could not pass. It now runs `render.xr_prerequisites`'s
  three cases, and it requires `xr-support`'s deferral to record the half of the frame-timing seam
  that does not hold: `cy::Runtime::tick()` takes no predicted display time.
- **`requirements.py --all`** audits every row with a specification, so
  `m11e:every-requirement-maps` runs.
- **The two deferrals already decided** by `implement-m13-after-one-point-oh` are recorded in the
  register: `xr-support`'s four planned requirements and three of `ml-inference`'s. Their seven
  coverage entries move from `exempt:m11e` to `exempt:m13`, the rung that change named.

## Impact

- `delivery-roadmap`: deferrals are validated data, and the 1.0 record is generated from them.
- Tooling: `tools/roadmap/one_zero.py` (new), `roadmap.py`, `requirements.py`, `selftest.py`,
  `just/roadmap.just`, `tools/roadmap/milestones/m11e.toml`, `falsifiability.toml`.
- Data: `docs/roadmap/deferrals.toml` (new), `docs/roadmap/1.0-record.md` (new, generated), and
  seven entries of `tools/roadmap/requirements-coverage.toml`.
- No engine code, no ABI.
