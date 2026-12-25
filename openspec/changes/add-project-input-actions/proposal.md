# Proposal

## Why

Play and packaged worlds give every project the same seven input actions on the same keys. A game that
needs another action, or another key, can only be made by changing the engine.

## What changes

- **A project declares its own actions** in `game/input/actions.cyinput`: buttons and one or two axes, bound
  to the keyboard, the mouse and a gamepad, with composites such as four keys for a direction. A behaviour
  asks for one by name, as before.
- **Play and the package read the same file with the same code.** A file that cannot be read stops both, by
  its name and line. Nothing falls back to the engine's actions.
- **An Input Actions panel** adds, renames and removes actions and binds a key by pressing it. It shows a
  control two actions share. Every edit is an undoable command that scripts and agents have too.
- **An edit counts from the next Play**, without restarting the editor.
- The digit and function keys have names, so they can be bound. No existing key's code changes.
- A project without the file keeps the engine's seven, unchanged.

## Impact

- Specs: `input-and-actions`, `editor-architecture`, `build-and-packaging`.
- The `.cyinput` format is the one `tools/import` already cooks. Its cook is stricter in two ways: a number
  has to be a finite decimal, and a binding with no control is refused at its own line, not the file's last.
- Builds on `play-with-keyboard-and-mouse`.
