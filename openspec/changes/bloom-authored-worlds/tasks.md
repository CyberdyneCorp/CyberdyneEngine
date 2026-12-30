## 1. The setting

- [x] `Bloom` read from the world, and turned into the chain's settings by the exposure in force
- [x] `FrameAssembly::set_bloom`; `AuthoredExposure::stops_in_force`
- [x] The chain attached to the authored frame, timed, and off for the debug views

## 2. The chain

- [x] The first level steadied by a history along the motion vectors
- [x] A light that appears glows in its first frame
- [x] Infinite and invalid colour held to what a half can hold, in the shader and in `bloom_prefilter`
- [x] SPIR-V and Metal modules regenerated

## 3. The editor

- [x] `scene.create-bloom`: create or select, undo, MCP; the Create menu
- [x] Ranges and tooltips in the inspector, and numbers outside them refused by `scene.set-field`
- [x] The inspector saves the world the runtime reads

## 4. Tests and records

- [x] `unit.editor_bloom_settings`, `smoke.editor_bloom`, act 8 of `smoke.packaged_materials`, cases in `render.bloom` and
  `integration.render_pipeline`, the editor's tests
- [x] Mutations in `evidence/falsification.txt`, measurements in `evidence/measurements.txt`
- [x] The fog guide, READMEs, a picture with and without, the coverage map's note

## 5. Not done here

- [ ] Run on Metal, on Windows and arm64, and on D3D12, which has no modules of the chain
- [ ] Lens dirt and the anamorphic streak in authored worlds
- [ ] Ranges for the fields of other components
