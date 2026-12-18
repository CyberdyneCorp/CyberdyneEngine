# The ocean

CyberWater's ocean from authoring to the frame: the Ocean actor a designer places in the editor,
how a game reads it, the detailed surface and its shore, the native editor preview, how it is
tested and measured, and what is not built yet.

## 1. What there is

- **An authored Ocean.** One global Ocean actor per world (`.cyworld`), created from the editor's
  Hierarchy. Its fields are the wave parameters (`OceanParams`: sea level, wind, fetch, depth,
  choppiness), five visual material fields (absorption, scattering, clarity, roughness bias,
  caustic strength) and a visual ripple amount. Older files without the material fields keep the
  previous look. `cy::water::read_ocean_authoring` (`src/water/include/cy/water/ocean_authoring.h`)
  turns the document into an `OceanAuthoring`; the visual fields never enter `OceanParams`, so
  buoyancy and the authoritative water query do not change when an artist changes the look.
- **The surface.** A camera-following ring mesh displaced by the spectral wave model on the jobs
  system, with an outer rim that reaches the horizon. The water pass draws it after opaque
  geometry and the sky, in HDR, before transparency and tone mapping.
- **Shading.** Two water pictures are drawn first: a refraction picture (the scene under the
  surface, with the bed's depth) and a mirrored reflection picture, with a directional sky probe
  where the mirrored read leaves the picture. The surface shader combines Fresnel reflection,
  RGB absorption and scattering over the refracted column, a roughness-dependent sun highlight,
  footprint-filtered short-wave normals, bed caustics and aerial perspective.
- **Foam.** Crest foam from the instantaneous breaking measure; with `--water-detail`, the
  persistent advected `water::FoamField` drawn as trails; contact foam stamped by boats, waders
  and impacts.
- **The shore** (detailed path, world sample). Coastal swash and run-up, uneven breakers, bounded
  spray, wet sand that darkens and dries over 2.4 s, a film that fades the water over the beach,
  and shore foam measured on a smoothed bed (section 3).
- **Underwater.** An opt-in dive fixture in the world sample (`--water-dive`).
- **The editor preview.** The native viewport draws the authored Ocean live (section 4).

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

## 3. The shore

The bed under the shore is the terrain's triangle mesh. A contour of constant water column is
where the shore foam's edge and the film's fade sit, and on a faceted bed it turns at every
triangle edge it crosses, which reads as angular foam. Within twice the foam band the detailed
shader measures the column on the bed averaged over the centre and six taps on a 1.4 m hexagon
of the refraction picture (`smoothedShoreColumn` in `samples/10-world/shaders/water.slang`; the
taps and the rejection test are shared with the CPU test in `shaders/swash_coverage.h`). A tap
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

## 4. The editor preview

Create an Ocean in the Hierarchy or open `samples/05b-editor-window/runtime/tests/ocean.cyworld`.
The viewport (`runtime/ocean_preview.cpp`) builds the moving surface from the enabled actor;
changing clarity, scattering, sea level or wind updates it and resets temporal history, and
disabling or removing the Ocean skips the stage. The preview uses authored wind, instantaneous
breaking and the same detailed shore material, including the smoothed bed. Game weather,
persistent foam, wet sand, cloud shadows and aerial volumes are sample-only.

![The editor preview on Vulkan: the Ocean disabled, enabled and edited, and reopened](../design/images/ocean-editor-vulkan.png)

## 5. Tests and measurements

| Suite | What it holds |
|---|---|
| `unit.water_*` (`src/water/tests`) | Spectrum, displacement, parallel ring build, foam field, authoring reader, queries |
| `unit.world_coastal_swash` | Swash, spray, wet sand, shore film and foam curves; the smoothed bed turns a creased contour by less than a third |
| `smoke.editor_ocean` | The editor preview on a device: enable, edit, disable, remove, reopen; `CY_EDITOR_OCEAN_CAPTURE=prefix` writes the frames |
| `cy_sample_world --budget` | Per-frame CPU and GPU columns; `water_gpu_milliseconds` covers the two water pictures only |

Cost on an RTX 5060 (Vulkan, 1920 × 1080, shore fixture frame 80 held for 120 draws with
`--hold 120`, device time with water shading minus `--no-water-shading`): about 1.35 to 1.45 ms,
of which the two water pictures are 0.73 ms. Before the smoothed bed and the lace it was about
1.1 ms. Medians move by a millisecond when another process shares the GPU; the fastest held
frames (2.6 ms against 1.25 ms) are the steadier comparison. There is no budget gate on it yet.

## 6. What is not built yet

- No engine-level water stage: a game host binds the pass itself.
- The reflection filter is a fixed blur; there is no screen-space or traced reflection, so the
  mirrored picture shows gaps at its edges.
- Without `--water-coastal-swash` and `--water-wet-sand` the water has no film fade, so its edge on
  the beach is the hard intersection with the terrain mesh and still reads polygonal.
- The swash geometry still follows the water mesh's 1.5 m cells where it meets the beach; the
  foam has no thickness or self-shadowing, and there is no breaking-wave curl or mist.
- The underwater view is one fixture, not a general medium; no light shafts or bubbles.
- No integrated GPU budget for the water; runtime is checked on Metal (Apple M3 Pro) and Vulkan
  (RTX 5060), not on D3D12.
- It does not reach the look of Unreal Engine 5's Water plugin: the open sea reads calm, and
  there is no wave-scale subsurface glow through crests.
