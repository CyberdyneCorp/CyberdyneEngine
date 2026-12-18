## 1. Capture reference

- [x] Add the shared-field CPU capture and retain the default device dome.
- [x] Add a smoke check for routing, image change and digest identity.
- [x] Execute and review the A/B on Metal, with an identical local water-shader compatibility workaround on both paths.

## 2. Real-time cloud quality

- [x] Add an opt-in per-pixel GPU march driven by a bounded density brick from the same CloudField as the shadow field.
- [x] Extend coverage to a curved altitude shell with a two-rate density grid and compare on Metal.
- [x] Generate density on GPU and verify occupied voxels against the CPU field.
- [x] Improve scattering, detail and directional sampling, and review same-scene examples on Metal.
- [x] Expose the reusable engine pass and fragment shader, with a second device client independent of the demo.
- [ ] Validate quantitative lighting agreement against the CPU reference.
- [x] Record an opt-in 1080p bright cumulus camera move using anchored density and finer view/light integration.
- [x] Add explicit profiling tiers, quantized weather upload, and matched 1080p game/capture benchmarks.
- [x] Add independent artist controls for coverage, a stratus deck and ground/self-shadows; skip work for a clear volume.
- [x] Author a scene CloudVolume in the editor and preview it with the reusable device cloud renderer.
- [ ] Bind projected cloud shadows to the editor viewport terrain.
- [ ] Validate gust/drift coherence and temporal reconstruction without trailing edges.
- [ ] Compare against Unreal with matched camera and lighting and record device timings.

## 3. Consolidation

- [x] Preserve all three published deltas and historical Metal comparisons.
- [x] Keep rejected lab variants outside the runtime and retain timing data.
- [x] Regenerate the shared shader consumers and validate Metal AIR and Vulkan SPIR-V.
- [x] Exercise preset selection, quality, coverage and self-shadow through the generated Inspector and verify the reopened world fixture.
- [x] Keep atmospheric horizon filtering optional and separate from editor preview shading.
- [x] Repeat the game and hosted viewport captures with the combined build on a native graphics device (Vulkan, RTX 5060).

## 4. Vulkan validation and image quality

- [x] Make the density kernel's weather wrap agree with the CPU field on Vulkan for map edges that are not a power of two, with a regression case in the independent density client.
- [x] Replace the shared view-sample offset with a per-pixel offset and hold row-coherent banding below a measured limit in the editor viewport test.
- [x] Measure whole-frame GPU time of each tier against the default dome at 1080p on Vulkan and document it.
- [x] Light the march with multiple-scattering octaves, a view-dependent powder term and sky light that falls off toward the base, and hold the measured shading depth in the editor viewport test.
- [ ] Temporal reconstruction of the per-pixel offsets, per-sample shape detail beyond the density brick, and light shafts.
