# Tasks

## 1. Engine

- [x] 1.1 Erosion as Jacobi passes held to its bounds; the halo as the sum of passes; seeded noise and a key that carries it. Regression tests in `integration.terrain_authoring`.
- [x] 1.2 `ModifierKind::Heightmap` and `read_heightmap`.
- [x] 1.3 `terrain.evaluate` request format 2, format 1 still read; `terrain.heightmap.put`; resizing marks all navigation stale. Tests in `integration.editor_backend_terrain`, one through the real importer.

## 2. Editor

- [x] 2.1 Authored size: `terrain.resize`, `terrain.create`'s arguments, the default for older documents.
- [x] 2.2 Generator commands and `terrain.modifier.set` from one table.
- [x] 2.3 `terrain.heightmap.import`, and `TerrainEngine::supply` with its missing, changed and refused cases.
- [x] 2.4 Panel forms, parameters in the stack, and placing a generator with a gesture.
- [x] 2.5 MCP parity tests; the committed generator fixture both languages check.

## 3. Records

- [x] 3.1 READMEs: `editor/README.md` (Terrain tools), `src/terrain/README.md`, `src/editor_backend/README.md`.
- [x] 3.2 Snapshots refreshed, and `docs/design/images/editor-terrain-generators.png` added.
- [x] 3.3 Mutation proofs in `evidence/falsification.txt` (`evidence/mutate.py`).
- [ ] 3.4 On archive, map the added requirements as `tools/roadmap/requirements-coverage.toml`'s comment says.
