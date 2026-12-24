# Design

## How the shader knows where the ground is

The layered ground's draw already binds set 3: the layer table and the eye's place on the ground. A mesh on
that ground binds the same set, so it has the layers, the layer map and its own position on them. All it
lacks is the ground's height.

The heights go in the layer table, after the layers: 16 bits each, two a word, as the terrain stores them.
For the RTS map that is 129 x 129, or 33 KB. A height texture was the alternative. It would take a slot of a
frame's 118, need a format that filters 16 bits on every device, and round differently on each; the table
needs no slot, and the processor's reference reads the very same words. A read is four heights and a
bilinear blend.

The heights are the lattice the terrain's mesh was built from. The mesh splits each square into two triangles
and the blend does not, so on twisted ground they can differ by a few centimetres. The band is 30 cm and
starts at full strength, which hides that.

## What a pixel does

1. Resolve the mesh's own material, as the standard fragment does.
2. Take the height above the ground. More than four reaches up, stop: the standard result, for the heights and
   one comparison.
3. Scale that height by noise at two sizes, at the mesh's own point, so the edge wanders. Past the band, stop.
4. Evaluate the layers at the mesh's point, projected by the mesh's normal, or a steep side would stretch them.
5. Mix by the band's share, which the layer's own height raises or lowers: grass and stones climb further than
   what lies between them.

The mixed normal turns to the ground's. That matters more than the colour, because the crease people notice is
a change of lighting. A face that overhangs turns less, because turning it to the
sky would light its underside, until it all but touches. Left alone there, an outcrop's lowest edge was a
black hairline between grass and grass.

Metal and emission fade with the share, since the ground has neither.

## How a mesh opts in

A draw opts in by selecting `LayeredGround::select_standing`'s pipeline, which returns false when the ground
cannot do it, and the caller then draws as it did. So a mesh that does not ask is drawn by the same pipeline
and the same shader as before. The flag is on a material and not on a mesh because the map's rocks share one,
and because a rock's gold crystals and timbers should keep their own look.

Only the opaque pass changes. Depth and shadows use the standard pipelines, and the variant uses the standard
vertex stage, which the opaque pass's EQUAL depth test needs.

## What it does not do

The ground is not raised round a rock and takes nothing from it. The ray-traced and probe lighting see the rock's own
material. A draw is not instanced, as the standard rigid draws are not.
