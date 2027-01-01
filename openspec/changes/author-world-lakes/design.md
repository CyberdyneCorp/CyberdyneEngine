## Its own pipeline, the ocean's shading

The ocean is one mesh that follows the camera, with a mirrored picture of the world at sea level. A second mirror for each lake would
draw the world again for each height. A lake is flat between its shores, so it needs no wave mesh, and there can be many.

The terms of `water.slang` moved to `water_shading.slang`, which `water_body.slang` includes too: the column, the caustics, the Fresnel
term, the glitter, the foam. The level is a macro, so `water.slang` compiles to what it did, checked byte for byte.

## Where in the frame

The waters are one stage after the ocean's, chained to it. It copies the picture and its depth, draws every lake in view over them, the
farthest first, and marks what it drew as without a history, as the ocean's is. A frame with none in view has none of the three passes.

## Reflections

A ray is stepped across the depth of the picture, close steps first, then halved onto what it met. A ray that leaves the picture through
its top or a side has no answer there. The sky is the wrong one under a mountain, and it showed as pale bands: such a ray takes what
climbs as steeply as itself in the last column it crossed, and turns to the sky where the picture's highest ground is well below it.

What is hidden behind something nearer cannot be reflected, nor can what is behind the camera.

## Ripples

The wind's spectrum over a few hundred metres of water has nearly all of its slope about one length. Two or three plane waves of one
length are a lattice, and it showed. No ripple is let stand out of the others, they come from more ways than the open sea's, and their
crests are bent and their height changed over metres by noise.

## Fog

The ocean is drawn without the volumetric fog in front of it. A lake is seen through it: its surface takes the fog up to itself, its
reflections the fog of what they show, and the bed's own fog is taken off what comes up through the water.
