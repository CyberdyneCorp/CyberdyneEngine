# Draw plants instanced, and stop reading the frame's rows back

## Why

`add-forward-foliage` made every tree an instance with a draw a part a pass. At 1080p the dense test
level, 2,271 plants, ran over the 16.7 ms budget at its 99th percentile, and the extra was the
processor's. Timers said where it went, and most of it was not the draws: `InstanceHistory::advance`
compared each row with the previous one after writing it into the ring, so it read mapped device
memory for every instance in the scene, every frame. The draws came second.

## What changes

- `InstanceHistory` writes its rows through `RowSink`, a type with no way to read them back. This is
  a fix for every scene, not for plants alone.
- `DrawPipelineSelection::instanced`: a pipeline whose vertex stage reads its draw record at
  `drawIndex + SV_InstanceID`. The recorder draws a run of neighbours that agree on key, surface,
  material and vertices with one call, and asks for a pipeline once a run.
- `render::draws_can_merge`, the rule `build_instanced_batches` had inside it.
- `foliage_surface.slang` is such a pipeline. `RecorderReport::draw_calls` counts the calls.
- The corrected wind formula, in which a plant's sway rate does not follow the wind's speed, and a
  check that a gust alone gives a plant motion vectors: the surface already kept the frame before's
  wind as well as its time.
- A count of the holes the opaque pass would leave if its depth disagreed with the prepass's
  (`evidence/holes.txt`). There are none.
- The third-person demo gives each part of each plant its own identity in the sort key, so the draws
  that can merge are neighbours.

## Impact

- Specs: `foliage` (one added requirement).
- Code: `src/rendering/pipeline/`, `src/rendering/foliage_surface/`, `src/servers/render/`,
  `src/foliage/` (the wind formula), `samples/14-third-person/`.
- Instancing leaves the picture as it was: the golden still matched to the bit before the wind formula
  was corrected. The correction moves the trees and their shadows, and the golden was redrawn for it.
