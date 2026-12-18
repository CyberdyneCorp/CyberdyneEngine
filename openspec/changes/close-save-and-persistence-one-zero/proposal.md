# Close save-and-persistence for 1.0: identity, snapshots, the load driver, plugin state, a fixture save

## Why

`save-and-persistence` has been demoted twice (M9, M10). `implement-m11e-ship` task 6.3 requires a
row in that position to be re-scoped through a change against its own specification before it is
recorded either way, and the approved M11.e triage splits it: build six requirements, defer two to
M14 (the save journal shared with the editor, and a database-backed server backend, already in
`docs/roadmap/deferrals.toml`). Sealed saves landed with `adopt-mbedtls-crypto`. Five requirements
were still answered by an `exempt:m11e` that 1.0 cannot carry:

- **Persistent identity**: nothing showed a saved reference into an unloaded region coming back
  resolvable when that region loads.
- **Consistent snapshots and background writing**: the capture copied the whole overlay on the main
  thread rather than versioning the chunks that hold persistent state, nothing budgeted it, and
  `SaveService` never cleared the dirty flags it had committed, so every autosave rewrote every
  region ever touched.
- **The load pipeline**: the ordered sequence (manifest, compatibility, scopes, session, world index,
  streaming, deltas on activation, participants, resume) was assembled by `samples/06-open-world`,
  not offered by the engine.
- **Plugin-owned state**: ownership was a per-save plugin list that nothing filled in; no record
  said which plugin owned it, and no load could keep an optional plugin's state while the plugin was
  disabled.
- **Save performance and testing**: no save-as-fixture test loaded a committed save and played on.

A game author meets each of these: quest targets in unloaded regions, autosaves that stall or grow,
a loading screen, mods that come and go, and a player's old save after an update.

Two defects in the journal came out while building this, each with a regression case:

- A journal save appended dirty regions only, so a scope fragment change between checkpoints (a
  setting, a quest's progress) reported success and was not in the save.
- A journal entry did not record its simulation point, so a load replaying it, and the base a
  compaction folded it into, reported the checkpoint's tick rather than the last change's.

## What changes

- `cy/save/overlay.h`: every region and fragment carries a `Version` stamped by each change to its
  persistent state. `Overlay::refresh_snapshot()` makes a snapshot equal to the overlay by copying
  only regions and fragments whose version moved (`SnapshotReport`). `clear_dirty_committed()`
  clears exactly what a committed snapshot holds at the version it holds it. `declare_owner()` and
  `owner_of()` attribute a record type to a `PluginRequirement` (name, version, optional).
- `cy/save/service.h`: `SaveService` keeps one snapshot for its life and refreshes it.
  `CaptureBudget`, `last_capture()` and `captures_over_budget()` report the main-thread cost.
  `clear_committed()` clears the flags of what the last committed save captured.
- `cy/save/container.h`: format 2 adds a record-owner record before each attributed payload record.
  A chunk is written at the lowest format that reads it, so a save with no plugin keeps its format-1
  bytes. The manifest's plugin inventory is derived from the attributions.
  `LoadPolicy::preserve_absent_optional_plugins` loads a save whose optional plugin is absent and
  carries that plugin's records through. `LoadPolicy::scopes` loads chosen scopes only, without
  reading the other chunks. `LoadReport` gains `generation`, `records_attributed` and
  `plugins_preserved`.
- `cy/save/archive.h`: journal appends carry dirty scope fragments and the append's simulation
  point.
- `cy/world/persistence/load_pipeline.h` (new): `world::SaveLoader` runs the specification's stages
  over a `SaveArchive`, a `WorldStreaming` and the world's `PersistenceOverlay`. It has three game
  hooks: construct the session, begin streaming, restore participants. It publishes nothing itself.
  `WorldStreaming::activation_of()` and `cooked_of()` give a reference resolver the streamed cells.
  `PersistenceOverlay::clear()` is new.
- Suites: two cases in `integration.save_service`; the journal regressions and the plugin round
  trip in `integration.save_archive`; per-record attribution and the required-plugin refusal in
  `unit.save`; new `integration.save_fixture` over the frozen `src/save/tests/data/play-campaign/`;
  new `integration.world_save_load`; a quest-reference case in `integration.gameplay_world`.
- The specification: the five requirements gain scenarios naming what is built. No requirement is
  removed or loosened.
- `tools/roadmap/requirements-coverage.toml`: the five requirements answered. The row stays
  **Working** with its M14 deferral (a Complete row cannot carry one), and
  `just roadmap-one-zero check` no longer names it.

## Impact

`save-and-persistence`, `world-partition-and-streaming` (additive accessors), `gameplay-framework`
(one test case). No C ABI change. Saves written before this change load unchanged. A save that
attributes a record to a plugin is refused by an older build as a newer format, by name.
Mutation proofs: `evidence/falsification.txt`.
