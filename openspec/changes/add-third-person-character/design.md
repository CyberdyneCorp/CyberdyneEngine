# Design

## The hero is cooked, not converted in the demo

`make_hero_assets.py` does what needs Blender once and commits its output; the build needs neither
Blender nor the originals. It only reduces: the character keeps its skeleton, moved into the motion
library's rest pose, because two rest poses that differ by an A against a T would put that difference
into every retargeted frame. `cy_hero_cook` then uses the engine's importer, profile, retargeter and
cook, and writes a package the game loads as it would any other.

## No foot sliding

The game sets the capsule's speed and the clips follow. A planted foot's speed in each clip is measured
as the median over its planted samples. The walk is retimed until that is the game's 1.8 m/s. The jog
is placed in the blend space at 0.9 of its own measured speed, because legs blended between two strides
reach a little less far than the mean of the two. `integration.third_person_hero` holds both feet under 6% of the speed;
they are at 2.2% walking and 3.9% running.

The landing is a second blend: a crouch when standing, and the locomotion space itself at 2.2 m/s and
above. A crouch played at a run drags both feet.

A jump is blended the same way. The library's own holds the arms straight out and tucks the knees, on
its own mannequin as on this one: the hands are 1.31 m apart. A leap cut from the jog's flight brings
them to 0.61 m and the feet 1.17 m apart, and a jump on the spot is part of each.

## Normals without tangents

The rigid and skinned streams carry no usable tangent for an imported character, so the shader builds
the frame from screen derivatives of position and UV. It costs nothing where a material has no normal
map, and the no-map path returns the interpolated normal exactly.

## A material's colour is at most one

Lifting a dark photograph with a colour of 3 made the global illumination diverge: a surface that
reflects more than it receives feeds the surface cache more light each frame. The stone is graded in
its texture instead, and the map's cook refuses a colour above one.

## The sky's cost

The march is the Balanced profile's 64 steps, the fewest that are dithered and eroded, through the
Cinematic profile's volume. The Performance profile drew streaks, and both smaller volumes drew boxes:
the clouds seen over a valley's walls are ten kilometres off, where their cells are 340 m or wider.
Drawing the fine cells in to 7 km was worse, because the coarse ones then begin inside the view.
`--no-clouds` and any device that cannot fill the
volume draw the banded dome.

## The sun's shadow

The map is 3072 texels over 52 m, 17 mm each, filtered at the Ultra profile, and moves by whole texels.
At 2048 the edge beside the stairs was ragged. 4096 looked the same as 3072 on the stairs, under the
trees and on the grass, and with the plants to draw cost the hillside 0.8 ms more. The relief in the stone changes shading only, never a
silhouette.

## The game runs beside the device

A frame was its host time and its device time added together, so a slow moment in either took it over
the budget. The renderer now submits a frame and leaves it. The next game step and grass plan run while
the device draws, and the host waits just before the GI's update, the first thing to write what the
device reads. `--play` does the same: `PlayOptions::overlap` has the presenter skip its own wait.

**One frame on the device, not two.** The RTS keeps two (`overlap-renderer-frames`), and that was
tried here first. It was faster still, but the scripted run lost the device: NVRM Xid 109, a
context-switch timeout, waiting at frame 796, in eight full-scene runs of nine over five minutes. No validation finding came
before it. The same source then ran 47 times without it, alone, four at once, and with the heap filled
with junk. **The cause is not known.** Holding one frame at a time leaves the device as idle between
frames as it was before this change, and that version has not lost it (`evidence/budget.txt`). The RTS
has not shown this, but it uses the same two-frame path.

The presenter writes no breadcrumbs while it overlaps: they are one set of slots a device, and the
game's frame may still be writing them.

## A tree's shadow is cast by a coarser tree

The shadow map drew every plant at the level on screen, and the screen passes drew plants that only
cast. Each plant now submits its two draws apart: the screen's when the camera sees it, and a
shadow-only one a level coarser when the sun's box does, with the same cross-fade.

## The stone's textures

The ground set stores a normal's red and green and leaves blue at one, because the ground's shader works
the third axis out. The mesh shader reads all three, so the same image on a wall would lie nearly flat.
The cook works z out before it makes the mips, which keeps the engine's material contract as it was.

At 1024 texels the courtyard's six images would take 25 MB uncompressed, against 8 MB at 512. Colour and
data are BC7. Normals stay whole: through BC7 they turned by 3.1 to 3.5 degrees on average, and 17 to 23%
of texels by more than five. The six take about 15 MB. The ground's layers go from 29 to 22 MB.

A layer may say it keeps its `pattern`. Paving does: the lookups that hide a repeat in grass would
break its joints.

## Leaves are cut with one sample

The material sampler is anisotropic for the ground's sake, and every material shares it. In the sun's
shadow map the leaves' cut-outs took up to eight samples each, 0.7 ms on the hill for a yes or no. The
cut-out's footprint is made square, so it takes one.

## Not done

The clouds do not shadow the ground, and the GI's sky is still one constant radiance rather than this
sky's. The hero does not lean into turns.
