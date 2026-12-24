# `src/rendering/layered_ground/` — layer 4

A ground drawn from its layers: the device half of [`../layered_surface/`](../layered_surface/README.md).
It owns the opaque pass's pipeline variant, the buffers of descriptor set 3 and the choice of tier.
It does not own a texture, a layer map or a mesh: the caller puts those in the frame's texture table
and names their slots in the packed layer table.

**Governed by**: `terrain` — "Layered terrain is drawn at a tier, with the bake as the fallback".
OpenSpec change `add-layered-terrain-material`.

## Using it

1. `choose_ground` says which tier the device and the texture table can draw, and why when it is not
   the one asked for. `Baked` means the caller draws its own fallback.
2. `LayeredGround::create` with the table `layered::pack_layer_table` made. `set_table` replaces it
   later, with the device idle.
3. Every frame, `place(slot, eye_from_corner(...))` after `begin_frame` returned the slot. Each slot
   has a copy, so a frame still on the device keeps its own. The last argument is the height of the water
   beside this ground, from the same corner; leave it out where there is none. Medium and High draw the
   shore. It goes by height alone, so a dry hollow as low as the water is wet too.
4. Set `PipelineSetup::material_anisotropy` to `ground_anisotropy(tier)` when the frame's pipelines are
   made. The frame binds its own sampler, so one asked for on the texture table has no effect.
5. `select` from the frame's pipeline selector, for the ground's draw in the opaque pass only. Depth
   and shadows stay the standard pipelines.
6. For a rigid mesh that should meet the ground softly, such as a rock, `select_standing` in the same
   place. The mesh keeps its own material, which turns into the ground's look over its lowest 30 cm or
   so. It needs the ground's heights in the table (`SurfaceRegion::ground`) and the Medium or High tier;
   without them it returns false and the draw stays the frame's own. The vertices must be the frame's
   rigid streams, and `place` the same corner the ground was placed by.

| Caller | Layers from | Fallback |
|---|---|---|
| `samples/13-rts-api/host/map_render.cpp` | the cooked map | the baked albedo |
| `samples/14-third-person/host/render.cpp` | the cooked hillside | the baked albedo |
| `samples/05b-editor-window/runtime/terrain_ground.h` | the edited document | the default material |

`shaders/regenerate.py` writes the committed SPIR-V. Metal compiles the shader there and has not
drawn with it, so the callers use their fallback on Metal.

`samples_layer_blocks` says whether the device samples the three block formats a layer is kept in.
Where it does not, a caller sends RGBA8 without the top level of a large image. Metal reports every
mapped format as sampled, which some Apple devices do not; nothing draws layers there yet.

## Tests

`integration.rendering_layered_ground` (the tiers, the reasons, the place in double precision, the
frame slots, the table, which meshes meet the ground), and on a device `smoke.rts_api_map` and `smoke.editor_terrain_layers`.
