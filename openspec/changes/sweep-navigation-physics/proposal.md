# Proposal

## Why

`docs/ROADMAP.md` (M11.e) and `implement-m11e-ship` task 6.1a name `navigation` and `physics` as
the first rows of the requirement sweep, because the RTS the engine is about to carry stands on
them. Task 6.1a's map and task 6.1b's implementation left both rows answering every requirement
with a `test:` entry. The bar that task set is that a mapping is done only when deleting the
behaviour its requirement names turns the named case red, and only when the case observes the
WHOLE requirement. Read clause by clause against the tree, seven of the 33 do not meet it:

- `navigation` "Runtime mesh updates", "Navigation streaming", "Local avoidance", "Crowd
  simulation" and "Environment-driven navigation" each have a clause nothing implements: rebuilds
  on job workers with in-flight queries finishing against the previous version, a consumer of world
  cell lifecycle events, a parallel avoidance step, twenty thousand agents through that step, and a
  data-declared field-to-cost mapping.
- `physics` "Collision events" has no ECS event channel and no behaviour callback, and "Physics
  components" declares `CharacterBody` but the bridge only counts it as deferred.
- The "Many agents, one field" scenario — "20,000 agents ordered to the same destination" — was
  answered by a case that acquires one field twice.
- "Fixed-step integration" was answered by a case whose test loop does the stepping, and "Engine-owned
  physics interface" by a falling-body case that observes contact resolution rather than the interface.
- The "Moving platform" scenario's second half had no case, and writing one found a defect: the
  inherited-velocity policy was written into a velocity that `CharacterController::move()` then
  overwrote, so every policy behaved as `Discard`.

## What Changes

- `integration.navigation_fields` gains "twenty thousand agents ordered to one destination are
  guided by one field": twenty thousand field-following `NavAgent`s issue no path query, share one
  cached field, are each carried to the destination by it alone, and the field costs under a tenth
  of the queries it replaces, measured.
- `CharacterController` keeps what `inherit_platform_velocity` lends it: the horizontal part is
  carried every airborne step until landing, the vertical part is added once. The regression case
  "leaving a moving platform applies the configured inherited-velocity policy" in
  `integration.physics_behaviour` was red on the old code.
- `tools/roadmap/requirements-coverage.toml`: seven requirements become `exempt:m11e` with the
  missing clause and the case that would replace each exemption; Flow fields, Fixed-step
  integration and Engine-owned physics interface point at evidence that observes them; notes that
  described their case wrongly are corrected.
- `evidence/mutate.py` deletes the behaviour behind every kept `test:` mapping and records which
  named case went red in `evidence/falsification.txt`.
- The navigation fixture shares `cpu_millis()` between the crowd and field suites.

Tiers do not move: `navigation` and `physics` stay Working, because Complete needs every
requirement answered by a case that observes all of it, and seven do not have one yet.

## Impact

- `src/servers/physics/` (character controller), `src/navigation/tests/`,
  `src/servers/physics/tests/`.
- `tools/roadmap/requirements-coverage.toml`, `docs/ROADMAP.md`, `openspec/changes/implement-m11e-ship/tasks.md`,
  `src/navigation/README.md`, `src/servers/physics/README.md`.
- No ABI, schema or format change.
