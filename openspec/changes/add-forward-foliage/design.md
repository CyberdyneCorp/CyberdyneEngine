# Design

## A pipeline a draw selects, not a pass or a branch

A cut-out needs a fragment stage in the depth and shadow passes, and `discard` there costs early
depth for every draw that shares the shader. `FrameRecorder::set_draw_pipeline` already lets a draw
bring its own pipeline, so foliage is three of them. Nothing else changes, and the frame's golden
images do not move.

The opaque pass tests depth `EQUAL`, so it needs no cut-out: it shades exactly what the prepass kept.

## Two vertex channels read differently

A leaf needs its height, radius, phase and openness. The frame binds position, normal, UV and
lightmap UV; a plant has no lightmap and takes its tangent frame from UV derivatives, so those two
channels carry the four numbers and no stream is added.

## Alpha from a sharper mip than colour

A fir's needles are thinner than a pixel at ten metres. Averaged by the mips and cut at one
threshold, a spray becomes a solid flake with a leaf-like outline: the first captures showed fir trees in
maple leaves. Two remedies were drawn:

- *dithering the cutoff* gave the right density and a visible dot pattern the temporal pass did not
  average away;
- *a sharper alpha*, 0.3 of a pixel's footprint, gives needles that the jittered frames average.

The second is used. `render.foliage_surface`'s case (g) holds needles of a quarter duty to a quarter
of the card, within 0.08.

## Cards, not leaves, and cards again far away

The originals have one to five million triangles. Collapsing leaves edge by edge destroys them, so
the foliage is rebuilt as crossed cards that show sprays photographed from the model itself, and only
the wood is simplified. The far level is a few cards of the whole plant.

## What the trees cost elsewhere

Each plant is an instance and a draw a material, so that each has its own level and its own sway;
the kit's plants were merged by 32 m squares. That is the processor's extra time in
`evidence/cost.txt`. Instancing is the next step if a game needs a denser forest than this one.
