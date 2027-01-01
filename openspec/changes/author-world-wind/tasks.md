## 1. The wind

- [x] `Wind` read from the world; `WorldWind`: gusts, distance carried, easing
- [x] Painted plants, grass, mist, clouds and the material wind field follow it
- [x] The ocean follows it, and changes over four seconds
- [x] The same bytes without one

## 2. The editor

- [x] `scene.create-wind`: create or select, undo, MCP; the Create menu; ranges and tooltips
- [x] The inspector saves the world the runtime reads

## 3. Tests and records

- [x] `integration.packaged_play` (a game changes the wind), `smoke.packaged_waters`
- [x] `unit.editor_wind_settings`, cases in `smoke.editor_foliage`, `smoke.editor_ocean` and `unit.editor_fog_settings`, the editor's tests
- [x] Mutations in `evidence/falsification.txt`, measurements in `evidence/measurements.txt`
- [x] The editor's README, the fog and ocean guides

## 4. Not done here

- [ ] Particles: an effect's wind field is a name without data in an authored world
- [ ] A wind that differs from place to place
