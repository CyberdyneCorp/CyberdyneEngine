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

The third-person sample's trees and grass read `host/breeze.h`, so they lean one way, keep one clock
and feel the same gusts. The shared response used to sway at `seconds` times a rate that grew with
the wind's speed, so a speed that varied in time swept the phase by more the longer the game ran: a
leaf moved seven times as fast after ten minutes as at the start. A plant's rate is now its own and
the wind sets only how far it leans, on the processor and in `cy/foliage_wind.slang` alike. The
phase is a function of the clock alone, so nothing has to be accumulated or saved, and the sway
repeats every `kWindPeriodSeconds`, where a caller may wrap its clock. The price is that a stiff wind
no longer quickens the sway. Motion vectors evaluate last frame's clock in last frame's wind.

## One vertex shader, two pipelines, one depth

The opaque pass keeps a fragment whose depth equals the prepass's. A driver optimises each pipeline
for what its fragment shader reads, so the same vertex shader may round a blade differently in the
two; the blade is then in the depth and never shaded, which leaves a black hole its shape. Slang
2026.9 emits no decoration for `precise` and has no spelling for an invariant position, so
`regenerate.py` adds the SPIR-V `Invariant` decoration itself. A depth test that tolerates a
difference was the alternative; it would shade blades twice where they cross.

## Alternatives

- **Mesh shaders**: fewer passes, and not every device the renderer supports has them.
- **Instanced clumps**: cheaper a blade, visibly repeated, and not what `foliage` asks for.
- **Drawing in a pass of its own**: grass would then need its own shadows, GI and fog.
