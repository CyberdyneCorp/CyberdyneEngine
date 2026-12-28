## Where the fog is read

`AuthoredFrame` re-reads the clouds, the lights and the terrain from the world on every frame, and it draws the
viewport, Play and packaged games. The fog is read in the same place (`authored_fog.h`), so there is one reading and
one picture, and an edit during Play shows in the next frame. Nothing is cooked: the march and the backdrop are
committed as SPIR-V and MSL, so a `profile` or `release` game needs no shader compiler for them.

## What the fog is lit by

By the surfaces' sun, through their shadow map. Its ambient term is the mean radiance, over every direction, of the sky
that the frame draws.
The surfaces' ambient is integrated from the atmosphere model, and the viewport's cloud sky is an authored gradient
two to four times as bright: a fog lit by the former came out as a dark blue band in front of the latter. The mean
is worked out from the gradient's own colours (`CloudPreview::mean_radiance`). A world with no sky keeps the surfaces'
ambient.

## The sky

A surface is seen through the volume by its distance, in the forward fragment. The sky has no surface, so a triangle
at the reversed-Z far depth, tested equal, blends the volume's far plane over what no surface covers, whoever drew it
(`FogBackdrop`). It runs inside the frame's Sky stage, after that stage's own callback.

## The tiers

| Tier | Columns | Slices | Sub-steps |
|---|---|---|---|
| low | 96 x 54 | 48 | 1 |
| medium | 160 x 90 | 64 | 2 |
| high | 240 x 135 | 96 | 2 |
| ultra | 240 x 135 | 120 | 4 |

The texture is `1 + height * slices` rows, and Vulkan devices of this class take 16384: ultra is 16201. A device that
takes less gets the finest tier that fits.

## Alternatives

- **The fog as a field of a world settings object.** The clouds, the ocean and the GI are nodes with a component; so
  is this.
- **Fogging the sky by giving it a far distance in `cy/frame.slang`.** The cloud sky does not go through that shader,
  and changing it would mean compiling every stored material again.
