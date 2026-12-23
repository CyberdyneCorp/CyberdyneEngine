# Tasks

## 1. The surface function

- [x] 1.1 `cy/layered_surface.slang`: bounded layers, height blending, side projection, tiling break, normals, macro and meso variation, compiled for SPIR-V and Metal
- [x] 1.2 `cy::rendering-layered-surface`: the table and the processor's reference, with `unit.rendering_layered_surface`
- [x] 1.3 `render.layered_surface`: the shader on a device against the reference, at every tier
- [x] 1.4 Compile the module in `smoke.material_slang`

## 2. The map's data

- [x] 2.1 Share the painting's evaluation between the bake and the layer map (`GroundWeights`), the baked bytes unchanged
- [x] 2.2 Cook the layer map and two textures a layer; load them; refuse a set that contradicts itself
- [x] 2.3 `surface` in `.cymap`, for stone and gravel
- [x] 2.4 Report texels that blend more than four layers, with the heaviest loss's layer and place

## 3. Evidence

- [x] 3.1 Mutations of the shader, the reference and the cook, each red (`evidence/falsification.txt`)
- [x] 3.2 The baked path unchanged (`evidence/baked-path.txt`)

## 4. Drawing with it

- [x] 4.1 A gradient sample of the bindless table in `cy/material.slang` and in `cy/frame.slang`'s Metal globals; regenerate the committed SPIR-V and MSL
- [x] 4.2 A layered fragment entry in the RTS renderer: `ICyLayerSource` over set 3 and the table, `input.normal` set, `cyShadeForward` called
- [x] 4.3 Upload the layer textures, the layer map and the packed table; create the variant and select it for the terrain's draws
- [x] 4.4 The region's corner relative to the camera, subtracted in double precision each frame
- [x] 4.5 Tiers and the baked fallback, with the path taken reported
- [x] 4.6 A golden image of the layered ground, and the existing one unchanged with the baked path
- [x] 4.7 Measure at 1080p as `design.md` says, and record it in `evidence/`
- [x] 4.8 Read the layers in the editor's viewport: `LayeredGround` shared as `cy::rendering-layered-ground`, `TerrainGround` in the runtime, `smoke.editor_terrain_layers`, cost and mutations in `evidence/editor-viewport.txt`
- [x] 4.9 Textures for grass, dirt, sand, meadow and field, and for rock and gravel: `art` in `.cymap`, `content/terrain/textures`
