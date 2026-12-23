# Volumetric clouds

CyberSky's clouds as a renderer draws them: one GPU compute pass rebuilds a camera-local density
volume from the same `CloudField` that casts the ground shadows, and a per-pixel march integrates
that volume behind the scene. The world sample and the editor viewport are its two clients; a game
links the same pass and shader. This guide is the route through the pieces. The contract is
[`atmosphere-sky-and-clouds`](../../openspec/specs/atmosphere-sky-and-clouds/spec.md) and the
[`add-shared-cloud-capture`](../../openspec/changes/add-shared-cloud-capture/proposal.md) change.

![The world sample's cumulus showcase at 1920x1080 on Vulkan](../design/images/clouds-showcase-vulkan.png)

## 1. How a frame draws clouds

1. **Weather and layers** stay on the CPU: `CloudWeatherMap` (coverage, type and moisture per
   cell), up to eight `CloudLayer`s and their wind, in `cy::rendering-sky`. `cloud_cover_recipe()`
   gives clear, few, broken and overcast starting points.
2. **`CloudDensityPass::prepare()`** uploads only the map and the layer words, never voxels.
3. **The compute pass** (`src/rendering/sky_gpu/shaders/cloud_density.slang`) reconstructs the
   density at every lattice point with the CPU's own hash, noise and profiles. The lattice is a
   two-rate grid: fine cells out to `near_radius`, coarser cells to `far_radius`, anchored to world
   cells so it does not swim as the camera moves.
4. **The march** (`src/rendering/shaders/cy/volumetric_cloud.slang`) runs per sky fragment over a
   curved altitude shell: short and long light taps measure the optical depth toward the sun,
   three multiple-scattering octaves of a two-lobe phase turn it into sunlight, a powder term
   darkens thin edges seen away from the sun, sky light falls off toward the layer's base, and
   aerial blending fades distant cloud into the clear sky behind.

The simulation never reads the rendered clouds: changing quality, cover style or the horizon
filter leaves the authoritative take digest unchanged, and the smoke tests check that.

### Lighting

Each sample's sunlight is the sum of three scattering octaves: octave *n* carries 0.5^n of the
energy, sees 0.5^n of the optical depth toward the sun and uses the two-lobe phase with its
eccentricity scaled by 0.5^n (Wrenninge et al. 2013, as in Hillaire 2016). Light that has
scattered inside the cloud therefore still reaches deep cores, and is less forward-peaked than
the first bounce. A Beer-powder term (Schneider 2015) darkens thin samples by up to half when the
view looks away from the sun, which brings out the creases between billows. Sky light is a ramp
over the layer's height: the base sees less of the dome than the crown, and a deep column toward
the sun shades it further. The constants are named at the top of `volumetric_cloud.slang`.

![The showcase's left cumulus before and after the lighting change, same frame and camera](../design/images/clouds-lighting-before-after-vulkan.png)

`smoke.editor_volumetric_clouds` measures how deep the shading reads: the 10th-percentile
luminance of the cloud's pixels over their 90th, in a broken sky lit from behind the camera. It
was 0.67 under the former single-scattering fit and is 0.58 now; the test requires less than 0.63.

## 2. Use it in a game

Follow [the integration steps](../../src/rendering/sky_gpu/README.md). In short: own one pass per
view and in-flight slot, `prepare()` after that slot's GPU work, `declare()` before the sky
consumers, bind `volume()` as a storage buffer and call the marcher from your sky shader:

```slang
import cy.volumetric_cloud;

struct MyBrick : ICyCloudBrickSource { uint word(uint i) { return gVolume[i]; } };

float4 skyFragment(float4 clip : SV_Position, ...) : SV_Target
{
    MyBrick brick;
    let rgb = cyMarchCloudBrickWithBudget(brick, ray, clearSky, toSun, sunRadiance, ambient,
                                          profile.max_view_steps, eyeXZ,
                                          cyCloudRayOffset(clip.xy), shadowStyle);
    ...
}
```

`cyCloudRayOffset()` places each pixel's samples within their step with interleaved gradient
noise. Pass it from the fragment's pixel coordinates; a constant offset brings back the wood-grain
bands described in section 6.

## 3. Author it

- **World sample**: `--gpu-clouds` with `--cloud-quality`, `--cloud-cover`, `--cloud-coverage`,
  `--cloud-ground-shadow`, `--cloud-self-shadow`, `--cloud-showcase` and `--filter-horizon`. See
  [the sample's README](../../samples/10-world/README.md#shared-field-cloud-capture-experimental).
- **Editor**: *Create → Volumetric Clouds* creates or selects the world's single `CloudVolume`;
  the Inspector edits cover, coverage override, quality and self-shadow, and the settings save with
  the world. See [the editor README](../../editor/README.md).

![Sunrise with broken cover in the world sample and broken cumulus in the editor viewport, both on Vulkan](../design/images/clouds-low-sun-and-editor-vulkan.png)

## 4. Quality tiers and what they cost

`cloud_render_profile(tier)` sets the lattice and the view-step budget together.

| Tier | Lattice | View steps | Light taps |
| --- | ---: | ---: | ---: |
| Performance | 97 × 40 × 97 | 48 | 2 |
| Balanced | 129 × 56 × 129 | 64 | 2 |
| Cinematic | 193 × 64 × 193 | 112 | 4 |

Measured on an NVIDIA GeForce RTX 5060 with Vulkan at 1920x1080, seed 20260913, eight regions,
48 frames with the first eight discarded, two runs each, whole-frame GPU time from timestamps:

| Take | Default dome | Performance | Balanced | Cinematic |
| --- | ---: | ---: | ---: | ---: |
| Day cycle, frame GPU median / p95 | 1.41 / 1.62 ms | 3.42 / 3.85 ms | 4.22 / 4.68 ms | 5.97 / 7.16 ms |
| Cumulus showcase, frame GPU median / p95 | — | 2.53 / 2.81 ms | 3.41 / 3.80 ms | 5.69 / 6.13 ms |
| Density compute alone, median (day / showcase) | — | 0.04 / 0.05 ms | 0.08 / 0.11 ms | 0.18 / 0.27 ms |

The volumetric path therefore adds about 2.0, 2.8 and 4.6 ms of GPU time over the default dome in
the day take (the dome's own cloud compute is no longer dispatched, so the true difference is
slightly larger). The march, not the density pass, is the cost: it runs once for the sky and again
for the sky in the water reflection. Apple M3 Pro figures from the earlier Metal traces are in
[the lab notes](../../openspec/changes/add-shared-cloud-capture/lab/README.md); they are not
comparable with these.

Reproduce one cell:

```sh
build/dev/samples/10-world/cy_sample_world --frames /tmp/cy-clouds --no-frame-files --regions 8 \
    --seconds 2 --fps 24 --width 1920 --height 1080 --seed 20260913 --gpu-clouds \
    --cloud-quality balanced --budget /tmp/cy-clouds/balanced.csv
```

`gpu_milliseconds` and `cloud_density_gpu_milliseconds` are the columns used above.

## 5. Tests

| Test | What it holds |
| --- | --- |
| `render.cloud_density_pass` | A client without the sample: GPU density against the CPU field, including a five-cell map seen from negative coordinates, and a clear field publishing an empty volume |
| `smoke.editor_volumetric_clouds` | The editor viewport draws clear, overcast and the reopened fixture differently behind the foreground; a broken-cumulus sky keeps the row-coherent fraction of its finest vertical detail below 0.6, and its shading depth (10th over 90th percentile cloud luminance) below 0.63 |
| `smoke.world_reference_clouds` | Default dome, CPU reference and GPU march on one take with one digest; the quality tiers, the showcase, clear and overcast, and the horizon filter |
| `cargo test -p cy-editor-interface --test cloud_volume` | Creating, editing, saving and reopening the `CloudVolume` through the generated Inspector |

All device tests need a graphics device and report one that is missing rather than passing.

## 6. Pitfalls

- **Wood-grain bands.** If every ray shares one sample offset, a row of rays at one elevation
  crosses the density lattice in lockstep and prints bands inside distant clouds. Pass
  `cyCloudRayOffset(pixel)`; it is fixed per pixel and never seeded by frame, so a still camera
  renders a still image.
- **Signed remainders on Vulkan.** NVIDIA's driver evaluated the density kernel's correct `OpSRem`
  as an unsigned remainder for negative weather cells, so any map whose edge is not a power of two
  tiled differently from the CPU field. The kernel now biases cells to non-negative values first.
  Avoid `%` on values that can be negative in shaders that must agree with the CPU.
- **The horizon filter** smooths the atmosphere dome's ring interpolation near the limb. It does
  not touch the clouds and it is a sample option, not part of the pass.

## 7. What is not built yet, measured against Unreal Engine 5

UE5's Volumetric Cloud component is the visual reference. These are the differences that remain
visible today:

- **Shape detail.** UE5 evaluates tiling 3D noise at every sample; here the shape comes from a
  brick whose far cells span up to 1.8 km and from low-frequency base noise, so distant clouds read
  as extruded footprints with flat bases and tops, and trilinear interpolation can leave soft
  vertical creases (one shows in the editor capture above). A view-only fringe erosion adds detail
  to the thin edges within 22 km.
- **Temporal reconstruction.** There is no temporal accumulation: the per-pixel offsets trade the
  bands for a fixed fine dither instead of converging it away.
- **Light shafts and a lighting reference.** Sunlight uses three multiple-scattering octaves
  (energy, optical depth and phase eccentricity each halved per octave, after Wrenninge and
  Hillaire) and a powder term, but the light taps reach only about 1.3 km toward the sun, the sky
  light is a height ramp rather than an integrated ambient, and nothing has been compared with a
  UE5 frame at a matched camera. There are no crepuscular rays.
- **Output quantisation.** The world sample's frame resolve writes 8-bit colour without dither, so
  smooth dark-blue sky gradients show quantisation rings that the cloud pass does not cause.
- **Editor preview.** The viewport shades the clouds over a preview gradient and does not project
  cloud shadows onto editor terrain.
- **Platforms.** Rendering is exercised on Vulkan (NVIDIA) and Metal (Apple M3 Pro). D3D12, mobile
  and other vendors are not; the pass reports itself unsupported there.
