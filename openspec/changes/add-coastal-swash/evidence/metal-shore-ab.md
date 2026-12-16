# Matched coastal swash check

Apple M3 Pro / Metal. Same executable, camera, seed, shallow terrain fixture,
frame 15 and 1280 × 720 capture. Compare the normal detailed shader with the
same take plus `--water-coastal-swash`:

```sh
cy_sample_world --water-detail --water-shore-fixture --width 1280 --height 720 \
  --seconds 2 --fps 30 --still-frame 15 --no-frame-files --frames DIR --still FILE.png
```

Both takes report zero RHI validation errors and authoritative digest
`0xB24D3C6959D477E7`. The stand-alone sample regression exercises a synthetic
slope, shoreline crest vs trough, dry/no-bed/deep cases, and continuous height.
Shader artifacts regenerated; Vulkan runtime and representative frame cost
are not demonstrated. The composite shows both whole frames at half size.
