# Tasks

## 1. Textures

- [x] 1.1 Three textures a layer in the table, the shader and the reference; version 2.
- [x] 1.2 Block encoding on the job system and a decoder, in `cy::import`, with digests of the encoder's output.
- [x] 1.3 The map cook writes blocks from arithmetic every machine agrees on; the loader keeps or decodes them.
- [x] 1.4 The editor compresses a layer's images on first use, on worker threads.
- [x] 1.5 `content/terrain/textures` at 1024 from the same originals; `make_ground_textures.py --check`.

## 2. Drawing

- [x] 2.1 `PipelineSetup::material_anisotropy`, and `ground_anisotropy` for the tier.
- [x] 2.2 Cells of offset and turned texture, with continuity and normal tests.
- [x] 2.3 The viewport's brightness explained and held by a test.

## 3. Records

- [x] 3.1 Before and after captures, cost, memory and load times (`evidence/cost.txt`).
- [x] 3.2 Mutation proofs (`evidence/falsification.txt`, `evidence/mutate.py`).
- [x] 3.3 READMEs, the RTS map guide, the textures' provenance.
- [ ] 3.4 The third-person demo: load the map with `LayerTexels::Blocks` and set `material_anisotropy`.
- [ ] 3.5 On archive, map the added requirements as `tools/roadmap/requirements-coverage.toml`'s comment says.
