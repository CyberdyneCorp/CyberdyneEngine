# Tasks

## 1. Re-scope against the specification (implement-m11e-ship task 6.3)

- [x] 1.1 Read the eight open requirements against the tree; build six, keep the two M14 deferrals
- [x] 1.2 Scenarios added to Persistent identity, Consistent snapshots, The load pipeline,
      Plugin-owned state, Save performance and testing

## 2. Versioned snapshots

- [x] 2.1 `Region::version`, `Fragment::version`, a per-overlay clock and lineage
- [x] 2.2 `Overlay::refresh_snapshot()` and `SnapshotReport`
- [x] 2.3 `Overlay::clear_dirty_committed()`, `SaveService::clear_committed()`
- [x] 2.4 `CaptureBudget`, `last_capture()`, `captures_over_budget()`
- [x] 2.5 Cases: a capture copies only moved regions within budget; a change made mid-write stays
      dirty (`integration.save_service`)

## 3. The load driver

- [x] 3.1 `LoadPolicy::scopes`, `LoadReport::generation`
- [x] 3.2 `world::SaveLoader`, `LoadStage`, `LoadHooks`, `LoadSummary`
- [x] 3.3 `WorldStreaming::activation_of()` / `cooked_of()`, `PersistenceOverlay::clear()`
- [x] 3.4 Cases: a 4096-cell world loads by streaming with deltas applied on activation; a refused
      load names its stage and applies nothing (`integration.world_save_load`)
- [x] 3.5 Case: a saved quest's reference into an unloaded region resolves when the region loads
      (`integration.gameplay_world`)

## 4. Plugin-owned state

- [x] 4.1 `PluginRequirement::optional`, `Overlay::declare_owner()` / `owner_of()`
- [x] 4.2 Format 2 record-owner record; chunks written at the lowest readable format
- [x] 4.3 Manifest inventory from the attributions; `preserve_absent_optional_plugins`
- [x] 4.4 Cases: records name their plugin (`unit.save`); a required plugin is refused under
      preservation (`unit.save`); an optional plugin's state survives disable and re-enable
      (`integration.save_archive`)

## 5. Journal defects

- [x] 5.1 Journal appends carry dirty scope fragments (regression case)
- [x] 5.2 Journal entries carry their simulation point (regression case)

## 6. Save-as-fixture

- [x] 6.1 Frozen `src/save/tests/data/play-campaign/`, written by an 11.4.0 build at schema 1
- [x] 6.2 `integration.save_fixture`: load, migrate, 600 ticks of play, autosaves, compactions,
      reloads

## 7. Record

- [x] 7.1 Coverage entries for the five requirements
- [x] 7.2 Mutation proofs in `evidence/falsification.txt`
- [x] 7.3 `src/save/README.md`, `src/world/persistence/README.md`
