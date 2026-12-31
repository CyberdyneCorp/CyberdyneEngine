## What the filter is

`softMapVisibility` in `cy/frame.slang`, one for the sun's maps, the spots' and the lamps'. Two steps:

1. How far away is what is in the way? From that and the light's size follows how wide the edge is there.
2. How much of a disc that wide is in the way?

Nothing is turned from pixel to pixel and nothing changes from frame to frame. A rotated disc is cheaper for the same
width but leaves noise that only a temporal filter hides, and there is not always one.

## Asking what is in the way

Most of a picture has nothing in the way, and a search of the map itself reads dozens of texels to find that out, or skips
some and misses a railing. So a pass writes for every 16 by 16 texels of the atlas the one nearest the light
(`ShadowBlocks`), 1/256 of its size. Nine reads of that, sixteen for the sun, say that nothing is there and miss nothing.
The lamps' blocks are kept as their maps are, tile by tile. The sun's are made again every frame, as its maps are.

| 1920 x 1080, RTX 5060 | reads of the atlas | blocks |
|---|---|---|
| a square with 30 lamps, opaque pass | 4.5 ms | 2.2 ms |
| a soft sun over the whole picture | 1.2 ms | 0.75 ms |

## The disc

Sixteen by sixteen texels, one, two or four apart, on a lattice fixed to the map; eight by eight for the narrow ones.

- With eight by eight throughout, an edge is found to the nearest of texels that stand up to eight apart, and comes out
  scalloped. Staggering the rows made the scallops irregular and no smaller.
- The weights fall off to the rim, scaled to the spread that a disc has. With a disc's own hard rim the edge steps where
  the texels come to stand twice as far apart.
- The number of reads is fixed. A loop that finds out how many it needs took ten times as long on the device measured.
- A texel aside of the place is before the light only when it is far enough up. One that is above the surface but too low
  is beside the way to the light: it counts neither as open nor as closed. This is what keeps a shadow dark at the foot
  of a wall.

The narrowest edge is the tent of four by four that spots without a size have.

## One width in all of the sun's maps

An edge is as wide in metres in every cascade, and no wider than the finest can filter: 22 of its texels each way, about
0.23 m, or 0.35 m where the finest map is coarser. Otherwise the line where one map takes over from the next shows in
every wide edge. Cascades follow the camera by sixteen texels at a time, so that the lattice and the blocks fall on the
same places.

## Nothing for who does not ask

A branch that is never taken still costs a pixel: the program needs the registers of what is behind it, and fewer pixels are
in flight. It was 15 to 20 per cent of the opaque pass in a bare room. So every program that lights a surface is made twice
from the one module, with `kCySizedLights` one and zero, and the recorder binds the second when no light in the frame's
block has a size. The two are under one handle (`GraphicsPipelineDescription::alternative_specialization`), so that nothing
that hands pipelines about knows of it. The price is a second pipeline to make, 1.1 s at the very first start and 20 ms
later. Metal has the one program and binds it always.

slangc warns that the constant's id overlaps a binding (E39001). They are different numberings; the numbers are right.

## Slots for the blocks

The blocks take whichever of the texture table's slots nothing else has in this frame: those of the global illumination or
the fog, when it draws none, or one that no material uses. A world that uses all 122 slots of its materials, and the global
illumination and the fog, has none left. Then the lamps shine through what is in their way and the sun's edges stay
hard, and the error output says so once.

## What it does not do

- What is seen from a place is one layer: the nearest to the light. Behind a post that stands before a wall the edge is as
  wide as the post makes it.
- The fog's beams keep the edges they had.
- A lamp's map is read two of its texels off the surface, as before, and its edges lie that much aside.
- The bright line along the foot of what stands in the sun, where the map's bias is, is what it was.
