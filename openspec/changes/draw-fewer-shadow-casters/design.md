## Which casters a map can do without

A reader picks the sun's map by its distance from the eye alone (`cySunShadowMaps`), so what reads map `n` is a shell about the
eye: from where the map before it begins to give way to where this one has given way. The shadow of a caster is its box swept along the
light until it is under the lowest lit place, and widened by what the filter reads beside it. When the swept box is wholly
nearer than the shell or wholly beyond it, no reader is in it. The test is on the box's nearest and farthest points, so it errs to
drawing.

**The floor** is the lowest point of the world's bounds. Fog below that, past the edge of the ground, would read a shadow
that is no longer drawn: the only place where a picture can lose something by this, below the horizon and off the map. A
world with an ocean has no floor, as its bed is not in the bounds, and only the strength of the light's slope limits the
sweep.

**The maps still stand still.** Nothing here moves or resizes a map (`fit_sun_shadows` is untouched). Which casters are in it
does change as the camera moves, and only by casters that no reader meets.

**A pixel** is measured where the shadow is nearest to the eye, not where the caster is, so a small thing high above the camera
that shades the ground at its feet stays.

**Lamps and spots** leave out by their own texel only. Their tiles are kept over many frames while the camera moves, so nothing in
them may depend on the camera.

## Coarser triangles

Vertices are put into a grid, one of each cell stands for the others, and the triangles that keep three corners are kept.

- The result is another list of indices into the same vertices. A skinned mesh is posed once, and no stream is added.
- Vertices of different heaviest joints are never one, so that an arm that hangs by the body at rest is not sewn to it.
- `error` is measured, the farthest that any vertex went, and not the bound that the grid gives. A caster's scale and the map's
  texel say which list fits.
- A mesh cut out by its texture, a terrain and a plant keep their own triangles.
- Quadric simplification gives a better mesh for its number of triangles and is what a level of detail that is SEEN needs. Here
  the error is under a texel.
- The lists are made on the main thread when the mesh is loaded. The vertices are put into a grid once for each of five levels,
  whatever the number of materials: 12 to 25 ms for a mesh of 100,000 triangles and 40 to 160 ms for one of a million, on one core
  in an optimised build. A soldier of 4000 takes under one.

**A texel is the most a list is off by, and not what looks right for a ball.** A build that allowed twelve took the battlements off
the shadows of the RTS map's towers. With one, the picture of the standing army has 47 pixels that differ by more than 10 levels of 255
from the one with every triangle, and none by more than 20 that did not before. With a third of a texel there are none, and most of
the saving is gone.

**No light leaks.** The sun's maps hold the faces turned from the sun. A coarser face is off by a texel at most, and the bias of a
reader is two. A lamp's maps hold the lit faces and its bias is half a texel, so there a list may be off by half a texel.

**No popping.** Which list is drawn goes by the map's texel, which changes only when the map changes size and every edge in it
moves by up to a texel anyway, or, for a lamp, by where the caster stands.

## Considered and not done

**Far maps kept from frame to frame, or drawn in turn.** The maps already stand still, so a kept map would be right as long as nothing
in it moved. In a battle hundreds of soldiers move in every map in every frame. After the change above the far maps hold what is
far and little else: the whole pass is 0.40 ms at 240 units.

**A mesh declared as a proxy, and a distance limit for each light.** Both are for an author to say, and need a field in the
world's format and in the editor. The requirement asks for them, and the coverage note says that they are missing.
