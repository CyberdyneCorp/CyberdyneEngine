# Proposal

## Why

`docs/ROADMAP.md` (M11.e) asks the sweep for "every remaining requirement, or an explicitly recorded
deferral with its re-entry point". This change sweeps `shader-system`'s 14 requirements under the
bar task 6.1a set: a mapping is done when deleting the behaviour its requirement names turns the
named case red.

M11.c already recorded the three exemptions: the compilation pipeline's step 4, hot reload in a
viewport, and the visual material editor. Those stand unchanged. The committed-header gate keeps its
own negative cases. Nothing yet proved that the ten `test:` mappings would fail if their behaviour
were deleted.

## What Changes

- `evidence/mutate.py` deletes the behaviour behind each of the ten mappings and records the named
  case red in `evidence/falsification.txt`.
- Two mutations were first written against behaviour their case does not exercise, and both
  survived. Each was replaced by a mutation of the requirement's own clause:
  - Forcing the reload request's stage changed nothing, because the module states its own stage.
    It was replaced by a reload that skips compute modules.
  - Dropping the empty-struct trailers changed nothing, because the current Slang accepts an empty
    struct. It was replaced by a prelude that does not import `cy.material`.
- `tools/roadmap/requirements-coverage.toml`: each kept note cites its mutation.

The tier does not move: the row stays Working, because it keeps three exemptions.

| Row | test / gate / exempt before | after |
|---|---|---|
| shader-system | 10 / 1 / 3 | 10 / 1 / 3 |

## Impact

- `tools/roadmap/requirements-coverage.toml` and `openspec/changes/implement-m11e-ship/tasks.md`.
- No code, ABI, schema or format change.
