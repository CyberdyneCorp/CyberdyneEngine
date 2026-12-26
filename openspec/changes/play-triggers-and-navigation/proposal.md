# Proposal

## Why

A behaviour in a world made in the editor cannot learn that something came into a place, and cannot send
anything along a path. The solver has triggers and the scripting API has `onTriggerEnter` and `NavAgent`,
but no authored component makes the first, and nothing binds the second: the mesh an author bakes is for
looking at. Doors, pickups and enemies are out of reach, in Play mode and in a package alike.

## What changes

- **`Collider` has a `trigger` field**, set by `scene.add-collider` and `scene.add-body` with
  `trigger=true` and in the Inspector. A trigger without a body stands where its node does.
- **Coming in and going out are each told once**, also when either side is destroyed, disabled or put
  somewhere else, and never after Play stops. This took seven repairs to the physics layer (`design.md`).
- **The baked mesh is what agents walk on**, in Play mode and in a packaged game, with the obstacles,
  links and area costs its author gave it. An agent moves a character, a body, or a bare node.
- **A bake covers the terrain** as it was sculpted, so a stroke makes it stale, and leaves out the bodies
  the solver moves.
- **A bake goes round the trunks of painted trees**, so painting or erasing trees under a surface makes it
  stale. A world whose plants have not grown yet is not baked, and its recorded bake waits for them.
- **Tiles of a bake are joined** at the editor's default cell size and over uneven ground. Neither was, so
  an agent could not leave its 16 m tile, or only by a detour.
- **Packaging carries the mesh**, and refuses a world whose mesh was never baked, is stale, is missing or
  is damaged, by the navigation world's name.
- **A bake is current on every machine.** It was known by the bits of computed positions, which differ
  between processors, so one made on x86-64 was refused on arm64.
- The example level gains a relic to carry off and a guard that comes for it, round a wall.

## Impact

- Specs: `physics`, `navigation`, `build-and-packaging`.
- The C ABI does not change.
- Every bake recorded before this change is stale, and is made again in the editor.
- Builds on `play-packaged-worlds` and `solid-tree-trunks`.
