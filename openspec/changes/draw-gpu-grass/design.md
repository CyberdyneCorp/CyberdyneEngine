# Design

## The processor plans patches and the device makes blades

A patch is 32 bytes and a hillside has 33,000 of them, so choosing patches on the processor costs
under a millisecond and gives an exact ceiling: the blade buffer can never overflow, because the plan
has counted what it asked for. Deriving, thinning and culling blades is per blade and is the device's.

The plan orders patches by counting them into 4096 rings of distance rather than by comparison. On
the third-person hillside at `high` that took the planning from 1.6 ms to 0.8 ms.

## The same blade on both sides

The shader repeats `RandomStream`'s arithmetic in 32-bit words, since the frame's shaders do not ask
for 64-bit integers. `render.foliage_grass_gpu` reads the blades back and pairs every one with the
processor's. An algorithm that lived only in the shader would have nothing to be checked against.

## Thinning

A blade has a rank in its patch and the density falloff is a share; a blade past the share is gone.
Just before, it shrinks, so none pops, and the blades left widen by the square root of what is
missing. Blades take the ground's colour with distance, so the last ones go without the hillside
changing colour.

## Blades cast no shadow

At 26 m round the hero the shadow map's texel is 2.5 cm and a blade is about 1.4 cm wide at its root, tapering and moving. Its
shadow would be noise that flickers with the wind, for a third draw of every blade. Blades RECEIVE
the sun's shadows, and their roots are darkened to give a meadow depth.

## One breeze for the trees and the grass

The third-person sample's trees and grass read `host/breeze.h`, so they lean one way and keep one
clock. The breeze is steady. The shared response sways at `seconds` times a rate that grows with the
wind's speed, so a speed that varies in time sweeps the phase by more the longer the game runs: with
the gusts the trees had, a leaf moved seven times as fast after ten minutes as at the start.
`integration.third_person_plants` holds it to the same speed after an hour. Letting a wind vary in
time needs the phase accumulated by its caller, which is a change to `evaluate_response` and its
shader together, and is not made here.

## Alternatives

- **Mesh shaders**: fewer passes, and not every device the renderer supports has them.
- **Instanced clumps**: cheaper a blade, visibly repeated, and not what `foliage` asks for.
- **Drawing in a pass of its own**: grass would then need its own shadows, GI and fog.
