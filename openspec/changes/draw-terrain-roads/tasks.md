# Tasks

## 1. Engine

- [x] 1.1 `smooth_road`: the curve and the height along it (`road.h`). Tests in `integration.terrain_authoring`.
- [x] 1.2 `RoadProfile::Roadbed`: level across, shoulders, worn surface centred on the line; the old profile kept byte for byte.
- [x] 1.3 `evaluation_key` hashes only the pieces of a road that reach a tile; random edits still equal a whole evaluation.
- [x] 1.4 `terrain.evaluate` record 6, ground under each point, and a road in progress of either kind.

## 2. Editor

- [x] 2.1 Falloff and surface as road parameters; roads without a falloff sent as before.
- [x] 2.2 `RoadLine`: the curve as drawn, and what a press takes hold of.
- [x] 2.3 The Roads tool in the viewport: place, carry on, insert, drag, remove, cancel, choose.
- [x] 2.4 The live road while a point is dragged.

## 3. Records

- [x] 3.1 `editor/README.md`, `src/editor_backend/README.md`, `src/terrain/README.md`, with the picture.
- [x] 3.2 Dragging measured against the brush in the real window: `evidence/latency.txt`.
- [x] 3.3 Mutation proofs in `evidence/falsification.txt` (`evidence/mutate.py`).
- [ ] 3.4 On archive, map the added requirements as `tools/roadmap/requirements-coverage.toml`'s comment says.
