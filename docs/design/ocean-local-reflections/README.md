# Local reflections on Metal

![Frames 5 and 19, baseline left and camera-relative offsets right](metal.png)

Matched 1920 × 1080 Metal frames on Apple M3 Pro, downscaled for comparison.
The left column uses 27921e04 and the right a8896fe1. The bright object still
has a coherent mirrored silhouette. This first step changes orientation and
edge handling. It retains the existing roughness, Fresnel and 17 reflection
reads and adds arithmetic only. GPU timestamp columns were empty.

## Reproduce the inspection scene

In disposable copies of each revision, apply the same [fixture](fixture.patch)
from the repository root with `git apply /path/to/fixture.patch`. It reuses
five plant proxy slots for contrasting boulders, moves the eye laterally at
2.4 m above mean water and slows the morning light to 2.9–6.1 degrees solar
elevation. This patch is for captures only. Build cy_sample_world and run
from the root with the committed frame.cypost and separate output directories.

```sh
cy_sample_world --water-shore-fixture --water-detail --seconds 2 --fps 30 \
  --seed 20260913 --width 1920 --height 1080 --frames DIR --budget DIR.csv
```

The 60-frame pair returned digest `0x2D86750AE93CB986` and zero RHI errors.
The stock shoreline fixture without water detail matched byte for byte at
frame 4 of a one-second 16 fps take. Use the same seed and dimensions.

## Separate dive integration

Neither #194 nor this branch contains dive. The initial port on 00d7f2e7
changed 2,326 pixels in fully submerged frame 11. At positive depth the
reflection target holds an unmirrored view. The separate integration kept
the original coordinates for that case, including troughs below eye level.
With the same seed and resolution, --water-shore-fixture --water-detail
--water-dive --regions 8 --seconds 2 --fps 16, frames 10–31 matched exactly.
Only frames 0–9 differed. Both takes returned `0x0A45FEFCA94A5310` and
zero RHI errors. Carry that guard forward when combining these branches.
