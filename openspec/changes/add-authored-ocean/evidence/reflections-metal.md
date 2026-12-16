# Opt-in reflection and short waves: Metal A/B

Baseline: `e62dbba322d03bbc5c3e607b1c239ceedbdd179f`. Each pair used the same
world file, camera, 1280 × 720 resolution, 16 frames, and capture index 5.
Run from the checkout with `cy_sample_world --frames DIR --no-frame-files
--still FRAME.png --width 1280 --height 720 --seconds 2 --fps 8 --still-frame 5`
and `--water-detail` where noted. The low shots add `--water-camera`. The
storm low shot also loads the existing sample ocean world with its wind set
to 18.5 m/s and weather-driven wind disabled; the visual amount is 0.65.

| Shot | Authoritative digest, before and after | Still pixels changed | Whole-frame mean before → after |
| --- | --- | ---: | ---: |
| Low, detail | `0xE268A3639B525DB7` | 427,574 | 11.97 → 11.52 ms |
| Storm low, detail | `0x74A6BA42F769F6E6` | 433,691 | 11.67 → 12.03 ms |
| Fjord, detail | `0x86F7B3ED80B1D659` | 113,940 | 11.98 → 12.04 ms |
| Fjord, legacy | `0x86F7B3ED80B1D659` | 0 | 11.99 → 11.17 ms |

All takes reported zero RHI validation errors. The short whole-frame times
are not per-pass GPU measurements or evidence of a speedup. The filter
softens the reflection and varies the near surface shading, but the visible
bands in the main displaced waves remain. This run does not certify a Vulkan
device, editor preview, long-camera motion stability, or mobile performance.

Also checked: embedded shader regeneration, SPIR-V validation with Vulkan
1.2, the host header with a 100,000-step constexpr limit, the host syntax of
the render test, the phase-rebase assertions against the actual C++ uploader,
and `unit.water`.
