# Rocks meet the ground softly

## Why

A rock stood on the terrain in a hard line: grey stone, then grass, along the exact curve where two meshes
cross.

## What Changes

- A mesh that opts in takes on the layered ground's colour, roughness and facing near its foot. The band is
  about 30 cm tall and its edge is uneven.
- A mesh opts in through its draw: the renderer selects `LayeredGround`'s second pipeline for it. In a
  `.cymap` a material asks for it with `meets-ground`.
- The rocks of the RTS map and of the third-person hillside opt in. Nothing else does.
- The Medium and High ground tiers have it. At Low, on the baked fallback and on a device that draws no
  layered ground, the same draw is the frame's own, as before.

## Impact

- Specs: `terrain`.
- Code: `src/rendering/shaders/cy/layered_surface.slang` and its processor half,
  `src/rendering/layered_ground`, `samples/13-rts-api`, `samples/14-third-person`.
- The packed layer table grows from 22 header words to 28, may carry the ground's heights after its layers,
  and is version 4. It is built at load and never stored.
- The cooked map format is version 3: a material carries one more byte. The packages are build outputs.
- No mesh, height, collision or walkable cell changes.
