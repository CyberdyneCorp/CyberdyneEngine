# `src/rendering/model_surface/` — layer 4

How the forward frame draws an imported model where its own shaders cannot: a surface cut out by its
alpha, seen through, seen from both sides, or with textures that clamp or mirror.

**Governed by**: `rendering-materials-and-shading` — "Imported model surfaces". Changes:
`openspec/changes/carry-gltf-textures/`, `openspec/changes/draw-glass-on-models/`.

It declares no pass. It is a pipeline for each of the frame's depth, shadow, opaque and transparent passes, one
side or two, rigid or skinned, which a draw selects through `FrameRecorder::set_draw_pipeline`. The
frame's own shaders are untouched, so a model that asks for none of this costs what it did.

| File | What it holds |
|---|---|
| `model_surface.h` | `SurfaceTraits`, what a material asks for; `ModelSurface`, the pipelines, a row a material slot, and `select` |
| `shaders/model_surface.slang` | the passes |
| `shaders/regenerate.py` | rewrites `src/model_surface_spirv.h`, and compiles every entry point for Metal without committing it |

A renderer that has a see-through material submits its draw in the transparent layer (`see_through`), a second one with
`kInstanceShadowOnly` where `casts_when_opaque`, and says once a frame what there is to reflect (`surround`).

A renderer keeps the material in the frame's standard table and calls `set` with its slot, `place` once
a frame, and `select` for each draw. A row is 32 bytes.

* **Cut-out.** The depth prepass and the shadow pass discard; the opaque pass tests depth EQUAL and
  shades what is left.
* **Two sides.** The shading normal, map included, is turned round for a back face. The frame's shadow
  pass writes the faces the light does not meet, so that nothing shades itself; a sheet is both, and is
  written three shadow texels of its slope further away.
* **Blended.** One draw over what is behind, by the alpha.
* **Glass.** Two draws a side: the tint multiplies what is behind it, and then its own light is added. With two sides, the
  back faces first.
* **Wrap.** The frame has one sampler, which repeats. A coordinate that does not is folded and held half
  a texel of the mip being read off the edge. The gradients are those of the coordinate before.

## Tests

`render.model_surface` draws a card on a Vulkan device, validation on: the cut-out on the screen and in
the shadow map, the back against the front, the edge of a clamped image, and a skinned card against the
frame's own skinned pipelines, motion vectors included; a blended card at every alpha, and glass before colours.

## Known limits

* Drawn with Vulkan only; `ModelSurface::supported` says so. The Metal compile is checked and nothing has
  drawn with it.
* An anisotropic filter reads along a line, which a held coordinate does not keep inside the image.
* A cut-out with one side casts no shadow from the side the light is on, as nothing with one side does here.
* A cut-out is in or out, without dither. Glass does not refract, and does not reflect the scene.
