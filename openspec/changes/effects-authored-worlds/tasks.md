## 1. One place for them

- [x] `cy_sample_authored_effects`: `AuthoredEffects` and the five points where the frame calls it
- [x] A free slot of the frame's texture table, taken a frame at a time

## 2. Ambient occlusion and contact shadows

- [x] `AmbientOcclusion` and `ContactShadows` read from the world and drawn; no farther than a GI cell under global illumination
- [x] The contact trace's strength and its fade with the distance; SPIR-V and Metal modules regenerated
- [x] `scene.create-ambient-occlusion`, `scene.create-contact-shadows`, the Create menu, ranges in the inspector
- [x] `unit.editor_effect_settings`, `smoke.editor_effects`, `integration.rendering_contact_shadows`, the editor's tests

## Not done here

- [ ] Run on Metal, on Windows and on arm64
