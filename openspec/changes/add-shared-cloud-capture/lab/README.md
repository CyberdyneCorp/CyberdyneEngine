# Historical cloud experiments

These are measurements and recipes, separate from the implementation. There is no lab
switch in the game or editor. Keep the original draw order, the 48/64/112 step profiles
and the existing dome geometry. These measurements predate the combined build.

## Metal traces

The three CSVs preserve the numeric frame data from Instruments on Apple M3 Pro.
Each process ran a verification draw and 48 frames. Discard the draw and frames 0–7.
For each command buffer, union the active Vertex, Fragment and Compute time intervals
in the metal-gpu-intervals export. Intervals can overlap. Never add encoder times to
the union. The opaque encoder includes geometry and water. A blank field means that the
export did not identify the encoder by name. It does not mean zero time. No timestamps
from the device counters or host wall clock are substituted. The round labels identify
the order trials within each file. Do not pool different scenes or files.

Reproduction requires a disposable build with one controlled change per condition.
Use 1920×1080, seed 20260913, eight regions per edge, two seconds at 24 fps, GPU
clouds, the authored showcase banks, performance quality, committed grade and a fixed
lighting exposure divisor of 1780. Reverse the order on the second run. Capture frame
24 separately without tracing. Check the take digest and RHI errors. The sample banner
alone does not establish a build configuration.

| Data | Experiment | Active GPU median / nearest-rank p95 in ms |
| --- | --- | --- |
| [Step trials](steps-metal.csv) | 48 then 44 view steps, changing only the requested step count | 4.638 / 6.175 vs 4.340 / 5.819 |
| Same data, second order | 44 then 48 | 4.335 / 5.985 vs 4.640 / 6.029 |
| [Cumulus](cumulus-metal.csv) | Normal then dome last | 4.665 / 6.650 vs 4.730 / 6.676 |
| Same data, second order | Dome last then normal | 4.689 / 6.968 vs 4.668 / 7.105 |
| [Terrain orbit](orbit-metal.csv) | Normal vs dome last, both orders pooled separately | 5.31777 / 7.02654 vs 5.31708 / 7.11396 |

The first two files used digest `0x3B897237326C279C`. The single extra no-march
control kept the density dispatch but supplied an empty header to the reader. It has
no matched reverse run. For the ordering trials, move only the main sky draw after
opaque geometry and retain the reflected view order. For the orbit test, replace the
showcase camera with the existing terrain orbit while retaining its weather and clock.
Orbit digest was `0x72B79B1069088605`. Logs reported zero RHI validation errors.
The order trials matched at frame 24 in each scene. The 44-step image differed. No
motion equivalence was established for 44 steps. Neither experiment was promoted.

Frame 24 SHA-256:

| Take | SHA-256 |
| --- | --- |
| Cumulus 48, both orders | `2b98bca90446db85a5cb2fa30216f95c8329026675e66b0dcd96b01078eab47a` |
| Cumulus 44 | `7b44b7a7cf0c41934dfd19571253bb4c7b3895b9cef6bd5656ebcf8bec405e6f` |
| Orbit, both orders | `fc116d1bec583f64ee9d56ce639a159c6e7bc13f84958f77eba113fc877d4862` |

## Dome geometry and local filtering

Use four regions per edge and the same seed and frame rate as above, the normal
showcase exposure, cinematic quality and clear cover. The rejected geometry test kept
56 intervals. For ring fraction t set d = 0.70 − t, span = 1.571 above the pivot and
0.314 below, side = 0.70 above and 0.30 below, u = d / side. Elevation in radians was
0.20d + u abs(u) (span − 0.20 side). This concentrated the ground transition.

Measure mean green over columns 928–991 in rows 740–946 of the 1080p image. Per frame
take the largest adjacent-row difference and the largest change in slope between two
six-pixel intervals. For motion take the largest fixed-row change from the previous
frame. Each cell gives median / maximum over the take in 8-bit green levels.

| Variant | Row difference | Slope change | Frame delta |
| --- | ---: | ---: | ---: |
| Original | 2.000 / 2.266 | 1.721 / 1.888 | 0.672 / 1.000 |
| Redistributed rings, rejected | 4.672 / 4.969 | 2.695 / 2.823 | 0.844 / 1.625 |
| Local filter experiment | 1.133 / 1.188 | 0.720 / 0.779 | 0.406 / 0.953 |

The shipped option retains the original geometry. Near sea level the filter centre is
stabilized below one sixteenth of the angular window. For a one-to-two-metre ascent,
peak linear green change was 4.814 without filtering, 10.239 before stabilization and
3.612 after it. The CPU sweep rebuilt the medium sky table every metre at three
sun elevations (Y = 0.638, 0.060, −0.040). No peak across the 21 windows increased,
although 7 of 252 single steps worsened by up to 0.0278 linear units. At 234.142 m
the isolated final CPU filter took 7.709–8.125 µs median and 9.333–9.958 µs p95
across three warm-buffer runs of 1,000 calls after 100 warmups on 6,384 vertices
(arm64 Development -O2). This excludes copies, table generation, rendering and uploads.

## Distant cloud bands (resolved by per-pixel offsets)

The stripes this section measured came from samples that every ray placed at the same point
within its step. The marcher now takes a per-pixel offset (`cyCloudRayOffset`, interleaved
gradient noise). On Vulkan (RTX 5060) the row-coherent fraction of the finest vertical detail in
the 1080p showcase frame 24 fell from 0.86 to 0.48, and `smoke.editor_volumetric_clouds` holds a
broken-cumulus viewport below 0.6 (0.72 before, 0.46 after). The record below is the original
analysis.

The CPU probe used the #183 shader at 29c71bc2. Use the same four-region 1080p
showcase at day fraction 0.32 plus simulated time, frame 24, eye (128, 234.142, 133)
and target offset (−390, 385, −920). Compile the Slang producer and marcher to C++.
Keep the packed weather, four light taps, unit solar radiance, 0.18 ambient and black
background. Compare 112, 448 and 896 integration steps, preserving the 72/40 split
ratio on mixed rays. The higher counts are offline convergence controls only.

Sample columns 245, 280, 320, 360, 400, 440, 480, 520, 560 and 600 at rows 750–890.
For the 612 opaque core samples (opacity above 0.97 for nine adjacent rows), subtract
the mean of the values four pixels above and below each sample. RMS of this signal
fell from 0.03639 to 0.01550 with finer integration. Its 112-step correlation with
the lateral Metal image's green signal was 0.976. One of 1,410 rays changed sides
of the 0.5 opacity threshold between 112 and 448 steps.

At 448 steps replace brick lookups, including light rays, with the producer's direct
reconstruction at world coordinates. This changed 376 classifications. Keeping
only the 64-level vertical interpolation changed 11 relative to direct reconstruction.
Horizontal spacing increases from 211 to 1,800 m past 15 km on either axis.
Redistributing 112 samples by near-path fraction reduced distant lighting error but
increased near error from 0.00556 to 0.00931. Warping only the far segment with
u = t(0.55 + 0.45t) worsened distant opacity error from 0.00576 to 0.00602.
Neither variant is active. One frame does not establish temporal stability.
