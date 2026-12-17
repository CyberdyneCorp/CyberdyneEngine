# Close gameplay-framework for 1.0: death, references, local players, and the framework's scope

## Why

M11.e's sweep demoted `gameplay-framework` from Complete and deferred four of its requirements to
M12 (spawn policies, networked commands, behaviours compiled to systems, the forbidden-pattern
audit), which the RTS slice is the consumer of. Five more were left answered by an `exempt:m11e`
that 1.0 cannot carry: nothing separated gameplay death from destruction or told a unit dying from a
region unloading, no gameplay reference resolved by persistent identity, a local player was an index
with no viewport, input user or listener, nothing checked that the engine offers no game-object base
type, and nothing proved a game without abilities links none of their code. A game author writing an
RTS meets every one of those on the first day: wrecks, objectives that point into unloaded regions,
split-screen skirmish, and a build that should not pay for systems it does not use.

## What changes

- `cy/gameplay/lifecycle.h`: `Lifecycle` queues `defeat()` (gameplay death: the death observers run
  and a declared marker component is added, the entity stays) and `despawn()` with a structured
  `DespawnReason` — six causes, refined by a gameplay tag — applied at `flush()`. Only `Destroyed`
  of an undefeated entity is a death. `unload_cell()` withdraws a published `world::CellActivation`
  and reports its entities as `StreamedOut`, running no death logic.
- `cy/gameplay/references.h`: `GameplayReference` (a `world::PersistentId`, never an entity) and
  `ReferenceResolver`, which answers resolved, not resident, destroyed or unknown from the cooked
  cell catalogue, the published cells and the persistence overlay, without blocking.
  `world::CellActivation::persistent_ids()` exposes each published entity's identity.
- `cy/gameplay/local_players.h`: `LocalPlayers` gives each local human a viewport, an input user
  index and a listener slot, refuses sharing any of them and refuses a remote participant;
  `split_screen()` lays out one to four viewports.
- `cy::gameplay` depends on `cy::world` (same layer, headless).
- Checks: `unit.gameplay_no_hierarchy` (no Actor/Pawn/Character type, no virtual per-object tick,
  nothing polymorphic left open but two declared host seams; with a selftest) and
  `unit.gameplay_without_abilities` (a gameplay-only probe carries no `cy::gameplay::abilities`
  symbol; the same probe with abilities does).
- Suites: five cases in `unit.gameplay_core`, and `integration.gameplay_world` over real cooked
  cells and a committed save.
- `tools/roadmap/requirements-coverage.toml`: the five requirements answered; the row stays Working
  with its M12 deferral, and `just roadmap-one-zero check` no longer names it.

## Impact

`gameplay-framework` only. No ABI change. Mutation proofs: `evidence/falsification.txt`.
