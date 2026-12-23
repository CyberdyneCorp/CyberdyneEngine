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
is placed in the blend space at 0.9 of its own measured speed, so at the game's 5.5 m/s the space plays
it a little fast. `integration.third_person_hero` holds both feet under 6% of the speed;
they are at 2.2% walking and 3.9% running.

The landing is a second blend: a crouch when standing, and the locomotion space itself at 2.2 m/s and
above. A crouch played at a run drags both feet.

## Normals without tangents

The rigid and skinned streams carry no usable tangent for an imported character, so the shader builds
the frame from screen derivatives of position and UV. It costs nothing where a material has no normal
map, and the no-map path returns the interpolated normal exactly.

## A material's colour is at most one

Lifting a dark photograph with a colour of 3 made the global illumination diverge: a surface that
reflects more than it receives feeds the surface cache more light each frame. The stone is graded in
its texture instead, and the map's cook refuses a colour above one.

## The sky's cost

The cloud volume is the engine's Performance profile. `--no-clouds` and any device that cannot fill the
volume draw the banded dome.

## Not done

The clouds do not shadow the ground, and the GI's sky is still one constant radiance rather than this
sky's. Trees and grass are other changes' work. The hero does not lean into turns.
