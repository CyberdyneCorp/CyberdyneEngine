## 1. The fog

- [x] Lamps in the host march and the device's, out of the frame's clusters
- [x] A spot's shadow from its tile of the atlas

## 2. Spot shadow maps

- [x] `choose_spot_shadows`, `SpotShadowAtlas`, and its device time
- [x] A view block for each tile; casters culled for each spot, the sun's list unchanged

## 3. The authored frame

- [x] Maps and lamps where a world has fog, and nothing new where it has none
- [x] A dusk world in `samples/17-authored-world`, authored by its script

## 4. Tests and records

- [x] `unit.rendering_fog`, `integration.render_pipeline`, `integration.render_assembly`, `render.volumetric_fog`,
  `smoke.editor_volumetric_fog`, `smoke.packaged_world`
- [x] Mutations in `evidence/falsification.txt`, measurements in `evidence/cost.txt`
- [x] READMEs and the coverage map's note

## 5. Not done here

- [ ] Run on Metal and on D3D12
- [x] Spot shadows on surfaces: `shadow-surfaces-from-spots`
- [ ] Shadows of point lights
