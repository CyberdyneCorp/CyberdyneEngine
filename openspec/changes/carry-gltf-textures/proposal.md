# Carry the textures of a glTF model

## Why

A model imported from glTF arrives with its colours and without its textures. FBX keeps the base colour's,
so the same model re-exported loses its look, and the way round is a material graph made by hand for every
material. The models of `samples/12-rts` have carried images since they were made, and none has been drawn.

## What changes

- The glTF importer cooks the images a material names: base colour and emissive as colours, normal and
  metallic-roughness and occlusion as data. They are read from files beside the source, from data URIs and
  from the buffers of a `.glb`.
- Factors, normal scale, occlusion strength, a texture transform the maps share, the samplers' wrap, the
  alpha cutoff and the two-sided flag are carried. What is not, is named in the report: UV sets above the
  first, transforms that differ within a material, blending, other image formats and material extensions but
  `KHR_materials_emissive_strength`.
- The cooked material holds up to four texture ids and their wrap. One that needs none of it is written as
  before, byte for byte.
- The viewport's frame, which Play and the packaged game draw with, binds all four maps, and draws cut-out,
  two-sided and clamped or mirrored materials with pipelines of their own, still, shadowed and skinned.
- A missing, damaged, oversized or outside image is refused by name. A base colour that cannot be read is a
  checker of magenta, so nobody takes it for the model.
- Importing a `.gltf` in the editor copies the buffers and images it names. The viewport takes up a material
  and a texture that were imported again.

## Impact

- Specs: `asset-import-pipeline`, `rendering-materials-and-shading`.
- Code: `tools/import`, `src/rendering/model_surface` (new), `samples/05b-editor-window/runtime`,
  `samples/17-authored-world`, `editor/crates/cy-editor-services`.
- The glTF importer's version moves to 4, so every glTF cooks again. Those without textures cook to the same
  bytes; the models of the strategy game gain the textures they already hold.
