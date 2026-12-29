## 1. The grid

- [x] `gi::MediaVolume`: a grid that stands in the world, asked a few points a frame, with its noise averaged away
- [x] The frame's sky by how much of it each point sees

## 2. The frame

- [x] The authored frame's fog takes it where the GI lights the surfaces
- [x] It is one of the fog's surroundings: coming and going end the history

## 3. The packaged game

- [x] `cy::rendering-gi-world`, out of the editor's preview
- [x] A packaged world lit by its GI, bodies that move included

## 4. Tests and records

- [x] `integration.render_gi_media`, `unit.rendering_fog`, `smoke.editor_fog_bounce`, `smoke.packaged_materials`
- [x] Mutations in `evidence/falsification.txt`, measurements in `evidence/cost.txt`
- [x] READMEs and the coverage map

## 5. Not done here

- [ ] Baked light in the fog, or on an authored frame's surfaces
- [ ] The GI on Metal, where neither surfaces nor fog have it
- [ ] The game's interface to the GI (ABI 1.9) in a packaged game
- [ ] Terrain, plants and characters that throw light back
