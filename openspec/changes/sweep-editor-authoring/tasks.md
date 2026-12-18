# Tasks

## 1. Distinct worlds

- [x] 1.1 `integration.editor_worlds`: authored world, VFX preview session and play session alive
      together; distinct identities, schedules, mutation and persistence
- [x] 1.2 Mutation proofs (play restore skipped; preview step ignoring its interval)

## 2. Forbidden editor application patterns

- [x] 2.1 `forbidden_patterns.rs`: a rule per spec bullet, a fixture per rule, run over the workspace
- [x] 2.2 Fix every finding on the real tree: the per-frame disk reads, `std::fs` on the UI thread,
      the shell-built asset catalogues, and the raw-pointer operation identity
- [x] 2.3 `ProjectFiles` snapshot with event-driven revalidation; the shell reads through it
- [x] 2.4 Show the audit red on the previous main, and each rule's removal turning its fixture green

## 3. The game-author loop

- [x] 3.1 `scene.add-component`, `scene.remove-component`, `scene.set-field`, and
      `Document::remove_component`
- [x] 3.2 `a_game_author_builds_a_level.rs`: author, undo/redo, delete, save, reopen byte-stable,
      play
- [x] 3.3 Add the requirement to `editor-documents-and-transactions` and map it

## 4. The record

- [x] 4.1 Answer both `exempt:m11e` requirements with evidence; record the three rows Complete
- [x] 4.2 Regenerate the 1.0 record, the capability lists and the open debts; update README counts
- [x] 4.3 Document the commands, the snapshot and the audit in `editor/README.md`
