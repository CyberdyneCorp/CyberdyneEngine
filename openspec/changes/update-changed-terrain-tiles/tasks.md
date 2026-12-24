# Tasks

## 1. Engine

- [x] 1.1 `evaluation_key()` and `update_region()`, with a randomised comparison against a whole evaluation.
- [x] 1.2 Request format 4 and reply format 2, with a randomised comparison and lost replies.

## 2. Editor

- [x] 2.1 Changed tiles written over the evaluation held; a reply that does not fit is refused whole.
- [x] 2.2 The panel's picture redrawn by tile.
- [x] 2.3 Brush spacing as a fraction of the radius, with a regression test.

## 3. Viewport

- [x] 3.1 Changed tiles copied into the drawn buffers, compared pixel for pixel with a full upload.
- [x] 3.2 The layer map sent only when a texel changed.

## 4. Records

- [x] 4.1 Before and after in the real window: `evidence/latency.txt`.
- [x] 4.2 Mutation proofs in `evidence/falsification.txt` (`evidence/mutate.py`).
- [x] 4.3 Lower, smooth, flatten, paint and hole used in the real window.
- [x] 4.4 `src/terrain/README.md`, `src/editor_backend/README.md`, `editor/README.md`.
- [ ] 4.5 On archive, map the added requirements as `tools/roadmap/requirements-coverage.toml`'s comment says.
