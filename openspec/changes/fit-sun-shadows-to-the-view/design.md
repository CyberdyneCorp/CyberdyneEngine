## One world map, and a ladder of finer ones

Cascades usually split the picture's depth between a near and a far distance. A strategy camera seventy metres up sees
nothing nearer than fifty, and one at a man's height sees his own feet; splits that suit one waste most of a map on the other,
and splits that follow the picture change a shadow's texels whenever the camera moves.

So the distances are a fixed ladder: 8, 16, 32 metres and so on, each map twice as far and half as fine as the one before.
A frame uses four of them at most, from the first that reaches the box round the world to the one that holds the farthest
thing in the picture. A rung's texels have one size for ever, and a place on the ground has the same shadow whatever else
is in view.

**The first rung goes by the world's box and not by what is in the picture.** It went by the nearest thing in the picture at
first. Then a thing close to the eye that came into view took the ladder from 64-512 metres to 8-64, and every shadow past 64
metres went to the world's map in that frame. The eye's distance to the box changes only as the eye moves. The price: from
within the height of the world's highest thing the ladder begins at 8 metres, though the ground may be farther, and
what is past 64 metres has the world's map. The box is that of the objects, terrain and characters. Plants are left out of it, for the
tops of the trees would cost the strategy camera its farthest rung.

What the picture holds decides only how many rungs are drawn. One more shadows nothing that was in view already.

**Beyond them is the map that was there before**, of the whole world. It is never coarser than it was, and a cascade that
would not be at least a quarter finer is left out. So no place in any world gets a coarser shadow than before, and a small
world has one map, no new pass and no new memory. A world that is made larger is another matter: see
`surround-the-rts-map`, whose map has 13 cm a texel from as far away as the camera goes, and had 8 before it grew.

**Going up a rung.** Once the nearest thing is farther than a rung's reach, that rung is let go and one is gained at the
far end. The gained one fades in over the next quarter of the way. Without that the far shadows would sharpen at once.

## Standing still

- A cascade covers the ball round what the camera sees nearer than its reach. A ball does not change when the camera turns.
- Its middle moves in whole texels of a lattice fixed in the light's space, computed in double precision, for a texel is
  millimetres and a place may be a kilometre out.
- A zoom by the field of view changes the ball's size. It goes in eighths of a doubling, so in a zoom a map changes scale a few
  times and not in every frame. At each step an edge moves by up to a texel or two, as its lattice is another one: 5 to 11 mm by the
  camera. Between them it stands still.
- The world's map is fitted in sixteenths of a doubling and snapped as well: a unit that walks at the edge of a world used
  to resize it in every frame.

## One space for all of them

All maps look the same way and have one depth range, the world's. A cascade's clip space is then the world's scaled and moved
in x and y: three numbers. The shader transforms a place once, and the fog, which has its own texture coordinates, once in
its own. A caster outside the ball needs nothing to be flattened: it is in the range because the whole world is.

The price is depth precision. 32-bit floats, reversed, over two kilometres resolve a tenth of a millimetre where it is worst.

## Chosen by distance from the eye

Every reader has a position relative to the camera, so its length is what all of them can agree on: a forward pixel, a blade of
grass, a sample of fog. The last 15 per cent of a map's reach blend into the next. Two lookups there, and one elsewhere.

## The filter

The one map was read with nine comparisons of one weight, a texel apart, so an edge went from light to shade in steps of a ninth.
The tent of 4 x 4 that spots have goes evenly, over as many texels, and is a function of the place alone. Its texels are loaded one by one and held inside their
tile. The bias is two of the map's own texels, as it was for the one map, so it shrinks with them: a shadow begins 1.5 cm
from the foot that throws it, near the camera, where it began 14 cm from it in the strategy sample.

The rotated disc with its blocker search, which samples 13, 14 and 15 ask for and an authored frame never has, stays for frames
with one map that fills its texture. It is not in the tiled path: a penumbra
measured in texels would change width where the maps change.

**The maps keep the faces turned from the sun**, as before. A board that the sun grazes shades itself if it is thinner than
what the filter reaches across its depth: a few centimetres near the camera, and less at every distance than before. Keeping
the lit faces, as spots do, needs an offset by slope and changes every picture of every world; it is a change of its own.

## Which casters

The world's map already draws everything that can throw a shadow into the picture. Each cascade draws a part of the same
list: `FrameAssembly` keeps a bit per instance and view, as it does for spots, and cascades take the last four bits of the 32.
A spot may have 28; there are eight.

All of a terrain's patches share one instance, so a cascade draws every patch the world's map does. The whole pass costs up to 0.66 ms
in the strategy map with its hills, and this is left.

## The atlas

Four cascades of 1536 and the world's map of 2048 fit 4608 x 3584. It is made the first time a world needs a cascade; until
then there is one map of 2048 as before. The texture is replaced before it is bound, in a frame that has waited for the device.

Three cascades of 2048 would take as much and reach half as far. Four of 1024 would be a texel of 11 mm by the camera, which
is a soldier's fingers and also what a picture of 1080 rows shows at six metres; 1536 leaves room for a taller picture.

## With the fog of `feat/fog-showcase`

That branch appends its history's words to the fog's constants where this one appends the sun's. Both are appended blocks:
the sun's go after the history's, `kFogSunBase` and `kCyFogSunBase` become the history's base plus its words, and the headers
are generated again. The march calls `fogShadowVisibility` and `fog_shadow_visibility` with a relative position, as before.
