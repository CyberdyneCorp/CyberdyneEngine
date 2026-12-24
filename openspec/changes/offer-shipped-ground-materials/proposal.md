# Offer the shipped ground materials in the terrain editor

## Why

The engine ships seven photographed grounds, and the RTS map is drawn with them. An editor user could
not reach them: a layer took a path inside the project, a new terrain was grey, and the panel tinted each
layer teal, violet or copper whatever it was made of. A layer whose image was missing said so only on the
runtime's error stream.

## What Changes

- A terrain layer can name a shipped ground as `engine:ground/<name>`: grass, dirt, rock, sand, gravel,
  meadow or field. `content/terrain/textures/materials.txt` lists them with their colour, repeat and
  pattern, and the editor and its hosted runtime both read that list.
- The Terrain panel shows a button with a preview for each. It adds the layer, or selects it when the
  terrain has it.
- The unpainted ground has a material: `terrain.create` takes one, and `terrain.ground.set` changes it.
- The panel draws its surface in the colours the viewport's ground averages to.
- The panel names every layer whose image is missing or cannot be read.

## Impact

- Specs: `editor-architecture`, `editor-viewport-and-gizmos`.
- Code: `content/terrain/textures`, `editor/crates` (services, shell),
  `samples/05b-editor-window/runtime`.
- Not changed: worlds saved before this. Their terrains have no `ground` field and stay grey, and a
  layer that names a project image is drawn as it was, at 3 m a repeat.
