# `src/rendering/foliage_surface/` — layer 4

How a plant is drawn by the forward frame: leaves cut out of a card and seen from both sides, light
through them, the wind in the vertex stage, and a dithered cross-fade between levels.

**Governed by**: `foliage` — "Wind response", "Foliage geometry classes", and the rule that plants
are "culled, shaded, and shadowed by the same passes as other geometry". Change:
`openspec/changes/add-forward-foliage/`.

It declares no pass. It is a pipeline for each of the frame's depth, shadow and opaque passes, which
a draw selects through `FrameRecorder::set_draw_pipeline`. The frame's own shaders are untouched, so
an opaque draw costs what it did.

## The files

| File | What it holds |
|---|---|
| `foliage_surface.h` | `FoliageSurface`: the pipelines, the wind's set, and `select`, which a draw callback forwards to; `pack_place`, which writes a plant's vertex channels |
| `level_fade.h` | `choose_levels`: the engine's LOD selection turned into one draw or two with a fade word each |
| `coverage_mips.h` | `build_coverage_mips`: a cut-out's mip chain with every level keeping the first one's share of solid texels |
| `shaders/foliage_surface.slang` | the three passes |
| `cy/foliage_wind.slang` | `cy::foliage::evaluate_response` for a vertex stage, a standard-library module so other vegetation shares it |
| `shaders/regenerate.py` | rewrites `src/foliage_surface_spirv.h`, and compiles every entry point for Metal without committing it |

## What a renderer does

1. Material: `alpha_cutoff`, `subsurface_color` (the light a leaf lets through), `normal_texture`
   (RG the normal over the card) and `detail_texture` (R how open the texel is to the sky) of the
   standard material. They are two images because no block format holds a normal and a third channel
   well. A cutoff of zero is wood.
2. Vertices: `pack_place` writes openness and phase where a rigid mesh keeps its tangent, and height
   and radius where it keeps lightmap coordinates. Bind the latter as `GeometrySource::lightmap_uvs`.
3. A plant's yaw phase goes in its instance's `tint[3]`; a level's fade word in its draw's
   `parameter_offset`. Its `DrawSurface` stays `BlendMode::Opaque`: the cut-out is the pipeline's.
4. Each frame: `place(slot, wind)`, then record. `samples/plants/` does all of it,
   for the third-person demo and the RTS map.

5. Give each part of each shape its own `DrawSurface::mesh`. The draws that share it are then
   neighbours in the sorted list, and the recorder draws them with one call.

## Decisions

* **A draw is a run of plants.** The shader reads its record at the push constant plus the instance
  (`DrawPipelineSelection::instanced`), and everything a plant has of its own is in that record or
  its instance row, so a run is the same picture as its draws. `openspec/changes/instance-foliage/`.

* **The opaque pass does not cut out.** It tests depth `EQUAL` against the prepass, which did.
* **A leaf's alpha is read from a sharper mip than its colour**, `kAlphaFootprint` of a pixel. A
  needle thinner than a pixel, averaged and then cut at one threshold, fuses a spray into a solid
  flake. This needs a temporal pass to average the jittered frames; without one, thin foliage
  sparkles as it moves.
* **A leaf's alpha is one sample**, whatever anisotropy the frame's materials are read with: its
  footprint is made square. Most leaves are cut in the shadow map, where eight samples cost as much as
  the rest of the pass and changed nothing.
* **Still air is exactly zero displacement**, so a plant with no wind is drawn to the bit where a
  rigid mesh would be.

## What is tested

`render.foliage_surface` draws a card through the engine's frame on a Vulkan device, validation on:
the cut-out agrees between screen and shadow map, the back is shaded as the leaf turned round, light
comes through, motion vectors are the displacement `cy::foliage` computes, the two levels of a fade
are complementary, needles thinner than a pixel keep their share, and a crowd drawn instanced is
the crowd drawn one plant at a time. A camera moved past plants finds no pixel the prepass drew and
the opaque pass did not. The same suite holds the wind
module to `evaluate_response`. `unit.rendering_foliage_surface` covers the mips and the level choice.
Mutations: `openspec/changes/add-forward-foliage/evidence/falsification.txt`.

## Known limits

* Drawn with Vulkan only; `FoliageSurface::supported` says so. The Metal compile is checked and nothing
  has drawn with it.
* One wind for the whole frame: `WindFrame` is a vector the caller supplies, not a sample of the
  `wind` field a cluster. Trees on two sides of a gust sway together.
* No aggregate representation: a distant forest is many cards, not one object. Plants are culled and
  given their levels one at a time, not by `cy::foliage`'s clusters.
* The shadow pass draws the opaque list, so a plant off screen casts only as far as the cull is
  widened. A caller can give a plant's shadow a draw of its own (`render::kInstanceShadowOnly` through
  `DrawSurface::set_flags`), a level coarser or left out, as `samples/14-third-person` does.
