## Context

`Bloom` and `Exposure` are the pattern: a component that the first shown object of a world carries, read when a frame is drawn,
with an engine pass made the first time a world asks for it. `AuthoredFrame` is compiled into sixteen test and program targets, so
one more source file for each effect would be sixteen more lines in CMake for each.

## Decisions

**One library, `cy_sample_authored_effects`.** It has a class for each effect and `AuthoredEffects`, which the frame calls at five
points: read and prepare, bind textures, attach, declare, settle. The frame knows no effect by name.

**A free slot of the frame's texture table, taken a frame at a time.** What the forward pass reads of an effect it finds in the
table that materials use. The frame's own textures have fixed slots at its end. An effect takes the highest free one below sixteen
of those, and only while it is on: a world without effects keeps the slots for its materials, and one whose materials fill the
table is drawn without the effect.

**Occlusion under global illumination looks no farther than a cell of the GI's distance field.** The GI traces that field, so what
hides the sky from farther away than a cell is in its light already. Counting it again in screen space is the double darkening that
makes a room look dirty. Below a cell the field sees nothing, which is what screen-space occlusion adds.

**A contact shadow never adds to the map's.** The frame takes the darker of the two. The trace is of the sun that the frame fits
its maps to, and is off where that sun casts none.

**A contact shadow fades from twelve metres to forty, the distance it is traced to.** There a few centimetres are less than a
pixel at 1080 rows, and a field of grass would turn into speckles. A hard end would be a line that moves with the camera.

**A leaf does not stand in its own light.** Plants are lit by their crown's normal, so a leaf seen from its dark side is lit
through. The trace would find that very leaf between the pixel and the sun. It leaves out what the depths around it say is seen
from behind (`skip_seen_from_behind`).

**A decal is painted along its box's own -Y.** One laid on the ground needs no turning, and seen from above it is upright. The
object's scale is the box in metres, so the gizmo sizes it.

**What has a skeleton takes no decal, posed or at rest**, nor what it wears. A walking character would have the stain slide over
it. Holding it at rest to the same rule makes the editing viewport and Play one picture. A rigid thing that moves, like a crate,
does take them: a house with a script is no different to the engine, and has to.

**A game's marks need no new interface.** `decal_find_material` and `decal_spawn` were in the ABI with nobody behind them in an
authored world. A `Decal` of the world is a look by its name, shown or not, so an artist makes a scorch as one makes a poster.
There are 256 at a time, the least important and oldest go first, and no saved state or replay knows of them.

**Which decals reach a cluster is found in steps**: of the slice, of the row, of eight tiles, then of the cluster. The first test of
each element was the distance to the cluster's box, which is never less than to a box around it, so what is left out was left out
before. 256 decals went from 75 ms to 7 ms, and a frame with none saves the 2 ms it paid.

**One resolve does exposure, colours and film.** The metered exposure already had one, `GradingRenderer`, and a graded world with a
manual exposure uses the same with its stops given. There is no pass more. Controls and look are baked into one table of 33 cubed
when they change, which takes 5 to 10 ms in a development build.

**The vignette and the grain work on the sRGB-encoded colour**, which is the display space of the chain's step 13, so that a strength
looks the same in a dark picture and a bright one. The vignette is a circle in every aspect. Grain is monochrome, strongest in the
middle tones and nothing in black and white, and a pixel large at 1080 lines: larger pictures have larger grains and look alike.

**Its pattern is a hash of the pixel and of the world's clock**, in whole numbers, so that it is the same on every device and in
every capture of one moment. The specification's grain needs no more; a texture of noise would need a slot.
