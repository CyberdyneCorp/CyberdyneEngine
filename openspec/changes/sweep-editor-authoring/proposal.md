# Proposal

## Why

M12 is a game authored in the Rust editor. The author opens a project, creates and deletes entities,
gives them components (including the behaviour that runs their code), sets fields, undoes and redoes,
saves, reloads the same bytes, and presses play. Three M11.e rows stand between the editor and that
loop. Each was Working with requirements answered by `exempt:m11e`:

- `editor-documents-and-transactions`: "Authoring, preview, and runtime worlds are distinct" had no
  test that held all three worlds alive at once through the editor bridge.
- `editor-rust-application`: "Forbidden editor application patterns" had layering and unsafe audits,
  but no check for a shell-owned service, view-model authority, a UI-thread provider call or ad-hoc
  engine FFI.
- `project-and-plugins`: 11 of 11 requirements were already mapped. The row was never recorded
  Complete.

Writing the game-author loop as a test exposed a gap in the editor itself. There was no command to
give an entity a component unless a dedicated command for that component existed: body, collider,
light, camera or mesh. Nothing could attach a `ScriptBehaviour`, so no level authored in the editor
could run game code.

## What Changes

- **Component commands.** `scene.add-component`, `scene.remove-component` and `scene.set-field`
  (`cy-editor-services::components`) work on any component type the world's schema declares, by
  name:
  - Each is one undoable transaction.
  - Field values are read from text against the field's declared kind.
  - A world declares `ScriptBehaviour` the first time it is used.
  - `Document::remove_component` records the values it removes, so undo is exact.
- **Distinct worlds.** `integration.editor_worlds` holds the authored world, a VFX preview session
  and a play session at once. It requires distinct identities, independent clocks, independent
  mutation, and exact authored bytes after the preview closes and play stops.
- **Forbidden-pattern audit.** `cy-editor-app/tests/forbidden_patterns.rs` has one rule per pattern
  the specification lists, and a fixture workspace per pattern that the rule must reject. It runs
  over the real workspace in `just build-editor-check`.
  - Run against the previous main, the audit reported 30 findings.
  - All are fixed:
    - Shell panels and `app.rs` read or walked project files on every frame.
    - The material graph used `std::fs` on the UI thread.
    - Two graph panels each built an empty `AssetCatalogueService`, so asset-typed properties listed
      no project assets.
    - The agent session identified operations by `Arc` address, which the allocator reuses.
- **Project file snapshot.** `ProjectFiles` is the snapshot panels now read from. It is re-checked
  on events (commands, intents, settled requests, reloads, operations, focus, Refresh) and never on
  an idle frame.
- **Spec.** `editor-documents-and-transactions` gains "Components are authored by the schema's
  names".
- **Record.** All three rows move to **Complete**:

| Row | Requirements | exempt before | after |
|---|---|---|---|
| `editor-documents-and-transactions` | 13 | 1 | 0 |
| `editor-rust-application` | 16 | 1 | 0 |
| `project-and-plugins` | 11 | 0 | 0 |

## Impact

- Editor crates: `cy-editor-services`, `cy-editor-documents`, `cy-editor-shell`, `cy-editor-agent`
  and the `cy-editor-app` tests.
- Engine tests: `src/editor_backend` (test only; no engine code changes).
- No C ABI change.
