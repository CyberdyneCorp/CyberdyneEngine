# Design

## What picks a level

A coarse tile is a decimation, so the furthest it is from the full-detail surface can be measured
exactly: its edges and diagonals lie along the fine ones, so the two surfaces are furthest apart at
a full-detail sample. `DetailMesh` stores that distance for each tile, never less than its
children's. A tile is split while

    error * pixels_per_radian > max_error_pixels * distance to its box

and merged again only when the error is `hysteresis` under the limit. Distance is to the nearest
point of the box and not depth, so turning the camera changes no level.

The default is one pixel. The surface therefore moves by less than a pixel or two when a level
changes, which is why there is no morph and no cross-fade: `terrain` forbids a terrain-specific
morph, and the frame's shaders have no dither to fade with. The pixel is one at the middle of the
view. A perspective projection magnifies toward the corners, by `1 / cos^2` of the angle off the
axis at most: 1.6 at the corner of a 16:9 view 0.9 radians high.

Height error does not measure what is interpolated between vertices: normals, and in the open world
the ground's colour. `max_quad_pixels` bounds those by bounding the width of a quad, 16 pixels.

## No crack

The chosen tiles are balanced until neighbours differ by one level at most. The finer of the two
then leaves out every second vertex along the shared edge. Its triangles keep their winding and
some collapse. One of those is not redundant: at a corner where only one edge is stitched, a
triangle with no area joins a long edge to the two short ones beside it, and dropping it opens a
T-junction. So every triangle is kept, and there are sixteen index lists, one for each combination
of coarser edges, shared by every tile at every level.

No vertex moves, so a tile's block does not depend on its neighbours, and a coarse tile's vertices
and normals are copies of the full-detail ones where they stand.

A tile with a hole needs a triangle list of its own. It is given one, unstitched, and the balance
does not let a coarser tile stand next to it. A coarse quad is open where the fine quad at its
corner is, so a hole's rim moves by up to a coarse quad, and that is counted in the tile's error.

## Who culls

The choice covers the whole terrain and each view culls it. A tile behind the camera has a level
too, which is what its shadow is drawn from.

The editor keeps the terrain one instance with one transform: its tiles are spatial entries that
share an identity and differ in their draw surface, as a mesh's sections do. A change of level is
therefore not a change of the instance list, which would cut the temporal history. The geometry is
static, so motion vectors are those of the transform.

Horizon culling is not here. Going from two million triangles to a third of a million saves under
0.15 ms of the opaque pass on the device measured (`evidence/cost.txt`), so what a ridge hides is not
worth a test for each tile.

## Shadows from outside the picture

`AssemblyView::shadow_casters` is a `ShadowCullView`. The assembly runs `cull_shadow_casters`, drops
those the camera saw, and appends the draws of the rest behind the sorted layers, where no camera
pass reads them. `cull_shadow_casters` existed and had tests; no frame called it.

## Alternatives

- **Virtual geometry for the terrain.** The specification's direction for middle distance. The
  editor's frame has no virtual-geometry path, and a brush edits a tile thirty times a second, which
  a cluster build does not.
- **Skirts.** They hide a crack instead of not having one, and show in shadows and in ambient
  occlusion.
- **Moving the finer tile's odd vertices onto the coarser edge**, which `mesh_tile()` does. It
  rewrites vertices whenever a neighbour's level changes.

## What streaming needs that does not exist

The parts that would carry it do: `world::CellEventQueue` announces cells, `residency::ResidencyServer`
holds the budget, `environment::FieldStreaming` shows how a subsystem joins them, and
`assets::StreamingSystem` reads levels without blocking. Four things are missing:

1. A cooked tile. `TerrainTile` has no form on disk, and nothing writes `Channel::Terrain`.
2. A cooked world. Cells are built in memory (issue #94), so there are no files to stream from.
3. A mesh that exists in part. `DetailMesh` measures errors against the full-detail samples and wants
   them all; the errors would be cooked, and selection would stop at what is resident.
4. Device geometry in pages. Both renderers hold the terrain in one buffer filled once. Tiles would need
   slots, and uploads a limit for each frame.
