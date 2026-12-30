## 1. One place for them

- [x] `cy_sample_authored_effects`: `AuthoredEffects` and the five points where the frame calls it
- [x] A free slot of the frame's texture table, taken a frame at a time

## 2. Ambient occlusion and contact shadows

- [x] `AmbientOcclusion` and `ContactShadows` read from the world and drawn; no farther than a GI cell under global illumination
- [x] The contact trace's strength and its fade with the distance; SPIR-V and Metal modules regenerated
- [x] `scene.create-ambient-occlusion`, `scene.create-contact-shadows`, the Create menu, ranges in the inspector
- [x] `unit.editor_effect_settings`, `smoke.editor_effects`, `integration.rendering_contact_shadows`, the editor's tests

## 3. Decals

- [x] `Decal` read from the world and drawn; images, order, angle and distance; none on characters unless asked
- [x] A picture and not only a mask in `cy.decal`; modules regenerated
- [x] The box and a mark in the viewport, and a click on the mark
- [x] `scene.create-decal`, `asset.assign` of a texture, the Create menu, ranges in the inspector
- [x] A game's own, by the name of a `Decal` of the world: 256, the oldest go first; in no saved state
- [x] The image packaged; one that is missing refused by the cook and named by the viewport
- [x] Fewer elements tried on each cluster
- [x] `smoke.editor_effects`, `smoke.gltf_textures`, `integration.authored_play`, `unit.render_forward`, the editor's tests

## 4. Colour grading, vignette and film grain

- [x] Vignette and grain in the graded resolve, after the table and before the dither
- [x] `ColourGrading` read and baked into one table, again only when it changes; manual and automatic exposure
- [x] A `.cygrade` or `.cube` of the project: seen when it is saved, named when it cannot be read
- [x] The look and the table it names carried by the cook, or refused
- [x] `scene.create-colour-grading`, the Create menu, ranges in the inspector
- [x] `smoke.editor_effects`, `render.grading`, `unit.rendering_grading`, `integration.authored_world`

## 5. Upscaling

- [x] `Upscaling` read from the world, a player's choice before it; the engine's temporal upscaler at the frame's temporal stage
- [x] The global illumination resized in place; the sea, the motion readback, metering and outlines at two extents
- [x] The clouds' noise turned while a picture is rebuilt
- [x] `render_scale` and `sharpness` in a packaged world's settings file and on its command line
- [x] `scene.create-upscaling`, the Create menu, ranges in the inspector
- [x] `smoke.editor_effects`, `smoke.gi_gpu_live`, `unit.rendering_selection`, `integration.render_assembly`, `integration.ship_manifest`

## 6. Depth of field and motion blur

- [x] `DepthOfField` and `MotionBlur` read from the object of the `Camera` that a picture is seen through
- [x] The editing view without them; the Game view, Play and packaged games with them
- [x] What is behind a near thing estimated from around it; the Metal modules' buffers in the backend's order
- [x] `scene.add-depth-of-field`, `scene.add-motion-blur`, the Create menu, ranges in the inspector
- [x] `smoke.editor_effects`, `unit.editor_effect_settings`, `render.depth_of_field`, `unit.render_dof`, `unit.rendering_motion_blur`

## 7. What the project does not have

- [x] A look whose table is outside the project named and left out; a decal's image that is no identity named, and not a plain patch
- [x] A click on a decal's mark; decals on terrain and grass; occlusion in fog, under global illumination and before a moving camera
- [x] The committed worlds compared with the pictures of the commit before this change

## Not done here

- [ ] Run on Metal, on Windows and on arm64
