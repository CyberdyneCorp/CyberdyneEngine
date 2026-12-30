## Six tiles, not a cube array and not paraboloids

| | Six tiles of the spots' atlas | Cube array | Two paraboloids |
|---|---|---|---|
| Vertex stages | the ones there are | the ones there are | every one bends its vertices |
| Big triangles | right | right | wrong: a straight edge stays straight between bent ends |
| Binding | the table slot the spots have | one more, of another dimension, in every lit program and on Metal | the slot |
| Tiles of two sizes | free | a second array | free |
| Seams | a tile sees 4 per cent past its quarter | filtered by the sampler | one, round the middle |

Every material's shadow variant (cut-outs, wind, skinning) draws into a tile without knowing whose it is. The fog reads the
same texture. That decides it.

A face is found in the shader from the largest axis of the direction, and the place on it by a division: no matrix is
uploaded for reading. The depth is the reversed-Z depth of a 90 degree projection from 0.1 m to the lamp's range, and the
bias is the spots' (`cy/spot_shadow_bias.slang`): a distance in the map's own texels.

## Where two walls meet

A map holds the faces turned to the lamp. Within a texel of the edge between a wall and a floor each is under the other's
filter, and was up to half dark along a line two texels wide. Every comparison is therefore made one texel nearer the lamp
for each texel that it is aside of the place. What is left is at most 0.4 of the light, within 5 cm of the edge. The
spots' lookup is untouched, so that no older picture changes, and has such lines still.

## Which lamps

Up to as many lamps as there are cells, each has one and keeps it: no choice, and so nothing that could pop. The atlas is
made for the world's casting lamps, 4, 12 or 32 cells. Past 32 the least important owner by `light_importance` gives way to
a newcomer that matters 1.3 times as much; its shadow fades out over half a second, and the newcomer's fades in. A lamp
whose light does not reach the picture counts a tenth. Eight cells have tiles of 512 texels and 24 of 256; an owner moves
to larger ones by the same factor.

Across a cut, and in a first frame, nothing fades.

## What is drawn again

A tile is stale when the lamp's place, range or cell is another, or when the box of something that changed meets its
frustum. What changed is found by comparing the list of what casts, with its place, mesh, material and level of detail,
with the last frame's: both the box it had and the box it has. A mesh, a material or a terrain tile that is edited in place
keeps its slot and often its box, so each also says which edit it is of. A stale tile is drawn when it may be in the picture, and stays
stale until then. A tile nobody had for a frame is stale.

Plants in the wind move all the time and a little. The tiles they are in are drawn in turns, 8 a frame, so a village among
trees costs 8 tiles and not 200. A skinned character has its tiles drawn every frame.

A kept texture has to be loaded and not cleared. Clearing a part of an attachment is not something every backend does, so a
stale tile is emptied by a triangle that writes the far plane.

## Opting in

`casts_shadow` has been written into every point light since there were lights, and meant nothing. Reading it now would
change every world with a lamp. The size is a field that no point light has, that the soft shadows need anyway, and that
says something true: a lamp with no size has no shadow to speak of. The other way, a second switch, would leave a
`casts_shadow` that lies.

## Limits

- 256 lights in a frame; with more it is refused, by name, as it was past 16.
- 32 lamps with shadows, 8 spots.
- What stands nearer a lamp than 0.1 m casts nothing: a lantern's own glass.
- A lamp fixed to something that moves redraws its six tiles every frame.
- D3D12 draws no authored frame and has not been run.
