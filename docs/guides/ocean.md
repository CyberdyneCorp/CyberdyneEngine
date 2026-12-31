# The ocean

CyberWater's ocean from authoring to the frame: the Ocean actor a designer places in the editor,
how a game reads it, the detailed surface and its shore, the native editor preview, how it is
tested and measured, and what is not built yet.

## 1. What there is

- **An authored Ocean.** One global Ocean actor per world (`.cyworld`), created from the editor's
  Hierarchy. Its fields are the wave parameters (`OceanParams`: sea level, wind speed and
  direction, fetch, depth, choppiness, and a swell's height, period and direction), five visual
  material fields (absorption, scattering, clarity, roughness bias,
  caustic strength) and a visual ripple amount. Older files without the material fields keep the
  previous look. `cy::water::read_ocean_authoring` (`src/water/include/cy/water/ocean_authoring.h`)
  turns the document into an `OceanAuthoring`; the visual fields never enter `OceanParams`, so
  buoyancy and the authoritative water query do not change when an artist changes the look.
- **The waves.** A Phillips/JONSWAP-shaped wind sea over four cascades of Gerstner trains with
  cosine directional spreading and horizontal choppiness, plus an optional swell band. The
  surface carries the variance the spectrum reports, so the significant height on screen is the
  reported one. Per pixel, a seeded 48-train detail spectrum from 10 cm to twice the peak
  wavelength adds the short waves the mesh cannot draw (section 3).
- **The surface.** A camera-following ring mesh displaced by the spectral wave model on the jobs
  system, with an outer rim that reaches the horizon. The water pass draws it after opaque
  geometry and the sky, in HDR, before transparency and tone mapping.
- **Shading.** Two water pictures are drawn first: a refraction picture (the scene under the
  surface, with the bed's depth) and a mirrored reflection picture, with a directional sky probe
  where the mirrored read leaves the picture. The surface shader combines Fresnel reflection,
  RGB absorption and scattering over the refracted column, a roughness-dependent sun highlight,
  footprint-filtered short-wave normals, bed caustics and aerial perspective.
- **Foam.** Crest foam from the instantaneous breaking measure (the Jacobian of the Gerstner
  map on the mesh and the detail spectrum's folding per pixel); with `--water-detail`, the
  persistent advected `water::FoamField` drawn as trails; contact foam stamped by boats, waders
  and impacts.
- **The shore** (detailed path, world sample). Waves that shoal, turn to the depth contours,
  break, run on as whitewater bores and run up the sand as a swash sheet; bounded spray; wet sand
  that darkens and dries over 2.4 s; a film that fades the water at the waterline; shore foam
  measured on a smoothed bed (section 4).
- **Underwater.** An opt-in dive fixture in the world sample (`--water-dive`).
- **The editor preview.** The native viewport draws the authored Ocean live (section 5).

## 2. Using it in a game

Read the authored Ocean once per world load and hand it to the water system:

```cpp
scene::serialization::World document(allocator);
// ... scene::serialization::read_world(text, path, document) ...
const auto authored = cy::water::read_ocean_authoring(document);
if (!authored) { /* duplicate or malformed actor: report authored.error().message */ }
if (*authored) {                                        // an enabled Ocean actor
    const cy::water::OceanParams& waves = (*authored)->params;     // simulation
    const cy::water::WaterOptics optics = (*authored)->material.optics();  // visual only
}
```

`samples/10-world/main.cpp` (`load_ocean_world`, `configure_water`) is the reference: run it with
`--ocean-world path/to/world.cyworld`. A custom game host must bind the water pass itself, the
way `samples/10-world/stage.cpp` does; there is no engine-level water stage yet.

## 3. The open sea

**Energy.** Each wave band is a handful of Gerstner trains. A train used to take the band's peak
amplitude, sqrt(2 sigma^2), so a band of n trains carried n times too little variance and the
sea stood at half its reported significant height: the calm look. Each train now carries its
share, sqrt(2 sigma^2 n) split over n, and `unit.water` checks that four times the root of the
trains' summed variance is within 20% of the reported height at 6, 10 and 16 m/s.

**Swell.** `swell_height_metres` (0 to 15), `swell_period_seconds` (1 to 30) and
`swell_direction_degrees` add one authoritative band a quarter either side of the swell's
deep-water wavelength, with ten degrees of spread and the sea's choppiness. Files without the
fields have no swell; the editor's new Ocean starts with a 0.8 m, 11 s swell.

**Detail.** `water::build_detail_trains` slices the spectrum from 10 cm to twice the peak into
48 geometric slices, one train each, carrying the slice's variance; positions are jittered by
the golden ratio and directions drawn from a cosine spreading about the wind, so no two trains
repeat together. `water.slang` sums their slopes per pixel, longest first, each evaluated where
the longer ones have carried the surface (an exaggerated orbital advection that breaks the
crossings into short-crested patches). A train the mesh already draws is skipped; one finer than
the pixel becomes slope variance that widens the sun's glitter and the reflection's blur, so
the far sea roughens instead of turning to a mirror or aliasing. Its folding feeds the whitecaps.

**Crest glow.** Thin crests between the eye and a low sun transmit the column's colour: a
wave-scale subsurface glow that scales with the crest's height over half the significant height.

| | |
|:---:|:---:|
| ![Open sea from a low camera, before and after](../design/images/ocean-waves-open-low-vulkan-ab.png) | ![Open sea from above the island, before and after](../design/images/ocean-waves-open-vulkan-ab.png) |
| Low camera, authored sea, frame 16: before left, after right | Above the island, frame 15 |

## 4. The shore

**Surf.** `cy::water::surf` (`src/water/include/cy/water/surf.h`) is the wave model at the beach:
linear dispersion, Green's-law shoaling Ks = sqrt(cg0/cg), depth-limited breaking where the
height reaches 0.78 of the depth, the Iribarren number of the beach slope for spilling,
plunging or surging, a travel-time phase that turns crests to the depth contours, a profile that
peaks and leans as the wave steepens and becomes a bore after the break, and Hunt's run-up for
the swash. The world sample (`samples/10-world/shore_surf.h`) lays it over the spectral sea on
every ocean vertex whose ring cell can draw it and whose bed is resolved: the surf fades in from
three breaking depths, the spectral sea keeps a fifth of itself as chop in the surf zone, sets of
seven waves swell and fall, and the swash is a thin lens that runs up to the run-up and drains.
Whitewater goes to the vertex colour, the wet-sand history and the spray. It is on by default
with detailed shaded water; `--no-water-surf` turns it off. The vertices are laid on the job
system; the stage build stays at its earlier cost.

![The shore fixture, frame 53: before left, after right](../design/images/ocean-surf-shore-vulkan-ab.png)

The waterline fades per pixel by default: the detailed water's alpha is the film coverage over
the first 20 cm of column, so its edge follows the smoothed bed rather than the place where the
mesh's triangles cut the terrain's.

![The default detailed shore, frame 80: the old hard edge left, the film right](../design/images/ocean-surf-default-vulkan-ab.png)

[A short clip of the shore take](../design/videos/ocean-surf-shore.mp4) shows the bores and the
swash running up and draining.

**Smoothed bed.**
The bed under the shore is the terrain's triangle mesh. A contour of constant water column is
where the shore foam's edge and the film's fade sit, and on a faceted bed it turns at every
triangle edge it crosses, which reads as angular foam. Within twice the foam band the detailed
shader measures the column on the bed averaged over the centre and six taps on a 1.4 m hexagon
of the refraction picture (`smoothedShoreColumn` in `samples/10-world/shaders/water.slang`; the
taps and the rejection test are shared with the CPU test in `shaders/swash_coverage.slang`). A tap
is averaged only when it continues the centre's bed: within one radius (1.4 m) of its height,
no steeper than 45°, and within four radii of it across. Walls standing over the water, a pier's
submerged face seen beside a deeper bed, and bed points across a silhouette are left out; an
earlier rule that only refused taps 1.5 m above the surface let a pier's face raise the bed of
the water beside it and drew upright bands of foam either side of the pier. Against a vertical
wall the band is measured horizontally, so foam does not hug a pier's submerged face as a tall
slab.

![Foam at a pier in the editor preview on Vulkan, the earlier tap rule left and the continuity rule right](../design/images/ocean-pier-foam-vulkan-ab.png)

The foam itself is broken into round holes at two scales (22 cm and 75 cm), domain-warped so the
lattice does not show, with each scale faded to its mean before its holes fall under about three
pixels (`foamLace`). It is evaluated only where foam can be: a breaking crest or the shore band.
The laced amount is a coverage and saturates (`lacedFoam`, shared with the CPU test): unclamped,
the denser filaments pushed a full sheet's blend past the foam colour into negative radiance,
which showed as black and coloured rims around the holes when the swash film was off.

![Shore frame 80 on Vulkan without the swash film, before and after the coverage saturates](../design/images/ocean-foam-rim-vulkan-ab.png)
Spray droplets are capped at 0.004 rad seen from the eye and lit from above.

![Shore at frame 80 on Vulkan, before left and after right](../design/images/ocean-shore-vulkan-ab.png)

The flags, the matched captures and their history are in
[`samples/10-world/README.md`](../../samples/10-world/README.md).

## 5. The editor preview

Create an Ocean in the Hierarchy or open `samples/05b-editor-window/runtime/tests/ocean.cyworld`.
The viewport (`runtime/ocean_preview.cpp`) builds the moving surface from the enabled actor;
changing clarity, scattering, sea level or wind updates it and resets temporal history, and
disabling or removing the Ocean skips the stage. In a world with a `Wind` object the sea has that
wind in place of its own, and a new one comes up over four seconds. An edit of the ocean's own wind is there at once. The preview uses authored wind, instantaneous
breaking and the same detailed shore material, including the smoothed bed. Game weather,
persistent foam, wet sand, cloud shadows and aerial volumes are sample-only. With `underwater_view` on, as a new Ocean has it, a
camera under the surface sees [the world from in the water](water.md#under-water).

![The editor preview on Vulkan: the Ocean disabled, enabled and edited, and reopened](../design/images/ocean-editor-vulkan.png)

## 6. Tests and measurements

| Suite | What it holds |
|---|---|
| `unit.water_*` (`src/water/tests`) | Spectrum energy, swell, detail spectrum, displacement, parallel ring build, ring cells, foam field, authoring reader, queries; the surf's dispersion, shoaling, breaking depth, breaker type, travel phase, profile and run-up |
| `unit.world_coastal_swash` | The surf on the mesh: crests grow as the water shoals and break at the breaker index, the swash runs up and drains, coarse cells and dry sand keep the spectral sea, crests turn by less than a third of a terrain crease; spray, wet sand, shore film and foam curves |
| `smoke.editor_ocean` | The editor preview on a device: enable, edit, disable, remove, reopen; `CY_EDITOR_OCEAN_CAPTURE=prefix` writes the frames |
| `cy_sample_world --budget` | Per-frame CPU and GPU columns; `water_gpu_milliseconds` covers the two water pictures only |

Cost on an RTX 5060 (Vulkan, 1920 × 1080, 120 held draws with `--hold 120`, device time with
water shading minus `--no-water-shading`, the earlier build and this one measured back to back in
one session; the GPU ran at lower clocks that day than when the earlier 1.35 ms was recorded, so
compare within a row):

| Shot | Before | `--water-quality high` (default) | `medium` | `low` |
|---|---|---|---|---|
| Shore fixture, frame 80 (water fills the frame) | 2.54 ms | 5.29 ms | 4.73 ms | 3.81 ms |
| Authored open sea, frame 15 | 1.96 ms | 2.50 ms | 2.27 ms | 2.09 ms |

`medium` and `low` evaluate every second and every fourth train of the detail spectrum, each
kept train carrying the slope variance of those it skips; `low` also draws the foam's lace at its
mean. The surf itself is laid on the CPU across the job system: the stage build's median went
from 3.32 ms before to 3.10 ms (2.12 ms with `--no-water-surf`). There is no budget gate on the
water yet.

## 7. What is not built yet

- No engine-level water stage: a game host binds the pass itself.
- The reflection filter is a fixed blur; there is no screen-space or traced reflection, so the
  mirrored picture shows gaps at its edges.
- The surf is a height field on the water mesh: a plunging lip leans forward but never curls
  over into a tube, there is no mist, the foam has no thickness or self-shadowing, and spray
  droplets are still flat facets.
- The surf reads the beach slope as one number per world (the fixture's shelf, or 0.06), not
  from the bed under each wave, and it does not refract around headlands beyond following the
  depth contours; wave sets are a fixed modulation, not a wave-group simulation.
- The detail spectrum is a sum of 48 trains per pixel, not an FFT: it does not tile, but it
  costs per pixel what an FFT would precompute once (see the quality tiers above).
- The sample's underwater view is one fixture; worlds made in the editor have [their own](water.md#under-water).
  Neither has light shafts or bubbles.
- No integrated GPU budget for the water; runtime is checked on Metal (Apple M3 Pro) and Vulkan
  (RTX 5060), not on D3D12.
- Against Unreal Engine 5's Water plugin it still lacks breaking-wave curl and mist, foam with
  volume, a Gerstner-FFT hybrid with simulated wave groups, and shoreline flow maps; the
  reflections are blurred rather than traced.
