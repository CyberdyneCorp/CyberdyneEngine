## 1. The maps

- [x] The lit faces kept, by a mirrored projection; `spots_without_map`, `write_spot_shadows`, the atlas' view
- [x] The view block's two fields, "none" by default

## 2. The surfaces

- [x] `spotShadowVisibility` in `cy/frame.slang`: bounded, checked, filtered and biased in the map's own texels
- [x] `cy/spot_shadow_bias.slang`: an offset that clears the derivatives' plane and the shading normal's both
- [x] Every embedded header that reads the block regenerated, SPIR-V and MSL
- [x] The block's fields, the lights and the cluster elements where the CPU writes them in every Metal module

## 3. The authored frame

- [x] Maps whenever a casting spot is in the picture, one texture slot for them, and nothing new without one
- [x] A casting spot without a map named once, by the editor's window and by a packaged game

## 4. Tests and records

- [x] `smoke.editor_spot_shadows`; cases in `smoke.editor_foliage`, `smoke.editor_surface_materials`,
  `smoke.editor_authored_frame_vulkan`, `integration.render_pipeline`, `unit.particle_modules`
- [x] `render.spot_shadow_bias`, told of surfaces by wrong planes and wrong normals
- [x] Mutations in `evidence/falsification.txt`, measurements in `evidence/measurements.txt`
- [x] READMEs, the shipping guide and the coverage map's notes

## 5. Not done here

- [x] The ball's case on Metal, after the offset changed: passes. `integration.rhi_metal_shader`'s report: no derivative leaves its triangle
- [ ] Why the old offset was dark on Metal; anything on D3D12
- [ ] Shadows of point lights; tiles of several sizes; maps kept from frame to frame
- [ ] Hardware comparison, a rotated disc and contact hardening for a spot's map
