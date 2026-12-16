# swift-scripting: diagnose non-representable exports, and catch a destroyed handle and an escaped view

## Why

Two of `swift-scripting`'s requirements were answered by an `exempt:m11e` that 1.0 cannot carry.
`@Behaviour` refused an exported `let` but not an exported type the ABI cannot carry, so
`@Export var target: Turret?` reached the type checker as an unsatisfied generic requirement on a
property wrapper rather than as an explanation. And the lifetime rules had no case: nothing read a
destroyed entity through a behaviour's handle, and `EscapeGuard` only logged a use of a chunk view
after its iteration ended, still handing out the pointer, and did not notice a structural change in
the middle of a system's run.

## What changes

- `@Behaviour` emits `behaviourExportNotRepresentable` at an `@Export` binding whose written type is
  not one of `Exportable`'s conformers, and leaves it out of `exportedNames`.
- `EscapeGuard` takes the world's structural epoch: `ChunkView.array(_:)` answers nil, with an error
  naming the system, when the iteration ended or when `world_epoch` moved since the view was made.
  The engine's system thunk builds every guard with the bound world's epoch.
- Tests: `BehaviourExportTypeTests` (MacroExpansionTests.swift), `LifetimeTests.swift`, and the
  engine half in `unit.abi` ("a destroyed entity's component is NOT_FOUND, and a borrow of it is
  stale").
- docs/guides/swift.md: the exportable set includes `Fixed`; the new diagnostic; what an escaped
  view answers.
- Coverage: "Declarative registration via macros" and "Memory and lifetime rules" answered by
  `gate:swift-api`.

## Impact

`swift-scripting` only. No ABI change. Mutation proofs: `evidence/falsification.txt`.
