# Ocean integration

The engine reads one enabled Ocean actor through `cy::water::read_ocean_authoring`. The [world sample](../../samples/10-world/README.md#authored-ocean) consumes that actor and generates its own terrain. A missing or disabled actor keeps its procedural sea. Custom play hosts must connect the water pass and supply their own scene inputs.

In the editor use **Hierarchy → Create → Ocean**, change wind or clarity in the Inspector, save the world and reopen it. The [native viewport](../../samples/05b-editor-window/README.md#previewing-an-authored-ocean) previews the enabled surface with instantaneous breaking. Disabling it removes the preview. Older component schemas retain their existing fields. The scripted actors, shore, spray, dive, weather and persistent foam demonstrations belong to the world sample.

## Source map

These captures document the individual revisions. They do not measure the combined build. The [experimental archive](ocean-experiments/README.md) retains the profiling setup and rejected alternatives outside the runtime.

| Source | Head | Change | Original Metal evidence |
|---|---|---|---|
| [#185](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/185) | [`c5ca69753`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/c5ca697537b5ffcb2b0eb08cb05589745dcbbb9f) | Ocean actor, displacement, lighting, foam and shallow optics | [View](../../openspec/changes/add-authored-ocean/evidence/ocean-before-after-metal.png) |
| [#192](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/192) | [`4da10a017`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/4da10a0170ad06d83d66d7aefc68c59aa8d327c7) | Authored absorption, scattering, clarity, caustics and roughness | [View](../../openspec/changes/add-authored-ocean/evidence/material-turbid-metal.jpg) |
| [#193](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/193) | [`f2c4a696f`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/f2c4a696f5bdff90a238725c23eff41d4aadc0a8) | Depth-driven swash | [View](../../openspec/changes/add-coastal-swash/evidence/metal-shore-ab.png) |
| [#194](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/194) | [`27921e040`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/27921e0400113361853810ed84d55f79011c9ca2) | Directional sky probe | [View](../../openspec/changes/add-ocean-reflection-probe/evidence/ocean-sky-probe-metal.png) |
| [#195](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/195) | [`6bd93957a`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/6bd93957a2c6c3b6b403a2671f302d1a1b44262e) | World-space contact history | [View](../../openspec/changes/add-ocean-contact-foam/evidence/metal.md) |
| [#196](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/196) | [`e77ec1ec1`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/e77ec1ec19921d1b36669b3a64f48c120286f4ca) | Submerged interface and crossing | [View](../../openspec/changes/add-underwater-view/evidence/metal-shoreline-dive.png) |
| [#197](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/197) | [`2c89f59af`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/2c89f59af84a1c2077e28893a366e516d2984e42) | Bounded crest droplets | [View](../../openspec/changes/add-coastal-spray/evidence/metal-spray-ab.png) |
| [#198](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/198) | [`62e003345`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/62e003345328f8c98bcea7eaf5ac8b0e371e19db) | Metal trace analysis and optional encoder labels | [View](../../openspec/changes/add-authored-ocean/evidence/metal-profile/after.png) |
| [#199](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/199) | [`5b4a21c39`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/5b4a21c393ad31596095b548b308e18191877a44) | Visible scripted contacts | [View](../../openspec/changes/add-ocean-actor-contact/evidence/metal.md) |
| [#200](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/200) | [`00d7f2e73`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/00d7f2e73530323aab9541a932324cfa316efc7e) | Separate dive pipeline | [View](../../openspec/changes/add-underwater-view/evidence/metal-dive-pipeline.md) |
| [#201](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/201) | [`e36722e92`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/e36722e92ceee2a7d6dcb2c805206718222ddca4) | Detailed horizon and reflected sky depth | [View](../../openspec/changes/extend-ocean-horizon/evidence/metal.md) |
| [#202](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/202) | [`2ce95e424`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/2ce95e424d77c1b25e8cd2457c9e2537f81d1108) | Native editor preview and reopen | [View](../../openspec/changes/preview-authored-ocean/evidence/README.md) |
| [#203](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/203) | [`c02aff733`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/c02aff733bcb107dab6b0e96eb03665c45c609a7) | Breaker variation | [View](images/ocean-breaker-variation-metal-ab.png) |
| [#204](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/204) | [`23c381186`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/23c381186e4bf635feba32dd342c1da1b814574e) | Moderate local reflections | [View](images/ocean-reflections-moderate-metal-ab.png) |
| [#205](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/205) | [`f3983798e`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/f3983798e678d9371f106adc078b2b12809638ce) | Wet sand history | [View](images/ocean-wet-sand-metal-ab.png) |
| [#207](https://github.com/CyberdyneCorp/CyberdyneEngine/pull/207) | [`f9a98ef44`](https://github.com/CyberdyneCorp/CyberdyneEngine/commit/f9a98ef44f2599d1f3656e32a9d2ae3a13a95a27) | Stitched edge and coverage | [View](images/ocean-shore-contour-metal-ab.png) |

## Checking the combined build

From the repository root after building the world sample and editor tests, set `B` to the build directory. Run sequentially on a Metal device. Confirm zero validation errors and verify both editor files exist before comparing them.

```sh
mkdir -p "$B/ocean/frames"
"$B/samples/10-world/cy_sample_world" --water-detail --water-shore-fixture \
  --water-coastal-swash --water-coastal-spray --water-breaker-variation \
  --water-shore-daylight --width 1920 --height 1080 --seconds 4 --fps 30 \
  --seed 0x100D5EEDC0DE --water-wet-sand --frames "$B/ocean/frames" \
  --still-frame 80 --still "$B/ocean/shore.png" --no-frame-files
CY_EDITOR_OCEAN_CAPTURE="$B/ocean/editor" "$B/cy_test_smoke_editor_ocean"
cmp "$B/ocean/editor-edited.png" "$B/ocean/editor-reopened.png"
python3 samples/10-world/water_dive_test.py --sample "$B/samples/10-world/cy_sample_world"
```

Repeat the shore capture with `--ocean-world samples/10-world/ocean.cyworld --ocean-contact-actors` to exercise authored water and visible actors. Drop `--no-frame-files` to inspect frames 53 and 78–82. For an ordinary-water control omit the fixture and detail flags. The combined terrain buffer starts with three float4 values for cloud placement and the dive medium. Sand follows these values. Wetting uses light.w and dive mode uses ambient.w. Both use the same authored optical coefficients as the surface.
