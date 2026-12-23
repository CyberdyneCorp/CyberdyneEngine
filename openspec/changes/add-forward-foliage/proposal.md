# Draw trees and plants in the forward frame

## Why

`foliage` requires plants to be culled, shaded and shadowed by the same passes as other geometry, to
answer the wind on the GPU, and to lose detail with distance. None of it was drawn: the standard
material has `alpha_cutoff` and `two_sided`, and no pass of the frame read them; the wind had a
processor's evaluation and no shader; and the trees of the sample games were cones and blobs built
in code.

## What changes

- `cy/foliage_wind.slang`: `cy::foliage::evaluate_response` for a vertex stage.
- `cy::rendering-foliage-surface` (`src/rendering/foliage_surface/`), a new module: a depth, a shadow
  and an opaque pipeline for a cut-out, two-sided, wind-moved surface that light comes through; mips
  that keep a cut-out's coverage; and a level choice with a dithered cross-fade. A draw selects it,
  so the frame's own shaders, and what an opaque draw costs, are unchanged.
- `FramePipelines::create_surface_variant`, which builds a pass's pipeline from a caller's shaders,
  and `pack_normal_scalars`.
- `content/vegetation/`: a fir, a broadleaf, a shrub and a fern derived from CC0 models, and
  `tools/content/make_plants.py`, which derives them.
- `samples/14-third-person` draws its pines, oaks, bushes and a new fern as those plants. The kit's
  stylised ones remain behind `--no-plants`, and in the RTS.

Left for later: grass, which has its own change; instancing and aggregate representations; the
`wind` field sampled on the device; the editor's foliage tools, still deferred.

## Impact

- Specs: `foliage` (three added requirements).
- Code: `src/rendering/foliage_surface/`, `src/rendering/pipeline/`, `src/rendering/shaders/cy/`,
  `samples/14-third-person/`, `tools/ship/package.py`.
- The repository gains 9.4 MB of content, and the packaged third-person game 46 MB: its plants'
  textures are uncompressed RGBA8 with mips.
