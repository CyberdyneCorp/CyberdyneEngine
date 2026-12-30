## 1. History

- [x] A history of a fixed extent, its release, and a volume's sixteen places, in `src/rendering/temporal`
- [x] The march with a history, and the processor's rule it follows
- [x] The authored frame's fog uses it

- [x] It outlives a turn of the camera and a moving lamp, and the anti-aliasing's cuts
- [x] A march of its own for a moving camera

## 2. The dark sky

- [x] Dither in the resolve, asked for by a frame with fog, and in a metered exposure's

## 3. Drifting mist

- [x] `FogNoise` on the global fog and on volumes, on the processor and the device
- [x] Fields on both objects, created, edited, undone and saved by the editor, and given to an older world's fog
- [x] One wind for mist, grass and plants
- [x] The dusk world, by its script

## 4. Tests and records

- [x] `unit.rendering_fog`, `unit.render_temporal`, `render.volumetric_fog`, `render.volumetric_fog_history`,
  `unit.editor_fog_settings`, `smoke.editor_volumetric_fog`, the editor's fog tests
- [x] Mutations in `evidence/falsification.txt`, measurements in `evidence/cost.txt`
- [x] READMEs and the coverage map's note

## 5. Not done here

- [x] Run on Metal: `smoke.editor_volumetric_fog` on CI's Mac
- [ ] Run on D3D12
- [ ] An authored wind
- [ ] Bounced light in an assembled frame's fog
