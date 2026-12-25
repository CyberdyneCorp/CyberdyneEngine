# Proposal

## Why

Play in the editor runs a world with the code a packaged game runs, and hears nothing a person presses.
`Input.action` answers and stays at rest, so a level with a player can only be tried by packaging it.

## What changes

- **Clicking the Game view while a world plays gives the game the keyboard and mouse.** The cursor is
  hidden and held, and the same actions reach the same behaviours as in the package.
- **Escape gives them back.** So does pausing, stopping, leaving the window, a dialogue, a hidden Game view
  and an engine that dies. Whatever was held is released, and the cursor returns to where it was.
- **While the game has them the editor does not.** No shortcut, text field or panel sees a key meant for the
  game, and the game sees none meant for the editor.
- One new message on the editor's socket, `PlayInput`, with a schema version of its own.

## Impact

- Specs: `live-editing`, `editor-viewport-and-gizmos`.
- `cy::game_backend::RemoteInput` is new. The C ABI and the mapping onto actions do not change.
- Builds on `play-packaged-worlds`.
