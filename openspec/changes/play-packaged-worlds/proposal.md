# Proposal

## Why

A world made in the editor can be packaged with its terrain, roads, plants and sky, and the result can
only be flown through. Its rigid bodies hang where they were placed, its `ScriptBehaviour` components are
dropped, and there is no player. The editor's Play mode runs those scripts and bodies, on ground that is
drawn and not solid, and hears no input. An author cannot ship what they made, and cannot fully try it
either.

## What changes

- **One runtime plays an authored world.** `cy::game-backend-play` runs a world's behaviours, bodies,
  ground, input and camera over a `PlaySession`. The editor's Play mode and a packaged world both use it.
- **Play mode gains what a game needs**: solid terrain with its roads and holes, input actions, physics
  queries and forces, character controllers, collision events, a camera a behaviour drives, node paths,
  and `onEnterTree`, `onReady` and `onEnable`.
- **A package carries the game.** Packaging a world whose nodes have behaviours compiles the project's
  Swift with the pinned toolchain's own runtime linked in, and ships one library. No source and no
  compiler go with it.
- **A package that cannot run says so before play starts**, naming the behaviour, the node, the export or
  the library.
- An example project, `samples/17-authored-world/playable/`: a hill with a road and a pit, plants, crates,
  a gate, and a player, driven by three behaviours.

## Impact

- Specs: `gameplay-framework`, `build-and-packaging`, `swift-scripting`.
- The C ABI does not change.
- Builds on `package-painted-foliage`.
