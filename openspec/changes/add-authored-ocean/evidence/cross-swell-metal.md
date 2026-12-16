# Render-only cross swell, Metal A/B

Baseline: `27cae4d4d5313764c71350cb67031f69c3648cb8`. Same low camera,
world, clock, seed, and settings within each pair. Each take rendered 16
frames at 1280 × 720. The sample invocation was `--water-camera --seconds 2
--fps 8 --width 1280 --height 720 --no-frame-files --still FRAME.png
--still-frame N --budget BUDGET.csv --frames DIR`. Daylight uses still frame 3
and `--water-detail`; storm uses still frame 5 and the sample ocean config set
to a fixed wind of 18.5 m/s, 20° heading and a visual amount of 0.9. The
legacy run uses daylight settings without `--water-detail`.

| Shot | Authoritative digest before and after | Changed still pixels | Median CPU ocean patch time before → after |
| --- | --- | ---: | ---: |
| Daylight, detail | `0xE268A3639B525DB7` | 361,839 | 0.796 → 0.824 ms |
| Storm, detail | `0x74A6BA42F769F6E6` | 399,675 | 0.818 → 0.818 ms |
| Daylight, legacy | `0xE268A3639B525DB7` | 0 | 0.579 → 0.627 ms |

All runs reported zero validation errors. The short CPU times are indicative
only; hardware timestamps for the water pass were unavailable in these
captures. The added mesh detail changes height and slope, not topology,
authoritative water state, or the breaking input. Tested the height bound,
unmodified outer rings and breaking input, and stitched edge positions in
`unit.water`. Not validated here: native editor preview, long camera paths
across ring recentering, or Vulkan/device performance.
