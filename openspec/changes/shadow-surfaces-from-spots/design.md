## The filter is fixed to the map

The specification's filter turns a Poisson disc by a noise of the pixel, for temporal accumulation to resolve. A disc fixed to
the screen makes an edge crawl when the camera moves, and noise shows wherever the history is dropped or turned off. A tent
of 4 x 4 comparisons at the map's own texels makes an edge a function of where the surface is: over 24 places of a moving
camera it stays within a tenth of a texel, with no accumulation. The texels are loaded one by one because the texture table
has one sampler and no comparison sampler, and because a load can be held inside its tile.

This leaves hardware comparison, the rotated disc and contact hardening unmet for spots. `Shadow filtering` stays exempt.

## The bias is a distance

A perspective map's texel is a size at the surface: `2 w / (focal * side)` metres at `w` metres down the axis. A flat receiver
at angle `t` to the lamp changes depth by the filter's reach times `tan t` under the filter. Moving the lookup off the surface
by the reach times `sin t` covers exactly that, and is nothing where the surface faces the lamp. Half a texel towards the
lamp is left for rounding.

**Off which surface** has two answers, and neither is safe alone. The position's derivatives give the triangle's own plane,
which is what the map drew, but beside an edge a Metal device drew as if by one 4 to 10 degrees off: on a surface the lamp
grazes that plane faces away, and the lookup went into the solid. The shading normal is right on a ball and wrong under a
normal map, at a smoothed corner and on grass. The offset therefore clears both: the shortest vector that stands the reach
times the sine of each one's slope off each. Where they agree it is what it was, and it is never more than twice the reach.
Within 60 degrees of each other the normal says which side is outside; past that, as on a blade of grass, the lamp does.

A face that the mesh turns from the lamp by a degree or so while its normal still faces it is now lit, as its shading says,
where it was dark: the ball's terminator loses its steps.

## The maps hold the lit faces

The shadow pipelines cull front faces, which suits the sun's map and its small constant bias. A solid that stands on the
ground then stores its underside, which is the ground's own plane, and a bias large enough for an open sheet lifts the ground
past it: 76 per cent of the light came through in a line along every foot. Drawing the lit faces needs the bias above and
has no such line. The two need opposite culling, and a pipeline of each kind (standard, skinned, graph, foliage, layered
ground) for spots alone would be a second set to keep.

**The projection is mirrored in x instead**, which turns every winding round. The same pipelines then keep the lit faces, and
since every reader goes through the same matrix, none of them can tell. The fog reads the same maps.

## The stored shaders

`cy/frame.slang` is in every stored material shader, and the digest covers the text of the sources, so worlds packaged
before are refused. A list of older digests to accept would have to be right about each of them for ever, and these shaders
truly are others: the view block they read is shorter, and they would light surfaces without shadows.

## What does not get a map

Eight tiles are drawn and `choose_spot_shadows` picks by importance. A ninth spot shines through, and `unshadowed_spots()`
names it. The editor's window and a packaged game print each name once, not each frame.

## Alternatives

- **A comparison sampler.** It would be a new binding in the frame's set 0, for four comparisons a tap. The cost here does
  not ask for it.
- **The fog's single tap.** Hard, blocky edges, a texel wide.
- **Reading the maps in the stochastic many-light path.** Its reservoir already weighs each light by a visibility of its own,
  and would count the shadow twice.
