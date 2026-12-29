## 1. The setting

- [x] `Exposure` read from the world: manual, automatic, its range, its speeds, the sky's stops
- [x] The frame's stops, the atmosphere, the cloud sky, the Editor view's fill, the background
- [x] Automatic exposure by `GradingRenderer`, on the frames' clock

## 2. The editor

- [x] `scene.create-exposure`: create or select, undo, MCP; the Create menu
- [x] The inspector saves the world the runtime reads

## 3. The dusk world

- [x] Lamps of 600 to 9000 candela, EV 3.7, a sky twelve stops down; its picture taken again

## 4. Tests and records

- [x] `unit.editor_exposure_settings`, `smoke.editor_exposure`, act 7 of `smoke.packaged_materials`
- [x] Mutations in `evidence/falsification.txt`, measurements in `evidence/measurements.txt`
- [x] READMEs and the coverage map's note

## 5. Not done here

- [ ] Metal, again: its first run refused the curve's signed constant; the backend gives each its declared type since
- [ ] Run on D3D12
- [ ] Aperture, shutter and ISO; a metering mask; exposure published to materials
- [ ] Particles' brightness in physical units
