# Proposal

## Why

A world made in the editor can animate a character with a baked rig and play visual effects. Packaged, it did
neither: a behaviour that attached an animator failed, and an effect was not drawn. The editor's Play mode
itself played the rigs and delivered their events, but the viewport went on drawing the character in its bind
pose: only the animation panel's preview was skinned.

## What changes

- **Play mode draws its animated characters**, each in the pose the last tick gave it.
- **A package holds the world's baked rigs and its effects.** The rigs are carried as the editor baked them. An
  effect is compiled when packaging, and its result stored; the game holds no effect compiler.
- **One implementation.** Rigs are played by `cy::game-backend-animation`'s `AuthoredAnimation`, effects by
  `SceneVfxRuntime`, and both are drawn by `AuthoredFrame`, in Play mode and in the game.
- **Compared tick by tick.** The state `smoke.playable_world` compares now has each animator's state and a digest
  of its pose.
- **Refused by name.** Packaging refuses a rig that does not load, a character whose material the skinned
  pipelines cannot draw, and an effect that does not compile, naming the rig or the object and the reason.
- **The example level's guard is a character** that stands and jogs, and a fire's embers rise by the gate.

## Impact

- Specs: `build-and-packaging`, `animation-and-skinning`.
- An animation event is delivered once however many ticks a frame runs; before, only the last tick's were.
- Packages made before have no rigs or effects, and still load.
- Gameplay graphs and Swift `@System`s are still missing from packages. Neither animation nor effects need them.
