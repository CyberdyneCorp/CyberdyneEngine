## 1. The fit

- [x] `fit_sun_shadows`, `sun_cascade_clip`, `select_sun_cascade` in `rendering/lighting/cascades.h`
- [x] The world's map stepped and snapped, so that something moving at its edge does not resize it

## 2. The maps

- [x] `pipeline/sun_shadows.h`: the tiles, the atlas made when it is first needed, its device time
- [x] The view block's four fields, "one map that fills its texture" by default
- [x] A view block for each cascade, and the shadow pass drawing each into its tile
- [x] `AssemblyView::sun_cascade_casters` and `FrameAssembly::cascade_casts`

## 3. The readers

- [x] Surfaces, plants and grass by one selection in `cy/frame.slang`
- [x] The fog's march and its twin on the processor
- [x] Every embedded header that reads the block generated again, SPIR-V and MSL

## 4. The authored frame

- [x] The fit from the camera, the box of the frame's instances and how far off the farthest in view is; the atlas before it is bound
- [x] `world sun` from a packaged game

## 5. Tests and records

- [x] `unit.render_lighting`, `unit.rendering_fog`, `integration.render_pipeline`, `integration.render_assembly`,
  `render.volumetric_fog`, `smoke.editor_sun_shadows`, `smoke.editor_foliage`
- [x] Mutations in `evidence/falsification.txt`, measurements in `evidence/measurements.txt`
- [x] READMEs and the coverage map

## 6. Not done here

- [ ] A run on Metal or D3D12
- [ ] The lit faces in the sun's maps, with an offset by slope
- [ ] A terrain's patches culled for each cascade
