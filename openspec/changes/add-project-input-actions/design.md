# Design

## The format is the one there was

`.cyinput` is versioned, holds everything the input server binds, is cooked by `cy::input::cook` and is read
back by `install_input_tables`. A second format for the editor would be a second meaning of the same words.
Three things are fixed on top of it:

- **One place:** `game/input/actions.cyinput`, with its identity manifest `actions.cyinput-ids` beside it.
- **One reader:** `cy::import::cook_project_input`. The editor's runtime calls it at Play and the world cook
  when packaging. It installs the tables in a server of its own before answering, so whatever a game would
  refuse is refused there.
- **Three answers:** no file means the engine's seven; a good file means its actions and nothing else; any
  other is refused, by file and line.

## A project's file replaces the seven

Adding to them would leave actions nobody can see or remove. So that nothing breaks on the day a project asks
for its own, the editor starts the file from the seven, with the numbers the engine gives them. A test holds
the two equal: names, numbers, bindings.

## An action is its number

A player's saved rebinding names an action by number. The manifest gives each one, a rename keeps it, and a
removed action's stays as `removed` so that no later action gets it. The map and the manifest are therefore
one edit: one transaction holds both, and a failed save puts both back.

Removing the whole map removes the manifest too, and with it the record of what was given out. Undo brings
both back; a map created again starts from the seven's numbers.

## The first context is the one a game starts with

The host pushes the file's first context. Others are registered, and a behaviour pushes them by name. The
panel shows their bindings and keeps them, and does not add contexts.

## The editor edits lines

The editor reads the text into a model that remembers which line everything came from, and an edit changes
those lines. Comments, order, and triggers or processors the panel has no control for all survive, and a
diff shows the one change.

That makes two readers of one format, in C++ and Rust. `tools/import/tests/data/input_map_cases.txt` holds
them together: every case is accepted by both, or refused by both on the same line.

## Reserved controls

Escape gives the mouse back in the editor and pauses a packaged game; Start pauses it too. The commands refuse
to bind them. A file that does so by hand is read, and the panel says why the binding is a bad one.

A control two actions of one context share is shown and not refused: "interact" and "open" on one key can be
what an author wants.

## Pressing a key

The window hands the panel's capture each frame's events before the interface reads them, as it does for the
Game view. The bound key runs no shortcut and types nothing, and neither do its repeats until it is
released. The editor reads no gamepad, so gamepad controls, and the mouse's, are chosen from a list.

## The next Play

The runtime rebuilds its input server at each Play, at the same address, so nothing of the last session's
actions, contexts or held keys is left. A game that is running keeps what it started with.

## Keys without a name

The key codes for digits and F1–F12 existed and the platform backends sent them. Only the names were missing.
Codes are what recordings and cooked maps hold, and a test pins them.
