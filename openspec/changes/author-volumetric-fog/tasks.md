## 1. The fog module

- [x] Volumes with a rotation, sixteen to a frame, in the host march and the device's
- [x] `FogBackdrop`: the fog over what no surface covers
- [x] `fog_settings_for`: the quality tiers
- [x] The march's device time

## 2. The authored frame

- [x] Read `VolumetricFog` and `FogVolume`, choose the volumes in view, attach the stage
- [x] Light the fog by the sky the frame draws
- [x] `FrameAssembly::set_volumetric_fog`

## 3. The editor

- [x] `scene.create-fog`, `scene.create-fog-volume`, the Create menu
- [x] The volumes' outlines in the viewport

## 4. The RTS map

- [x] A light haze, with every unit where it was and the frame within its budget

## 5. Tests and records

- [x] `unit.editor_fog_settings`, `unit.rendering_fog`, `smoke.editor_volumetric_fog`, the editor's `fog_objects`
- [x] The packaged picture against the viewport's, in fog (`smoke.packaged_materials`)
- [x] Measurements in `evidence/cost.txt`
- [x] READMEs

## 6. Not done here

- [ ] Run on Metal and on D3D12
- [ ] Fog on the authored ocean and on particles
