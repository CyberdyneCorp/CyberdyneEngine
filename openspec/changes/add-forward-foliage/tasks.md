# Tasks

## 1. The surface

- [x] 1.1 `cy/foliage_wind.slang`, held to `cy::foliage::evaluate_response` on a device
- [x] 1.2 `FramePipelines::create_surface_variant` and `pack_normal_scalars`
- [x] 1.3 Depth, shadow and opaque pipelines: cut-out, two sides, transmission, motion vectors
- [x] 1.4 Coverage-preserving mips
- [x] 1.5 Level choice with a dithered cross-fade
- [x] 1.6 Leaf alpha from a sharper mip, so thin foliage does not fuse

## 2. Content

- [x] 2.1 `tools/content/make_plants.py`, its originals pinned by digest
- [x] 2.2 `content/vegetation/`: fir, broadleaf, shrub, fern, with provenance and licence records

## 3. The third-person demo

- [x] 3.1 Cook the plants with their mips and load them; refuse a set that is cut short or altered
- [x] 3.2 Draw pines, oaks, bushes and ferns as plants, each with its level and its sway
- [x] 3.3 Package them with the shipped game
- [x] 3.4 The gameplay unchanged, digest for digest; the golden still redrawn

## 4. Evidence

- [x] 4.1 Mutations, each red (`evidence/falsification.txt`)
- [x] 4.2 Cost at 1080p, on the hillside and on a dense one (`evidence/cost.txt`)

## 5. Later

- [ ] 5.1 Sample the `wind` field on the device, so a gust crosses a treeline
- [ ] 5.2 Stop reading the instance history back from device memory, instance plants, and draw a distant forest as aggregates
- [ ] 5.3 Compress the plants' textures
- [ ] 5.4 Draw it on Metal
