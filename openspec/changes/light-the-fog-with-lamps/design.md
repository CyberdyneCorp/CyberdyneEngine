## Which lights a froxel takes

Those of its cluster, looked up as a fragment looks it up, in the buffers the surfaces are shaded from. A list of the
fog's own would be a second assignment that could disagree with the first. The loop runs to a constant 64 at most, and
to the grid's own maximum when that is less; the count in a cluster's header only shortens it, and every index is checked
against the buffer's length.

## The inverse square

A sub-step far from the eye is metres long. Taken at its middle, a lamp on a sample glares and one between two is dark, and
the glow jumps as the camera moves. `1 / d²` along a ray has a closed integral, so the march takes its mean over the
sub-step. Phase, range window, cone and shadow are taken at the middle. The ray comes no nearer to a lamp than half a
froxel's width, which is what a column stands for.

## Spot shadow maps

The engine had the bookkeeping of a shadow atlas and drew none of its tiles. This change draws spots only, simply: eight
fixed tiles, every frame, nothing cached.

- **The pipelines are the sun's.** A shadow vertex shader reads its projection from three rows of the view block. Each tile
  has a view block of its own with those rows replaced, so plants, terrain, skinned meshes and compiled materials are in
  it with no shader of their own.
- **The casters are culled for each spot**, and a draw goes into the tiles whose cone it touches. Draws no other pass has
  are kept after the sun's extra casters, whose list does not change.
- **The eight are chosen by `light_importance`**, and stand in the order of the light list.

## Surfaces do not read the maps

A surface in a spot's light is lit through what stands in the way, as before, so a pool on the ground does not show
the gaps its cone has. Reading the maps there changes `cy/frame.slang`, every stored material shader, and the picture of
every world with a casting spot. That is a change to decide on by itself. `shadow-surfaces-from-spots` made it.

## Alternatives

- **An assignment of lights to froxels.** The froxel volume is finer than the cluster grid, and a list each would cost more
  than the walk.
- **Virtual shadow pages for spots** (`shadow_atlas.h`). They cache what does not move, and need a page pool on the device
  that does not exist. Three maps cost 0.02 ms here.
