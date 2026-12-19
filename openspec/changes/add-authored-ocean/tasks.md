## 1. Authoring and runtime

- [x] Create an Ocean in the Hierarchy with undo and scene persistence.
- [x] Read the same Ocean contract in CyberWater and consume it in a game sample.
- [x] Wire the ocean renderer into the native editor viewport in [preview-authored-ocean](../preview-authored-ocean/proposal.md).

## 2. Surface and evidence

- [x] Add opt-in filtered ripple normals and a roughness-dependent highlight.
- [x] Add denser near-camera geometry, foam breakup and crest light to the opt-in path.
- [x] Broaden the visual spectrum and soften planar reflections without changing refraction.
- [x] Break up coherent surface crests with a bounded render-only crossing swell and resolution-aware fade.
- [x] Retain model-seeded foam between frames and soften coherent reflections on wind-roughened water.
- [x] Bound shallow refraction taps by terrain depth and add crest transmittance.
- [x] Capture matched game-sample views and report whole-frame Metal timings.
- [ ] Profile water-only GPU time and verify motion on representative devices.
- [ ] Validate Vulkan, Metal and moving-camera stability.
