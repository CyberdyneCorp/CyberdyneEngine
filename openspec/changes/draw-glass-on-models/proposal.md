## Why

A model whose windows, bottles or leaves are see-through was drawn solid: the importer reported `alphaMode: BLEND` and
`KHR_materials_transmission` and left them out. A house with such windows is a house without windows.

## What Changes

- The glTF importer carries `alphaMode: BLEND`, with the alpha of the base colour and its texture, and
  `KHR_materials_transmission`, with its texture. The FBX and the OBJ importer carry an opacity between 0 and 1.
- A blended surface covers what is behind it as far as its alpha says. Glass lets the light behind it through, tinted by
  its colour, and reflects the sky, the sun and the lamps by its roughness. There is no refraction.
- They are drawn after everything solid, the farthest first, in the fog, under the exposure, the bloom and the fog of war,
  and with a selection's outline. Glass throws no shadow. A blended surface throws one where it is at least half opaque.
- The bounced light goes through glass and through what is blended thinner than half.
- **A world is drawn as it was until its models are imported again.** The new cooked record is written only for a
  see-through material, and a blended one that was cooked before is solid as it was.
- Fixed: transparent draws were ordered by material first and by distance after it, and by distances in steps of six per
  cent. Two panes of different glass came out in the order of their materials.

## Impact

- **Import a model again to see through it.** The importers' versions moved (glTF 5, FBX 4, OBJ 2), so each model is cooked
  once more when it is imported next. One without a see-through material cooks to the bytes it had.
- Affected capabilities: rendering-materials-and-shading, asset-import-pipeline.
- Affected code: `tools/import`, `cy/frame.slang` and the headers generated from it, `src/rendering/model_surface`,
  `src/rendering/pipeline` (blended pipeline variants, a draw made of several), `src/rendering/selection`,
  `src/servers/render` (the sort key), the authored frame and its bounced light.
- Package worlds again after this: `cy/frame.slang` changes.
