# Tasks

## 1. Engine

- [x] 1.1 `terrain.evaluate` request format 3 with a stroke in progress. Test in `integration.editor_backend_terrain`.

## 2. Editor

- [x] 2.1 The ray against the evaluated surface (`terrain_surface`): raised ground, slope, edge, miss, hole, placed terrain.
- [x] 2.2 Brush precedence, cancel and lost press in `interaction`.
- [x] 2.3 `viewport.toggle-terrain-brush` and the panel's checkbox.
- [x] 2.4 Strokes, the live request and the ring in the viewport panel; one stroke path shared with the terrain panel.
- [x] 2.5 Presses on floating controls stay with them; stack buttons use glyphs the fonts have. Regression tests for both.

## 3. Records

- [x] 3.1 `editor/README.md` and `src/editor_backend/README.md`, with the screenshot.
- [x] 3.2 Stroke-to-picture time measured in the real window: `evidence/latency.txt`.
- [x] 3.3 Mutation proofs in `evidence/falsification.txt` (`evidence/mutate.py`).
- [ ] 3.4 On archive, map the added requirements as `tools/roadmap/requirements-coverage.toml`'s comment says.
