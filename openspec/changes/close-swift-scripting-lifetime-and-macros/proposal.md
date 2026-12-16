# swift-scripting: diagnose non-representable exports, catch a destroyed handle and an escaped view, and check a packaged game's Swift runtime

## Why

Four of `swift-scripting`'s requirements were answered by an `exempt:m11e` that 1.0 cannot carry.
`@Behaviour` refused an exported `let` but not an exported type the ABI cannot carry, so
`@Export var target: Turret?` reached the type checker as an unsatisfied generic requirement on a
property wrapper rather than as an explanation. And the lifetime rules had no case: nothing read a
destroyed entity through a behaviour's handle, and `EscapeGuard` only logged a use of a chunk view
after its iteration ended, still handing out the pointer, and did not notice a structural change in
the middle of a system's run. Packaging already placed a development module's Swift runtime beside
it (issue #87), but nothing checked a packaged game: that the engine executable in the archive
links no Swift library while the archive carries what the module needs. And the package's claim to
work with standard tooling was exercised only through SwiftPM: neither SourceKit-LSP nor Xcode had
ever been pointed at a game package.

## What changes

- `@Behaviour` emits `behaviourExportNotRepresentable` at an `@Export` binding whose written type is
  not one of `Exportable`'s conformers, and leaves it out of `exportedNames`.
- `EscapeGuard` takes the world's structural epoch: `ChunkView.array(_:)` answers nil, with an error
  naming the system, when the iteration ended or when `world_epoch` moved since the view was made.
  The engine's system thunk builds every guard with the bound world's epoch.
- Tests: `BehaviourExportTypeTests` (MacroExpansionTests.swift), `LifetimeTests.swift`, and the
  engine half in `unit.abi` ("a destroyed entity's component is NOT_FOUND, and a borrow of it is
  stale").
- smoke.ship_games act 7: for each Swift game's unpacked artefact, the engine executable's load
  commands name no libswift*, and every Swift library the module needs is in the archive beside it
  (or the operating system's /usr/lib/swift on macOS), or none for a static runtime.
- `integration.swift_sourcekit_lsp`: SourceKit-LSP resolves the `Behaviour` a game's class inherits
  to CyberdyneKit's source. `integration.swift_xcodebuild` (macOS): `xcodebuild` builds the game
  package. Both run over the reload fixture's generated package.
- docs/guides/swift.md: the exportable set includes `Fixed`; the new diagnostic; what an escaped
  view answers.
- Coverage: "Declarative registration via macros" and "Memory and lifetime rules" answered by
  `gate:swift-api`; "Swift is a consumer of the ABI, not a dependency of the core" by
  `gate:build-and-test` (smoke.ship_games under `just test-all`), and "CyberdyneKit package" by the
  same gate (the two tooling checks). docs/guides/shipping.md names the act.

## Impact

`swift-scripting` only. No ABI change. Mutation proofs: `evidence/falsification.txt`.
