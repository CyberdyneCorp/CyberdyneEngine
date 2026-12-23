# Author terrain size, generators and heightmaps in the editor

## Why

The editor's terrain was one fixed size (128 m over two engine tiles) and could only be shaped by
brush strokes. The engine's modifier stack already evaluates noise, erosion, craters and roads, and
the import pipeline already cooks height grids, but no author could reach any of it.

## What Changes

- The terrain root records its extent and tile count. `terrain.resize` changes them, and
  `terrain.create` takes them. A terrain that records neither is 128 m over two tiles, as before.
- `terrain.noise.add`, `terrain.erosion.add`, `terrain.crater.add` (a mound when positive) and
  `terrain.road.add` add generator modifiers to the same stack as strokes. `terrain.modifier.set`
  changes one of their parameters in place.
- `terrain.heightmap.import` runs the heightfield importer with every property of the grid stated,
  puts the result beneath the stack and sizes the terrain to it.
- All of these are single undoable transactions with forms in the terrain panel and the same
  commands over MCP.
- `terrain.evaluate` gains request format 2, which carries every modifier kind. Format 1 is still
  read. `terrain.heightmap.put` gives the engine a cooked grid, which stacks then name by content.
- Five engine faults these modifiers exposed are fixed: see `design.md`.

## Impact

- Specs: `terrain`, `editor-architecture`.
- Code: `src/terrain`, `src/editor_backend`, `editor/crates/cy-editor-services`,
  `editor/crates/cy-editor-shell`.
- Not changed: sculpting in the 3D viewport, terrain materials on the GPU, streaming.
