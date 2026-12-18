# Ocean experiments

The [source map](../ocean-integration.md) pins the bases. These files are outside the build. Use a fresh disposable clone per experiment. Apply patches with `git apply` from the checkout root, using an absolute path to this directory. Never apply the shelf variants to the combined layout.

## Instruments

For the consolidated build apply only [metal-encoder-labels.patch](metal-encoder-labels.patch) to both sides before compiling and follow the [Metal trace instructions](../../../samples/10-world/README.md#measuring-the-two-water-pictures-with-instruments-metal). The Python report measures the two scene copies. Stage submission is CPU time. The original in-app water timestamps bracket those copies and exclude the later surface draw. Unsupported timestamp columns stay empty.

For the historical held-view experiment check out `62e003345328f8c98bcea7eaf5ac8b0e371e19db` (#198 already has labels). Apply [held-view.patch](held-view.patch), rebuild the sample, then run `python3 samples/10-world/metal_water_ab.py "$WORLD"` with the absolute path to that executable. The patch includes the runner, tests, spec and pair reports. Its evidence table references three original stills omitted from the patch to avoid duplicating full-resolution captures.

On M3 Pro, 1080p, 60 held shots per order, pictures plus main GPU union median/p95 in ms fell from 2.9625/3.6730 to 2.2655/2.6458 and 2.9386/4.1628 to 2.2668/3.6895. Held reuse was byte-identical. Splitting the surface into its own encoder added 0.1861 and 0.1825 ms to the main median and changed six pixels by up to 3 levels. The hold fixes camera and waves. Moving frames still render the reflection.

## Shore experiments

Start at `f9a98ef44f2599d1f3656e32a9d2ae3a13a95a27` (#207). Each row lists the complete patch sequence in order.

| Experiment | Patches |
|---|---|
| Geometry only | stitch.patch |
| Coverage only | coverage.patch |
| Local reconstruction | local.patch |
| Shared camera and lighting controls | ref.patch |
| Restricted reconstruction | ref.patch, safe.patch |
| Thin film and world-anchored foam | ref.patch, front.patch |
| Precomputed grain | ref.patch, front.patch, grain.patch |
| Direct field upload | ref.patch, front.patch, direct.patch |

These experiments predate the shore surf: their executables take the retired
`--water-coastal-swash` and `--water-breaker-variation` flags, which the current sample refuses.
Regenerate with `python3 tools/shaders/embedded_headers.py regenerate --group sample_world --group sample_water --slangc "$SLANGC"` using Slang 2026.9.2. Build `cy_sample_world` with the same configuration for all variants. Keep a separate executable per row. Run from the repository root with a new output directory per take.

```sh
mkdir -p "$OUT"
COAST_VIEW=low COAST_COOL=0 "$WORLD" --water-detail --water-shore-fixture \
  --water-coastal-swash --water-coastal-spray --water-breaker-variation \
  --water-shore-daylight --width 1920 --height 1080 --seconds 4 --fps 30 \
  --seed 0x100D5EEDC0DE --water-wet-sand --frames "$OUT" \
  --still-frame 80 --still "$OUT/80.png"
```

For rows starting with ref.patch, repeat with `COAST_VIEW=cross`, then cross with `COAST_COOL=1`. Inspect 53 and 78–82. For SAFE place the trusted reference executable at `./ref` in the working directory. Set `COAST_VIEW=high COAST_LOCAL=1 COAST_COOL=0` and replace `--water-coastal-spray` in place with `--no-cloud-shadows`. The audited argument order matters. Other takes delegate to the reference. Seven controls (decal, shadow, overlap, spray, underwater, grazing, off) returned identical PNGs. The restricted high view changed 10,358 pixels by at most one level.

Stitching alone left the triangular tip at 80. Local reconstruction reduced the two render-union medians from 3.687/4.049 to 3.460/3.456 ms with a mean temporal residual of 0.001127 RGB levels at the low angle. It remained 0.093/0.052 ms above #205 and could not safely replace arbitrary background geometry.

[Film comparison](front-metal.png) rounded the tip. At 1080p the 120-frame low, oblique and cool comparisons retained the simulation digest and reported zero validation errors. Direct matched Front byte for byte at frame 80. Grain changed 769 low-angle and 1,167 oblique pixels by at most one level.

| M3 Pro render union, median/p95 ms | First order | Reverse order |
|---|---|---|
| Low reference → Front | 3.6206/4.2372 → 3.6711/5.3627 | 3.7549/5.9208 → 3.7428/5.3592 |
| Oblique reference → Front | 4.3013/6.2754 → 4.2722/6.2742 | 4.1315/5.9190 → 4.3227/6.3015 |
| Low Front repeat | 3.681/5.391 | 3.624/4.198 |
| Low Grain | 3.632/5.365 | 3.653/4.300 |
| Low Direct | 3.686/5.370 | 3.638/5.235 |

Record serial Metal System Traces with `--no-frame-files`, executable name `cy_sample_world`, and export the metal-gpu-intervals table to one subfolder per trace as gpu.xml. From their parent run `python3 /path/to/review.py.txt`. The historical reader assumes the original Instruments schema and encoder indices. It merges active Vertex/Fragment intervals across four render encoders for 100 groups after dropping 22. These traces lack a per-material marker. The results establish neither a consistent p95 improvement nor the cost of shallow shading in isolation.

## Original contour baseline

For #205 → #207 the low moving take measured 3.323/5.116 → 3.687/5.351 ms and 3.375/4.997 → 3.590/5.078 ms in reversed order under the same four-encoder metric. The 120 legacy PNGs were byte-identical and the reported digest was `0x73CA69AA2D710384`. This comparison predates the consolidation.
