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
