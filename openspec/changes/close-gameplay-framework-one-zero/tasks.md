# Tasks

## 1. Gameplay lifecycle and death

- [x] 1.1 `Lifecycle`: `defeat()`, `despawn()` with `DespawnReason` (six causes and a tag), `record_departures()`, observers, `flush()`
- [x] 1.2 `unload_cell()` over `world::CellActivation`, reporting `StreamedOut`
- [x] 1.3 Cases: the wreck remains and dies once; the reason carries a tag; a cell unloads with no death (`integration.gameplay_world`)

## 2. Gameplay references

- [x] 2.1 `world::CellActivation::persistent_ids()`, parallel to `entities()`
- [x] 2.2 `GameplayReference` and `ReferenceResolver` over the catalogue, the published cells and the overlay
- [x] 2.3 Case: not resident after an unload, destroyed after a recorded removal, unknown when uncatalogued, the same object after a committed save loaded into a fresh world

## 3. Participants, players, and local players

- [x] 3.1 `LocalPlayers` and `split_screen()`
- [x] 3.2 Cases: two local players own distinct viewports, input users and listeners and a remote participant gets none; a respawned avatar leaves the participant and its player fragments unchanged

## 4. Concepts and scope

- [x] 4.1 Case: a character is a composition and a role is a query
- [x] 4.2 `tools/check_no_hierarchy.py` with a selftest, as `unit.gameplay_no_hierarchy`
- [x] 4.3 Two probes and `tools/check_no_abilities.py`, as `unit.gameplay_without_abilities`

## 5. Record

- [x] 5.1 Coverage entries for the five requirements; the command-stream gate names the two checks
- [x] 5.2 Mutation proofs in `evidence/falsification.txt`
- [x] 5.3 `src/gameplay/README.md`
