# Proposal

## Why

M12 asks for a strategy game, and asks that making it finds what the engine cannot do. The engine's own
strategy game, `samples/13-rts-api`, has a C++ host written for it. A game made in the editor has no
host: it has what the editor's Play mode and `just package world` give every project. This is the first
step of that game, and what a player does in it is select soldiers and send them somewhere.

None of that was possible. A project's game could not read the pointer, or draw a box or a word on the
screen, or mark what is selected. The cursor was always taken. Two hundred units could be sent somewhere
only by two hundred path searches. And where the units could walk was wrong.

## What changes

- **`samples/12-rts/`, a game that is only a project of the editor**: a map with two bases and a ridge
  between them, two hundred soldiers, a strategy camera, selection by click and box, and orders. Its
  gameplay is Swift. It has no C++ of its own.
- **A game made in the editor has the pointer, an interface and selection marks**, in Play and in its
  package, from one implementation.
- **An input context says whether the cursor is free.**
- **A group of agents is sent to one place along one flow field** (C ABI 1.23, `NavAgent.move(_:to:)`),
  and each gets a place of its own to stand.
- **The baked mesh keeps the agent's radius off a wall with a flat top**, and a lookup on it no longer
  measures every polygon of a tile.
- **`scene.duplicate-entity`** makes copies of an entity in a grid, as one undo step.
- **A packaged game no longer copies every frame back from the device**, and says what it drew.

## Impact

- Specs: `navigation`, `gameplay-framework`, `input-and-actions`, `native-abi`, `swift-scripting`,
  `editor-documents-and-transactions`, `testing-and-quality`.
- C ABI 1.23 appends one function. The cooked input format goes to version 2.
- A navigation mesh baked by the engine's own back end is smaller round walls, ledges and holes than it was. An
  already baked one still loads, and is not reported stale: its sources have not changed. Bake it again to
  gain the difference. `samples/17-authored-world/playable` has been.
- Part of `implement-m12-the-game`, whose register lists what was found. That milestone's game criteria are
  not claimed here: there is no economy, no fight and no way to win.
