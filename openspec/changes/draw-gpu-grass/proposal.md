# Draw grass on the GPU

## Why

`foliage` requires dense ground cover generated on the GPU from patch descriptions. The descriptions
and their expansion exist and are tested on the processor, and nothing draws them: a meadow in every
sample is a green texture. The requirement was deferred to M14 because no sample drew dense grass.
The third-person sample's hillside is a sample that should.

## What changes

- `cy::foliage-grass`, a new target: a compute pass that derives blades from `GrassPatch`es as
  `GrassField::expand` does, and two indirect draws of them in the forward frame's depth prepass and
  opaque pass.
- `GrassField::plan`: the patches a view needs, nearest first, held to the budget's ceiling. The
  processor's `expand` goes through it, with a density falloff added to `GrassBudget`.
- `cover_ground`: patches laid from painted layers, with roads, rock, steep slopes, holes and water
  refused and counted.
- The third-person sample's hillside grows grass, at `--grass off|low|medium|high`.
- `cy/foliage_wind.slang`, shared with the foliage materials.

## What does not

- The RTS sample draws no grass. Its 200-unit stress has no room to spare in its worst frames.
- The requirement stays deferred: the renderer's arbiter does not drive the grass's budget, and the
  blades take one wind velocity for the view. The deferral says so.
- No foliage authoring.

## Impact

- Specs: `foliage` (three added requirements).
- Code: `src/foliage/`, `samples/14-third-person/host/`, `src/rendering/shaders/cy/`.
- The third-person sample's golden image changes.
