# `samples/10-world` — M10's artefact

Seven modules, one world, one day.

    just capture-world

writes `docs/design/images/m10-world.png`, `docs/design/images/m10-world-budget.png` and
`docs/design/videos/m10-world.mp4`. It needs a graphics device and **no content at all** — there is
no asset, no mesh and no texture anywhere in this artefact. The world is generated from the seed on
the command line.

![the world](../../docs/design/images/m10-world.png)

## Authored ocean

See the [integration map](../../docs/design/ocean-integration.md) for the native editor workflow, historical captures and opt-in profiling experiments.

Pass `--ocean-world samples/10-world/ocean.cyworld` to load just the Ocean actor from a scene
authored in CyberEditor (the terrain and other sample actors are still generated). An absent
or disabled actor preserves the procedural sea. `--water-detail` turns on visual ripples
with a denser near-water ring, textured foam, and bounded crest lighting without changing the
wave model used by physics. In an authored scene use its `visual_ripples` field. Use
`--water-camera` to test the sea near eye level; it is a capture camera, not a gameplay setting.

For detailed water, planar reflection offsets follow camera yaw. Each component softens
after traversing half the remaining distance to its screen edge. The sky probe still
uses the original ray for confidence. The filter keeps its nine central and eight
outer reads. Run `python3 samples/10-world/water_reflection_test.py` with Clang to
check the embedded Metal limiter without a GPU. For a moving shoreline comparison,
use `--water-detail --water-shore-fixture --seconds 2 --fps 30 --width 1920 --height 1080
--seed 20260913 --frames DIR` and inspect frames 7–9 as the sun rises.
With water shading and positive detail, the near grid follows the rendered eye while
wave phases remain in world space. Waves fade as the grid loses resolution. A flat
128-vertex perimeter joins the last displaced ring at 1,536 m and extends beyond the
24 km camera plane. This uses 7,751 vertices in the existing water draw. The dome and
stars draw at reverse-Z depth zero in both views. The mirrored water-plane clip still
applies to terrain and foliage. Default water and `--no-water-shading` retain the
previous mesh and projection.

### Checking the ocean horizon on a device

From the repository root, run a two-second orbit at 30 fps. Use the default seed,
1280 × 720 and frame 15 for the image check. The check uses Pillow and measures
the distant water and reflected horizon to the left of the island. Keep the two
camera takes in separate directories.

```sh
mkdir -p build/horizon-frames
build/dev/samples/10-world/cy_sample_world --ocean-world samples/10-world/ocean.cyworld \
    --seconds 2 --fps 30 --width 1280 --height 720 --frames build/horizon-frames \
    --still-frame 15 --still build/horizon.png
python3 samples/10-world/horizon_capture_test.py build/horizon.png
```

Inspect frames 14–16 around the 96 m grid crossing. For the low orbit, repeat
the capture with `--water-camera` and inspect frames 15–17. The image check is
calibrated for the elevated camera only.

## What this program claims

M10 landed `src/environment/`, `src/pcg/`, `src/terrain/`, `src/water/`, `src/foliage/`,
`src/weather/` and the atmosphere half of `src/rendering/sky/`, and every one of them was reached
only from its own suite. This is the first target in the repository that names all seven. What it
demonstrates is not any one of them; it is the ARROW between them, and the arrow is the substrate:

| step | module | what it does here |
|---|---|---|
| generate | `cy::pcg` | a nine-node graph over 576 regions of 64 m produces an elevation raster and a scattered point set |
| adapt | `cy::pcg-adapters` | the accepted points become **foliage clusters**, through `FoliageOutputAdapter`. No entities |
| cook | `cy::terrain` | the raster becomes 36 level-0 tiles plus two derived levels, and **claims** the `soil` field |
| float | `cy::water` | a spectral ocean, and **claims** `water-depth`, `water-distance`, `water-flow` and `water-shore-wetness` |
| blow | `cy::weather` | a climate over the terrain's own elevation, and **claims** `wind`, `temperature`, `wetness`, `snow-depth` and fourteen more |
| plant | `cy::foliage` | **reads** the substrate and terrain's surface back out, places tens of thousands of plants, and **reads** `wind` to move them |
| light | `cy::rendering::sky` | the atmosphere, the volumetric cloud deck weather drives, and the light everything is shaded by |

**None of those modules links another.** `cy::weather` does not link `cy::water`; `cy::water` does
not link `cy::terrain`; `cy::pcg` links neither `cy::foliage` nor `cy::ecs`; none of them links the
renderer. Those absences are requirements made checkable by the link graph, and the wiring has to
happen somewhere — an artefact is where.

Three things in this world are the substrate being load-bearing rather than decorative, and each
one disappears if a producer is removed:

* **The beaches** are `water-distance`, the two-pass chamfer transform `cy::water`'s shoreline
  publishes, read at every terrain vertex and mixed to sand inside 14 m of the water — so the hem
  follows the coast into every inlet instead of following a contour line. **Look for it on the open
  west coast in the video's early frames, not in the still**, and the reason it is faint is itself
  the substrate working: 14 m is three or four vertices of a 4 m lattice, and the same vertex then
  has `wetness` (1.00 all morning, darkening it by nearly half) and `vegetation` (pulling it back
  toward grass) applied over it, both of them `cy::weather`'s. Three producers compose in one colour
  and the wettest of them wins. Delete water's producer and the hem goes entirely, and not by
  accident: `water-distance` declares its default as the FAR end of its range rather than zero,
  precisely so that a world with no shoreline data reads as "no water near here" instead of as one
  continuous beach.
* **The snow** is `snow-depth`, which `cy::weather` accumulates. The run prints it at two probes —
  the world's centre and 600 m WEST of it — and they do not move together: the western probe climbs
  continuously from the start of the take (0.06 m by 05:21, and 0.36 m by 10:21, the hour the still
  is taken in) while the centre reads exactly 0.000 m through the whole morning. That is a westerly's
  windward side accumulating orographic precipitation, from the declared model rather than a painted
  patch, and it is why the left-hand hills in the still are white and the ones behind them are not.
  The centre only goes white when the front arrives at midday, and thaws once it has passed.
  (The number at frame 0 is the one exception and it is a transient: both probes are within a
  millimetre of zero before anything has had time to settle.)
* **The trees lean** because `foliage::evaluate_response()` reads a `ClusterWind` prepared from the
  `wind` field that `cy::weather` published — one field sample per cluster, not per plant. In the
  still they stand nearly upright in a morning whose hour lines read 4-8 m/s; by 15:21, with the
  front's 18 m/s over them, they are bent close to the horizontal. That is what the species'
  declared stiffness does with that wind and not an animation — the lean is the wind field made
  visible, and it is the one thing in this picture a reader can check against a printed number,
  because the hour lines report the wind the response was evaluated from.

## What the rendered path now does on the device

The authoritative world simulation remains on the processor. The visual work that dominated the M10
frame now runs as three render-graph compute passes before the opaque draw:

* terrain vertices sample the four packed environment field images through `cy/field.slang` and
  `cy/terrain_shade.slang`, writing the device-resident terrain colour stream;
* the sky dome is composed by `shadeClouds`, writing the dynamic colour stream;
* a 128x128 foam field evolves in ping-pong buffers and shades the water vertices.

The opaque callback declares those colour streams as vertex reads, so the graph derives the
compute-to-vertex dependency. The sample audits all three dispatches and the rendered manifest;
`--budget-ms` fails if any is absent. Apple builds select native Metal and other supported desktop
builds select Vulkan. SPIR-V and MSL are generated from the same Slang sources and embedded so a
Shipping build does not need a shader compiler.

The geometry path is still deliberately small. It uses this sample's terrain, dome, ocean, and
foliage proxy streams rather than the renderer's mesh/material tables. It has no temporal
anti-aliasing, virtual geometry, GPU grass expansion or underwater pass; what the water does is in
"Water shading" below.
The cloud producer is a seeded layered density march over dome vertices rather than the full
per-pixel spherical-shell march, and foliage wind response remains CPU work. The frame is assembled by
`rendering::assembly` and resolved by `rendering::pipeline` through exposure, tone mapping, and
output encoding; the emitted manifest records those stages.

**The terrain is drawn at the level each tile needs.** Every tile is meshed at full detail, and
`terrain::DetailMesh` lays the coarser levels over them. Each frame picks the coarsest tiles within
a pixel of the full surface (`--terrain-error-pixels`) and culls them three times: for the camera,
for the water's refraction and for its reflection. `terrain:` in the take's summary counts them.

There is still no STREAMING: the whole world is resident. The streaming binder `src/terrain/`'s
README records as its largest gap is missing, and this artefact does not stand in for it.

**And there are no RIVERS.** M10 tasks.md 7.1 asks for "terrain with rivers and an ocean"; this world
has an ocean, a fjord coastline and no river. `cy::water`'s `RiverNetwork` is built and tested —
Catmull-Rom spline networks, continuity-conserved discharge, junctions that add their tributaries,
bed profiles, turbulence from curvature and drop — and authoring one needs a centreline somebody
drew. The generator produces a `flow` raster that a river network could be traced from; tracing it is
a step this artefact does not take, and saying so is cheaper than a river that was really a blue
stripe. The other absences of the same shape: no `vfx-system` effect plays in this world (spray at
the shore and snow in the air are both `cy::vfx` work that wants the GPU path M10 section 5 built and
no sample drives), and no plant is ever PROMOTED to an entity, because promotion is a gameplay call
site and this artefact has no gameplay in it.

## Cloud shadows

![a cloud's shadow on the western hills](../../docs/design/images/cloud-shadows-crossing-on.png)
![the same frame without cloud shadows](../../docs/design/images/cloud-shadows-crossing-off.png)

`atmosphere-sky-and-clouds`' coarse cloud shadow field is **shaded through**, not only produced.
The world claims `cloud-shadow` with `sky::CloudShadowField` and rewrites it every frame from
`cloud_field_` — the same `CloudField` the sky's lighting integral marches, driven by weather's
`CloudDrive` and advected by each layer's wind at the frame's own simulated time — so a shadow on
the ground belongs to a cloud the lighting sees and drifts with the wind the hour lines report. The
lit fragment path in `shaders/world.slang`, which draws the terrain, the foliage and the water,
samples the field at each fragment's world position through `cy/cloud_shadow.slang` and multiplies
the **direct sun** by it: the Lambert term and water's specular lobe. The ambient term — the sky's
own mean radiance, already computed under the same clouds — and the emissive sky dome are left
alone. Under cloud shadows the sun is given to that path before the clouds
(`SkyLighting::clear_sun_illuminance`), so the cloud over the camera is no longer applied to every
surface in the picture; the second pair shows that frame:

![the viewer under a cloud, with cloud shadows](../../docs/design/images/cloud-shadows-viewer-under-cloud-on.png)
![the same frame before: the whole world dimmed by the cloud over the camera](../../docs/design/images/cloud-shadows-viewer-under-cloud-off.png)

The field is 256 m cells over the four 4 km tiles about the world's corner and eight steps of
shadow ray; it costs about 1.3 ms of the frame's `sky_ms`, and the hour lines print its darkest,
mean and brightest cell as `shadow d/m/b`. `--no-cloud-shadows` draws the frame as it was before:
192 of 192 frames of a day compare byte-identical against the build before this change, and the
authoritative digest does not move (`openspec/changes/add-cloud-shadows/evidence/`). A headless run
produces no field. `render.world_cloud_shadow` draws with this directory's committed SPIR-V on a
device and holds all of that to the texel.

**What the dome draws is not what the ground is shadowed by.** The sky dome is still
`world_visual.slang`'s seeded stand-in density (see above), not `CloudField`: the engine's sky and
the field agree — `integration.render_sky_fields` compares them — but this picture's dome clouds
and its ground shadows are two reconstructions. Marching `CloudField` in the dome's device pass is
the step that would make them one. Metal's `world_msl.h` is regenerated from the same source and
not run on this host; D3D12 builds no path for this sample (see the change's design).

## Aerial perspective

![distant terrain and forest with aerial perspective](../../docs/design/images/aerial-perspective-on.png)
![the same frame before](../../docs/design/images/aerial-perspective-off.png)
![dusk: the far hills take the horizon's colour](../../docs/design/images/aerial-perspective-dusk-on.png)
![the same dusk before](../../docs/design/images/aerial-perspective-dusk-off.png)

`atmosphere-sky-and-clouds`' aerial perspective is **the sky's own atmosphere, applied to every lit
surface**. Every frame the stage integrates `sky::AerialPerspectiveTable` for its camera — 32 by 18
froxels and 32 slices out to the dome — from the world's `Atmosphere` and `AtmosphereTables`, the
ones the sky lighting is composed from, on the world's workers. The lit fragment path in
`shaders/world.slang` (terrain, foliage, and the sea with `--no-water-shading`) multiplies each fragment by the transmittance
between it and the eye and adds the in-scattered light through `cy/aerial_perspective.slang`,
divided by the same exposure as the sky. There is no fog colour and no fog distance anywhere.

**The shaded sea reads the same table, and applies it once.** `shaders/water.slang` binds it where
world.slang does — set 0, binding 2 — but its refraction and reflection pictures are drawn by
world.slang, so they already carry air. The bed from the refraction picture is taken back to the
radiance it was lit with by inverting the table at the bed before the water column is laid over
it; the surface's own light (the column, the glitter, the foam) is then attenuated by the air
between the eye and the surface; and the reflected picture, whose hills were hazed over their own
distance and whose dome is the sky itself, is left as drawn, with only the in-scattering the mirror
does not cover, `(1 - F) S`, added. So the sea hazes like the land beside it, with no step at the
shoreline (`render.world_water_aerial_perspective`). `--no-aerial-perspective` still draws the sea
as it was: 192 of 192 frames compare byte-identical to main's
(`openspec/changes/add-aerial-perspective-on-water/evidence/`). At this world's scale the change is
small, a mean of 0.8 of an 8-bit step over the lower half of the morning frame.

![the sea through the air, mid-morning](../../docs/design/images/water-aerial-perspective-day-on.png)
![the same frame before: the land hazed, the sea not](../../docs/design/images/water-aerial-perspective-day-off.png)
![the sea through the air at dusk](../../docs/design/images/water-aerial-perspective-dusk-on.png)
![the same dusk before](../../docs/design/images/water-aerial-perspective-dusk-off.png)

**The dome is that atmosphere too.** With aerial perspective on, the dome's clear sky is
`sky::IncrementalSkyView::update_aerial` over the same tables, and the device cloud pass composes
its clouds over it instead of over the stand-in gradient. Without that, the terrain would fade toward
a colour the sky beside it did not have. The world is a kilometre and a half across, so on a clear
day the air adds a few per cent to the far hills and the forest behind them rather than hiding them:
that is what the atmosphere does at that distance. `render.world_aerial_perspective` uses walls
hundreds of kilometres away to show the large-scale half, where the distant surface meets the sky at
the horizon.

The clear-sky table and the volume cost 1.4 ms of `stage_build_ms` a frame on the world's four
workers, printed as the take's summary line. `--no-aerial-perspective` draws the frame as it was
before: 192 of 192 frames of a day compare byte-identical against the build before this change, and
the authoritative digest does not move (`openspec/changes/add-aerial-perspective/evidence/`). A
headless run builds no table.

The dome's band below the horizon, past the world's edge, is now the planet's ground seen through
the air — grey-brown at a ground albedo of 0.1 — where the stand-in drew more blue sky.

**Not applied:** the dome's clouds are composed over the atmosphere's sky but are not attenuated by
the air in front of them (the requirement's "and to volumetric media"), and the engine's forward
frame (`cy/frame.slang`) reads no table. A reflected hill is hazed along the straight line from the
eye to it rather than along the mirrored path, which is longer by about `2 h e / r` metres for a
hill `h` metres up, an eye `e` metres up and `r` metres away: a hill 100 m high a kilometre off,
seen from the orbit's 100 m, is hazed over a path 2% short.

## Volumetric fog: a valley haze

![the valley haze on](../../docs/design/images/volumetric-fog-world-on.png)
![the same frame with fog off](../../docs/design/images/volumetric-fog-world-off.png)

Captured with `just capture-world-fog`: frame 60 of the day take, 11:56 with the sun near 24
degrees. At the committed 1.5 km visibility and 60 m scale height the midday haze is slight: 237400
of 518400 pixels change, by at most 21 of 255 and 1.4 on average. 0 validation errors in both takes.

`--fog` fills a froxel volume — 96 by 54 columns and 64 slices out to the dome, four sub-steps a
slice — with a height fog whose numbers are `frame.cypost`'s `fog-*` lines: a meteorological
visibility at sea level, a scale height, an albedo and a Henyey-Greenstein `g`, the quantities of a
radiation mist. The medium is lit by the lit path's own sun and ambient. `fog::FogPass` writes it in
the ATMOSPHERE TABLE's layout with the air composited in: each slice's stretch of air is read out of
`sky::AerialPerspectiveTable` along the fog's rays and marched with the mist, so binding 2 names the
fog's table in place of the atmosphere's and `shaders/world.slang` does not change. The march is
declared before the water's pictures, which are drawn with the lit path and read the same table.

**Not applied:** this world has no directional shadow map, so the mist is lit unshadowed; the shaded
sea and the dome read no table, as for aerial perspective. Off — the default — declares nothing and
binds the atmosphere's table as before, so the frame is the one drawn before fog existed.

## Temporal upscaling

`--upscale <mode>` draws the world below the output extent and reconstructs it at the frame's
`Temporal` stage (`src/rendering/upscale/`). The geometry is this program's own, so the jitter is
applied as the opaque pass's viewport offset rather than through the frame's projection; the water's
refraction and reflection pictures and the fog run at the render extent; the resolve reads the
reconstruction. There are no motion vectors, so the history is reprojected by the camera: the
turning orbit is reprojected exactly, and the water's and the foliage's own motion is rectified and
rejected rather than followed. Measured on an RTX 5060 with `--seconds 1 --fps 8 --still-frame 2 --hold 60`, with the
whole frame's device time and the PSNR of the converged still against native AA:

| Output | Off (no AA) | Native AA | Quality | Balanced | Performance |
|---|---|---|---|---|---|
| 2560x1440 | 2.86 ms | 4.62 ms | 3.64 ms, 49.1 dB | 3.43 ms, 49.0 dB | 3.28 ms, 49.0 dB |
| 3840x2160 | 5.55 ms | 9.49 ms | 7.49 ms, 50.4 dB | 7.07 ms, 50.2 dB | 6.76 ms, 50.1 dB |

This world shades per vertex, so the scene is cheap and the reconstruction at the output extent —
about 4 ms at 4K — is most of what an upscaled frame costs: every mode is cheaper than native AA and
none is cheaper than the aliased frame. `just capture-upscale` takes these;
`docs/design/images/upscale-world-crops-{1440,2160}.png` are the forest edge in every mode.

## The three tasks this artefact answers

**7.1 — the world.** Above. Run it and read the report it prints; every number in it is read back
off the module that produced it.

**7.2 — streamed and persistent.** `World::deform_and_round_trip()` stamps a crater through
`terrain::TerrainDeltaStore`, records it into `world::PersistenceOverlay` as a subsystem blob under
`terrain::kOverlayChannelTerrain`, **clears the delta store and verifies the crater is gone**,
restores from the overlay alone, and compares 289 probes over the crater's footprint against the
surface as it stood before the save — bit for bit, because a height delta is stored and restored as
the same `f32` and a tolerance would hide a lossy round trip. The clear-and-verify step is there
because a restore that MERGED would pass whether or not the overlay held anything at all.

What it does not do is save and resume the world's OTHER state. Weather's fields are declared
`persistent` and nothing writes them to a save; `src/environment/`, `src/terrain/`, `src/water/` and
`src/weather/` all record the same missing piece — `save-and-persistence`'s field-overlay encoding.
The half of 7.2 this artefact answers is the terrain half.

**The world is the seed, and nothing else.** Two runs of this program with the same seed write
byte-identical frames — `frame_0000.png` and the still both hash the same, and the whole report is
identical line for line apart from the output directory in it. `--seed 0x1234` is a different world
in the same breath: 2 183 generated points against 2 581, 37 190 plants against 37 381, and a
different picture. That is `cy::determinism::RandomStream` under every producer here, and it is
worth checking rather than assuming, because a capture that was accidentally constant would look
exactly like a capture that was correct.

**7.3 — the budget as a curve.** `--budget <csv>` writes every frame's cost, per producer, and the
collector plots it.

![the budget](../../docs/design/images/m10-world-budget.png)

**The 60 Hz target now holds on the real Apple M3 Pro Metal path.** The exact Shipping take is 64
frames at 960x540, seed `20260913`, with a 16.7 ms worst-frame gate. The committed evidence records
12.08 ms mean and 14.93 ms worst, with zero RHI validation errors and all three visual dispatches in
every rendered frame. Timing varies with host load, so the executable remains the authority and
fails the run when any frame exceeds the threshold.

The three former CPU bands are absent from rendered `FrameCosts`: `terrain_shade_ms` is zero,
`sky_ms` now covers only the small authoritative lighting integral, and `water_ms` advances the
clock without evolving visual foam. Device submission is therefore the largest rendered band,
followed by the camera-relative ocean patch and construction of the sample's vertex streams.

**On Linux, Vulkan and a Development build the gate was red at M11.c** — 21.8 ms mean and 25.8 ms
worst on an RTX 5060, with the Khronos validation layer and synchronisation validation on, as
`m11a:world-budget-on-a-device` runs it. A sampling profile of the take named the processor costs;
five of them were this program's own and are fixed, none of them by changing an output bit (all 64
frames of the take compare byte-identical, PNG for PNG, against the build before):

| cost | was | now |
|---|---|---|
| the ocean patch resolved every wave train — two hashed-stream draws, a `pow`, a `cos`/`sin` — per train per vertex, and evaluated the vertices the rings share twice | about 5.5 ms | about 0.6 ms: trains resolved once per build, shared vertices copied, rows spread over four workers (`water_ocean_parallel` proves the parallel patch is the serial one bit for bit) |
| the dynamic streams (eleven megabytes a frame) were built in arrays with nine hundred thousand checked pushes, then copied into the mapped buffers a byte at a time, which GCC did not turn into a block copy | about 6.5 ms of `stage_build` | about 0.9 ms: each plant proxy written straight into its own block of the mapped buffers across the workers, each rim angle's `cos`/`sin` taken once, the small sky/star/sea part copied with `memcpy` |
| every plant's wind response evaluated serially | about 1.3 ms | about 0.5 ms: listed in order, evaluated across the workers |
| the first frame of every take faulted in the proxy streams and the plant list, because the warm-up frame runs before the world has any plants | 2 to 3 ms extra on frame 0 | the dynamic buffers and plant storage are touched once while the stage and the world are built |

Measured back to back on the same loaded host (load average about 12), the build before takes
24.7 ms mean and 30.2 ms worst and this one 12.9 ms mean and 15.8 ms worst. Headless went from 10.4
to 4.8 ms mean.

**`stage_submit` WAS MOSTLY THE SKY, INTEGRATED ON ONE THREAD.** Timed phase by phase inside
`Stage::shoot()` (thread CPU time and context switches beside the wall clock), a daytime frame's
7.5 ms of `stage_submit` was 4.7 ms of `FrameAssembly::assemble()`, 2 ms of device wait and under
1 ms of recording and submission. The assembly's time was all `update_sky()`: a `SkyViewTable`
rebuild (1.5 ms) and `sky::sky_irradiance()` over 1 024 upward directions (3.0 ms), both redone
every frame because this take compresses a day into 64 frames and the sun moves about five degrees
a frame, so no cache could have saved them. The spikes were that same work on a thread the host had
slowed: no involuntary context switch in the spiking frames, but the thread's own CPU time doubled,
and so did every other processor band in the same frame. The stage now lends the world's four
workers to the assembly (`Stage::set_jobs` → `FrameAssembly::set_jobs`), and both integrals are
spread over them with every direction written to its own slot and the irradiance summed in index
order, so the answer is the serial one bit for bit (`render_sky_light` and `render_assembly` assert
it, and all 64 frames of the take compare byte-identical, PNG for PNG, against the build before).
The assembly's share went from about 4.7 ms to 1.3–1.8 ms, and `stage_submit`'s mean from about 7
to about 4 ms.

| same host, same command line, alternated with the build before | before: mean / worst | after: mean / worst |
|---|---|---|
| no build of this session's own beside it (load average 7–10 from other work) | 11.4–11.6 / 13.4–14.8 ms | 9.0–9.1 / 10.6–11.6 ms |
| a `-j 8` clean rebuild beside it | 11.8–20.4 / 16.2–29.1 ms | 10.4–14.8 / 20.4–41.0 ms |

**THE MARGIN STILL DOES NOT SURVIVE A BUILD BESIDE IT, AND IT IS NO LONGER THE SUBMIT.** With a
build running, the worst frame is one of two things, and the take now prints the worst frame's own
bands so that a red run says which. Either it is a frame near the horizon, where
`compose_sky_lighting()`'s gradient fit and cloud probes make `sky_ms` about 3.4 ms on a quiet host
and 7 ms on a slowed one; or it is a frame in which EVERY processor band is four to five times its
median at once — weather 8.9 ms against 1.6, ocean 4.5 against 0.6, the stage's build and submit
likewise — which is the process losing its processor, not any one band stalling. Neither is in the
submit path.

**SO THE CRITERION NOW MEASURES ON A QUIET HOST, AND SAYS SO.** The owner's decision: a frame
budget on a loaded machine measures the machine, so `m11a:world-budget-on-a-device` passes
`--quiet-host` and states in its own text the host it assumes. `tools/quiet-host/host_load.h` is the
check, shared since M11.c's seventh close with the ledger criteria that run timing-sensitive test
suites (`just test-quiet-host`). Before the
run does any work — before the world is built, and so before the take — it looks at the host a second at a time, for up to `--quiet-wait-s` (ten minutes by default),
until one window shows every other process together using at most two cores and CPU pressure at or
under 10%. Across the take it looks again a second at a time, with this program's own CPU time
subtracted from the machine's so its own workers do not count against the host, and the take is
judged by its BUSIEST second: one busy second is enough to make the worst frame, and an average over
the whole take would hide it. A host that is not quiet at either point FAILS the run with a
`host too busy:` line that carries the numbers. It is never a pass and never a skip. The first check
comes before the world build and not just before the take because it idles for at least a second:
placed between the stage opening and the take, it let the workers park and the caches go cold, and
frame 0 cost 19-22 ms against 10-11 ms worst without it on the same quiet host. The budget, frame count, warm-up and worst-frame judgement are unchanged.

The bounded wait is there so that a ledger reaching this criterion as something else finishes still
measures. A host that stays busy for ten minutes is reported as busy. There is no retake after a busy
take: the take advances the world, and a second take would be a different measurement. `loadavg` is
printed and not judged, because it counts this program's own threads and takes a minute to decay.
Where `/proc` cannot be read (anything but Linux) the verdict is `host load unreadable:`, and that
fails too.

Headless has a narrower meaning now: it measures authoritative simulation and skips visual terrain,
cloud, and foam work because there is no device to consume it. The same 64-frame take is committed
separately as headless evidence. Save, replay, lockstep, PCG, and gameplay state do not depend on the
visual buffers.

## Water shading

![the fjord, mid-morning, with water shading](../../docs/design/images/water-shading-day-on.png)
![the same frame without it](../../docs/design/images/water-shading-day-off.png)

The sea is drawn by `shaders/water.slang` rather than by the Lambert path the land uses. Two
pictures are drawn first, both with world.slang's own pipeline, in passes `Stage::declare_water`
declares into the render graph before the assembled frame:

* **the refraction** — the terrain alone, from the frame's camera. Under every water pixel it holds
  the bed, and its depth says where the bed is;
* **the reflection** — the sky, the terrain, the stars and the plants mirrored in the sea level by
  `mirrored_rows()`, whose near plane is moved onto the water so nothing under it is drawn.

The water run of the opaque pass then reads both. Its colour is the bed seen through Beer-Lambert
over the path from the surface to the bed plus the column's in-scatter — extinction and in-scatter
are `water::WaterOptics` through src/water/'s own `water_in_scatter()`, so the shallows go green-gold
and the channel deep blue with nothing painted — mixed by Schlick's Fresnel (F0 from
`build_closure()`) with the mirrored world. A glance at the far bank puts its reflection in the
water; at night the clouds are in the lake. Along the shore the water foams where the column is
under 1.2 m, and on the shallow bed the sun is focused by the reciprocal of the Jacobian
`1 + D (1 - 1/n) laplacian(h)`, with the analytic Laplacian of the sixteen trains of the ocean's own
model that curve its surface most, at the water's own clock — the surface-derived caustic tier —
band-limited by each pixel's footprint so that a distant shallow does not turn to moire.

![the shallows](../../docs/design/images/water-shading-shore-on.png)
![the clouds in the lake at night](../../docs/design/images/water-shading-night-on.png)

`--no-water-shading` draws the frame as it was before: 192 of 192 frames of a day compare
byte-identical against a build of the tree before the change, and the authoritative digest does not
move (`openspec/changes/add-water-shading/evidence/`).

**What the two pictures cost, and why it was more than it should have been (#77).** Each picture
redraws the world, so each reads the world's streams again: about sixteen megabytes of terrain
positions and colours, plant proxies, sky, stars and sea. Until #77 those streams were in `Upload`
memory, which on a discrete GPU is system memory, so all three draws of a frame pulled them across
the bus. The device timed it (the frame's own timestamps, `gpu_milliseconds` and `water_gpu_milliseconds`
in the budget CSV): 4 to 5 ms of device time a frame on the RTX 5060, 2.0 to 2.7 ms of it the two water pictures,
and the M11.a take's worst frame landed within a millisecond of 16.7 ms either way. The streams now
live where `geometry_memory()` (`geometry_memory.h`) says: device-local memory the processor maps,
when the device offers it, and `Upload` otherwise. The Vulkan backend now reports
`Capability::HostVisibleDeviceLocalMemory` from the device's memory types; before #77 it never
set it. On the same quiet host, running the M11.a criterion's own command line and alternating with the
build before, the device time fell to 1.3 ms a frame, 0.56 ms of it the water pictures.
`stage_submit_ms` fell from 6.4 to 3.7 ms. `stage_build_ms` rose from 2.4 to 3.1 ms, because the
processor now writes the eleven-megabyte dynamic streams across the bus instead of the device
reading them across it twice. The take's mean fell from 13.6–13.7 to 11.4–11.7 ms. Six of seven
takes after the change passed, with worst frames of 13.8–15.6 ms. The seventh missed by 0.02 ms on a
frame whose `sky_ms` was 6.5 ms instead of 4.3, and whose every other processor band rose with it.
The device's share of that frame was what it always was. The worst frame is now set by the
processor bands and not by the device
(`openspec/changes/place-world-streams-device-local/evidence/budget.txt`). All 64 frames of the take
compare byte-identical, PNG for PNG, against the build before, with water shading on and with it off
(`openspec/changes/place-world-streams-device-local/evidence/`). `render.geometry_memory` checks
both halves on a device. The take prints a `device time` line under the budget summary.
`render.world_water` draws with `water_spirv.h` and this directory's `water_surface.cpp` on a
device and holds the absorption law, the reflected sky, the foam band and the caustics to the pixel.

**What is not built.** The shader is this sample's, as world.slang is: `material-compiler` has no
water node, so this is not the "water surface closure in the material system" `water` asks for. The
reflection is a planar mirror of the one sea-level body, not the illumination hierarchy the
requirement names (screen tracing escalating to world tracing, cached radiance far away), with a
directional sky probe where the mirrored read leaves the picture. The underwater view is the opt-in
dive fixture below, not a general pass, and only the surface-derived caustic tier exists. With
`--water-detail`, `water::FoamField`'s persistent advected history is drawn as trail foam; the
default path's shoreline foam is still an instantaneous function of the column's depth. The water
shader runs on Vulkan and Metal.

## Reading order

`world.h` first — its header comment is the map. Then `world.cpp`, which is one function per module
in the order the dependencies force. `stage.h`/`stage.cpp` are the renderer and name no module above
`cy::rhi`; `shaders/world.slang` is forty lines and says what it is not.

## Running it

    # the whole thing, as the recipe runs it
    just capture-world

    # the world and its report with no device and no pictures — a second and a half
    build/<profile>/samples/10-world/cy_sample_world --headless

    # a different world
    build/<profile>/samples/10-world/cy_sample_world --headless --seed 0x1234 --regions 16

| flag | what it does |
|---|---|
| `--frames <dir>` | write `frame_%04d.png` per frame |
| `--still <path>` | write one frame a second time, for the committed image |
| `--budget <path>` | write the per-frame, per-producer cost as a CSV, including field publication and device-stage bands |
| `--budget-ms <ms>` | fail when the worst frame exceeds the threshold, a required visual dispatch is absent, or a rendered frame has no manifest |
| `--no-water-shading` | draw the sea through the land's lit path, as before water shading existed; the frame is byte-identical to that build's |
| `--headless` | generate, cook, claim, place and simulate; draw nothing |
| `--no-cloud-shadows` | attenuate the sun once, at the viewer, as before cloud shadows existed; the frame is byte-identical to that build's |
| `--no-aerial-perspective` | no air between the surfaces and the eye, and the stand-in clear sky, as before aerial perspective existed; the frame is byte-identical to that build's |
| `--ground-marker` | an RTS move order's ring projected onto the terrain where the camera looks: one decal, ranked and assigned to clusters by the frame's assembly and applied to the ground's colour before the sun lights it (`src/rendering/decals/`). Without it the table in binding 3 is empty and the frame is the one before decals |
| `--fog` | a valley haze of `frame.cypost`'s `fog-*` medium, composited with the atmosphere; off is the frame before |
| `--quiet-host` | measure only on a quiet host: wait for one before the take, judge it again across the take, and fail with `host too busy:` when it is not quiet (Linux) |
| `--quiet-wait-s <s>` | how long `--quiet-host` waits for a quiet host before failing. Default 600 |
| `--seconds <s>` | length of the take, which is always exactly one simulated day |
| `--fps <n>` | frames per second of the take. One frame is one simulated tick |
| `--width`, `--height` | refused unless even, for the video encoder's 4:2:0 |
| `--seed <n>` | the world seed. Accepts `0x` |
| `--regions <n>` | regions per side. 24 is the 24x24 grid M10's spike measured on |
| `--still-frame <n>` | which frame the still is taken from |
| `--upscale <mode>` | `native`, `quality`, `balanced` or `performance`: the world drawn at the mode's render extent with the temporal framework's jitter as the viewport's offset, and reconstructed by `upscale::TemporalUpscalePass` at the frame's `Temporal` stage. No motion vectors, so it reprojects by the camera. `off`, the default, is the frame before, byte for byte |
| `--terrain-error-pixels <n>` | how far from its full-detail surface a terrain tile may be drawn. 1 is the default |
| `--terrain-full-detail` | draw every terrain tile in view at full detail, the picture to compare with |
| `--hold <n>` | draw the still's view `n` more times with the world held before the still is written, and print the median device time of those frames |
| `--no-frame-files` | draw every frame of the take without writing its PNG |

## The picture has no CTest entry here, and that is deliberate

The two entries this directory does declare are `smoke.world_quiet_host_before` and
`smoke.world_quiet_host_across` (`quiet_host_test.py --leg ...`). Each runs the binary headless on a
4x4 world under four niced spinners, which it starts on purpose and kills by PID, and requires
`--quiet-host` to fail the run with `host too busy:`: the first loads the host before the take, the
second once the take has started. Removing either check turns its entry red. The second needs the
pre-take check to pass first, so on a host that is already busy it reports NOT EVALUATED and exits
3, which CTest records as a skip; it is a separate entry so that skip never hides the first one's
verdict. Neither needs a device, and both run `RUN_SERIAL`.

The picture needs a graphics device. `just/run.just`'s own note about `capture-virtual-geometry`
states the rule this follows: "It needs a graphics device. On a machine without one the tool says so
and writes nothing, which is why this is a recipe a person runs and not a test." A suite that skipped
on every machine without one would be a suite whose failure nobody would notice.

What IS gated automatically is everything underneath it: `unit.environment`,
`integration.environment_gpu`, `unit.terrain`, `integration.terrain_*`, `unit.water`,
`integration.water_*`, `unit.foliage`, `integration.foliage_*`, `unit.weather`,
`integration.weather_*`, `unit.pcg`, `integration.pcg_*` and `unit.sky` each test one of the parts
this artefact composes.

### Shore surf

With detailed shaded water (`--water-detail`, or an authored Ocean) the water mesh carries
the surf wherever the terrain under it is resolved: `shore_surf.h` lays
`cy::water::surf` over the spectral sea. The wave is the sea's root-mean-square height at the
swell's period when the swell leads, otherwise at the wind sea's peak period. From three
breaking depths inward it shoals (Green's law), turns its crests to the depth contours (a
travel-time phase integrated over the smoothed bed), steepens and leans, breaks where its
height reaches 0.78 of the depth (spilling, plunging or surging by the Iribarren number of the
beach slope), runs on as a whitewater bore and runs up the sand as a thin swash lens that
drains back. Sets of seven waves swell and fall, and heights vary along the shore. The bed is
read on the shader's 1.4 m hexagon of taps, so crests do not turn at every terrain triangle,
and a ring cell too coarse to draw the breaker keeps the spectral sea. The film at the
waterline fades per pixel by default, so the water's edge follows the smoothed bed rather than
the mesh. `--no-water-surf` leaves the shore to the spectral sea. Presentation only: buoyancy
and the water queries do not see it.

`--water-coastal-spray` adds bounded drops above the whitewater, without touching physics or
the actor water-contact effect. `--water-quality high|medium|low` evaluates every, every
second or every fourth train of the per-pixel detail spectrum, each kept train carrying the
slope variance of those it skips.

![The shore fixture at frame 53 on Vulkan, before left and after right](../../docs/design/images/ocean-surf-shore-vulkan-ab.png)

Water cost on the RTX 5060 (Vulkan, 1920 × 1080, 120 held draws, shading on minus off, both
builds in one session): shore frame 80 went from 2.54 ms to 5.29 / 4.73 / 3.81 ms at high,
medium and low, and the authored open sea at frame 15 from 1.96 ms to 2.50 / 2.27 / 2.09 ms. The
surf is laid on the job system, and the stage build's median went from 3.32 ms to 3.10 ms.

The focused regressions are `ctest -R unit.world_coastal_swash` (`tests/check_shore_surf.cpp`
and `tests/check_coastal_swash.cpp`, no device) and `ctest -R unit.water` (`test_surf.cpp`,
`test_ocean.cpp`).

### Wet sand on the coastal fixture

Use `--water-wet-sand` with the detailed, shaded shore fixture. The static shelf caches resolved bed samples at 25 cm spacing. Each
drawn step rasterizes displaced water triangles into the same 48 × 160 grid.
Positive water columns deposit moisture, with stronger coverage under foam.
Exposed terrain darkens before lighting and recovers over at most 2.4 seconds
of presentation time. Repeated stills do not age the grid. This visual history
lives only for the take. Moving beds and arbitrary coastlines are outside its scope.

The surf restores the fine edge midpoints to the coarse segments in all three
coordinates after it moves them and before contact history. This closes gaps without
adding vertices. The main water draw blends over the lit beach in the
first 20 cm of the straight (unrefracted) column. Near the tip, the film
thins between foam clusters. Foam reaches full coverage weight at 2 cm
of effective film depth. Rays looking up through water and pixels
without a bed stay opaque. This uses the existing depth read and mesh.
Depth writes remain enabled, so this softens the visible intersection only.

The world sample and native editor share the detailed shore material.
It varies foam width and density using the local crest height, the original
depth lookup and the same two noise octaves as the open crests. The preview
adds back the camera offset before sampling the pattern. A tagged swash
vertex can feed a breaker into the front. Ordinary solid intersections
use the depth response alone when the sea is calm. Wet-sand history
still requires the sample fixture; the film fade does not. No new geometry or
simulation state is required. The legacy zero-detail shader retains its
separate noise scale.

### Shore smoothing, foam lace and spray

The bed under the shore is the terrain's triangle mesh, so a contour of constant
column, which is where the foam's edge and the film's fade sit, turns at every
triangle edge it crosses. That was the angular look of the shoreline foam. Within
twice the foam band, the detailed shader now measures the column on the bed
averaged over the centre and six taps on a 1.4 m hexagon of the refraction
picture (`smoothedShoreColumn`, constants in `shaders/swash_coverage.slang`). A tap is
averaged only within 1.4 m of the centre's bed height and 5.6 m of it across, so
walls, a pier's submerged face beside a deeper bed and silhouettes are rejected.
On a creased bed the steepest turn of a contour over 10 cm drops from 53° to 16°
(`unit.world_coastal_swash`). Foam on crests and in the shore band is broken into
round holes at two scales (22 cm and 75 cm) by `foamLace`, which fades each
scale to its mean before its holes fall under about three pixels. Spray droplets
are capped at 0.004 rad seen from the eye and lit from above, so one near the
camera is a fleck, not a dark facet.

![Shore at frame 80 on Vulkan, before left and after right](../../docs/design/images/ocean-shore-vulkan-ab.png)

On the RTX 5060 (Vulkan, 1920 × 1080, frame 80 of the shore take held for 120
draws), the whole water cost (frame with water shading minus frame without)
went from about 1.1 ms to about 1.35 ms. The two water pictures take 0.73 ms of
it, unchanged. Edges still follow the water mesh's 1.5 m cells where the swash
geometry meets the beach, and the foam has no thickness or self-shadowing.

Set `BEFORE` to the f3983798 sample and `AFTER` to this build, then run
`capture_wet_sand.py "$BEFORE" "$AFTER" --contour --clip`. Inspect
`frame_0053.png` and `frame_0080.png`. Omit `--clip` for timing.

The optional `--water-shore-daylight` fixture starts at noon, advances in real
time, fixes sky normalization at 1780 and moves 5 m at 1.65 m above sea level.
The default take still traverses a day. The comparison script uses this control
on both sides, the same committed grade and seed, and 120 frames at 1920 × 1080.
Build `cy_sample_world` at d44a5d0b (camera only, on c02aff73) and at the tip,
or pass the tip twice to isolate the flag. Run on Metal on the M3 Pro.

```sh
python3 samples/10-world/tests/capture_wet_sand.py "$BEFORE" "$AFTER"
python3 samples/10-world/tests/capture_wet_sand.py "$BEFORE" "$AFTER" --clip
```

The first run saves frame 53 with its manifest. The second writes PNG sequences
(compare 53 and 80 across versions) and uses FFmpeg when installed for a
side-by-side clip. Use the first run for timings. Each run checks the take
digest and validation count and reports median and nearest-rank p95 for
complete timestamp columns. The terrain draw affects whole-frame GPU time,
so the water timer alone cannot measure this change.

Budget when enabled: 61,448 bytes of CPU history including the depth cache,
30,720 extra bytes in the existing placement buffer and per draw upload,
four packed coverage lookups inside the footprint per terrain fragment in
the main and mirrored views. No additional pass, texture or per-frame
allocation. The refraction bed retains its original colour. Run the focused
swash test above for contact, held frames, decay and reset.

[Matched Metal captures at frames 53 and 80](../../docs/design/images/ocean-wet-sand-metal-ab.png)
show residual darkening at 53 and less at 80. Both versions retain angular
waterline geometry. Each M3 Pro run completed 120 frames with zero RHI
validation errors and authoritative digest `0x73CA69AA2D710384`. CPU
`stage_build_ms` median / p95 went from 1.684 / 1.808 ms to 1.843 / 2.362 ms
in this paired capture. GPU timestamps were unavailable. These measurements
do not establish a gameplay budget.

The warmup draw occurs after ocean configuration and before the first
simulation step. The ring indices already exist at that point, so the
renderer waits for positions before submitting them or sampling wet sand.
The capture test requires the warmup report and 120 populated draw records.
### Authored ocean material

A newly created Ocean exposes five additional numeric fields in the Inspector. Older files
may omit all five and retain the previous appearance. They are visual only.

| Field | Default | Range | Effect |
| --- | ---: | ---: | --- |
| `absorption_scale` | 1 | 0–8 | Multiplies the clear sea's RGB absorption coefficients |
| `scattering_scale` | 1 | 0–8 | Multiplies the clear sea's RGB scattering coefficients |
| `clarity` | 1 | 0.125–8 | Divides both optical coefficients; larger values let more light through |
| `roughness_bias` | 0 | −0.4–0.6 | Adds to wind-driven reflection roughness, clamped to 0–1 |
| `caustic_strength` | 1 | 0–2 | Scales bed caustics; zero disables them |

Load the saved `.cyworld` using `--ocean-world` and use the existing detailed-water mode
to inspect reflection roughness. The [native viewport](../../openspec/changes/preview-authored-ocean/README.md) previews the authored ocean. The scripted shoreline and dive fixtures below run in the world sample.

### Inspect contact foam

With `--water-detail --water-shore-fixture`, add `--ocean-interactions` to stamp scripted
boat-stern trails, an expanding wader contact ring, and a short splash impact ring. The
stamps feed the same world-space history advected and rendered for breaker foam. Omit
`--ocean-interactions` for the matched baseline; the toggle never changes wave displacement
or buoyancy. This fixture does not render a hull, a character, or airborne droplets.

Use `--ocean-contact-actors` instead of `--ocean-interactions` for the visible craft and
walker fixture. Their contact points use the engine water query. A dry-to-wet step
spawns a fixed six-droplet burst. The actors are scripted proxies, not player-controlled.

### Shoreline dive (experimental)

`--water-dive` requires `--water-shore-fixture` and shaded, rendered output. It affects only
the presentation camera and shader. The camera goes beneath a physical bed-and-wave fixture;
each frame logs its height relative to the sampled ocean surface and its finite crossing
fraction. The world shader integrates the submerged part of an eye ray from the body's
extinction and in-scattering. The underside uses a screen-space above-water scene copy and
angle-dependent dielectric refraction/reflection; rays beyond the critical angle reflect
instead of showing water-tinted sky.

```sh
mkdir -p /tmp/cy-water-dive
cy_sample_world --frames /tmp/cy-water-dive --water-shore-fixture --water-dive \
  --seconds 2 --fps 24 --regions 8 --seed 20260913 --width 1280 --height 720
```

This sample covers one ocean medium and uses a local plane near the camera for clipping; the
visible surface still follows the displaced mesh. Screen-space lookup can miss off-screen or
occluded objects; no underwater light shafts, bubbles or arbitrary-volume support is claimed.
### Measuring the two water pictures with Instruments (Metal)

Use the Metal System Trace GPU timeline, not the application encoder table's
CPU encoding duration, `stage_submit_ms`, or the whole command-buffer duration.
For profiling builds apply [the optional backend patch](../../docs/design/ocean-experiments/metal-encoder-labels.patch) before compiling. It exposes the graph labels `world water refraction`
and `world water reflection`. Neither includes the final water surface draw.

Name the baseline and candidate revisions in the run notes and build both with
the same profile. Apply this metadata-only encoder-label change to **both**
revisions for profiling when either lacks the label; an unlabeled trace is
not a baseline. Use the same Mac/GPU, OS, input/config/seed, camera, weather,
resolution and sample flags. Warm up and repeat the pair (alternate the run
order). Keep the traces and report all pairs, not just the best one.

```sh
BASELINE=/absolute/path/to/baseline/cy_sample_world
CANDIDATE=/absolute/path/to/candidate/cy_sample_world
OUT="$(mktemp -d)"
record_water() {
  tag="$1"
  binary="$2"
  xcrun xctrace record --template 'Metal System Trace' \
    --output "$OUT/$tag.trace" --time-limit 60s --no-prompt --launch -- "$binary" \
    --water-camera --water-detail --seconds 8 --fps 8 --width 1280 --height 720 \
    --no-frame-files --frames "$OUT/$tag-frames" &&
  xcrun xctrace export --input "$OUT/$tag.trace" \
    --xpath "/trace-toc/run[@number='1']/data/table[@schema='metal-gpu-intervals']" \
    --output "$OUT/$tag.xml"
}
record_water baseline "$BASELINE" && record_water candidate "$CANDIDATE" &&
  python3 samples/10-world/metal_trace_water.py "$OUT/baseline.xml" "$OUT/candidate.xml" \
    --warmup 5 --min-samples 60 --max-regression-pct 5
```

The 5% in this example is a gate setting, not a product budget; set a
threshold suitable for the workload and run-to-run variance before reviewing.
The parser groups active Vertex and Fragment intervals by process, command
buffer, encoder and pass name, then measures the union, excluding overlap and
idle gaps. It discards the earliest encoders of each pass, reports median
and nearest-rank p95, and rejects incomplete/mismatched pairs; inspect the
trace to verify expected captured frames before comparing. At 64 requested
frames plus startup and five discarded, the matched count should be 60.
The parser cannot verify that the two binaries or configurations match.

This route does not measure the final water shading separately: that draw
shares the main scene render encoder with non-water work. It also does not
replace the optional in-app CSV timestamp query columns; leave them blank
when the backend cannot measure them.

## Shared-field cloud capture (experimental)

Use `--reference-clouds` to draw the dome from CyberSky's existing CPU march, from the
capture eye and with the same weather, layer wind and time used by the ground shadow.
The capture skips the stand-in cloud shader. It still interpolates between dome vertices:
it is a reference for a future per-pixel GPU pass, not a real-time quality preset.

After building the sample, run these from the repository root (a graphics device is required):

```sh
mkdir -p /tmp/cy-clouds/{baseline,reference}
sample=build/dev/samples/10-world/cy_sample_world
"$sample" --frames /tmp/cy-clouds/baseline --regions 4 --seconds 2 --fps 4 --seed 20260913
"$sample" --frames /tmp/cy-clouds/reference --regions 4 --seconds 2 --fps 4 --seed 20260913 --reference-clouds
ctest --test-dir build/dev -R 'smoke.world_reference_clouds' --output-on-failure
```

Compare the corresponding frames, not different times or cameras. The smoke check also
requires the same authoritative digest in both modes. The reference deliberately rejects
`--headless` and `--budget-ms` so it cannot count as a real-time GPU result.



### Per-pixel GPU experiment

The sample consumes the engine's [volumetric cloud API](../../src/rendering/sky_gpu/README.md),
which owns the device pass and shader. The sample only adapts its own sky and reflection bindings.
`--gpu-clouds` uses one compute dispatch to reconstruct the 129 × 56 × 129
camera-local density volume, then marches the volume per sky fragment, including
the sky in water reflections. The CPU uploads the weather map and layer parameters,
not the voxels. It uses the same `CloudField` seed, coverage, advection and erosion as
the CPU oracle and the ground shadow. The visual pass lights each sample with three
multiple-scattering octaves of a two-lobe phase, a view-dependent powder term and sky light that
falls off toward the base of the layer. The default dome, CPU reference and
authoritative simulation are unchanged.

```sh
mkdir -p /tmp/cy-clouds/gpu
build/dev/samples/10-world/cy_sample_world --frames /tmp/cy-clouds/gpu \
    --regions 4 --seconds 2 --fps 4 --seed 20260913 --gpu-clouds
```

The view marches a curved altitude shell up to 60 km with a distance fade. The two-rate
grid gives 44 of 64 intervals per side to the first 20 km (about 455 m per horizontal
cell); the outer interval is coarser. The step budget follows the boundary along each ray.
A warm-up oracle checks 8,192 GPU voxels against the CPU reconstruction. The smoke test
requires occupied samples for its seeded case, all three render paths and one simulation
digest. The capture still needs aerial perspective and is incompatible with `--headless`,
`--reference-clouds` and `--budget-ms`. Temporal cloud accumulation and a matched visual
comparison against Unreal remain separate work.

The clouds combine with the detailed ocean (`--ocean-world`, `--water-detail`, the shore
fixture and `--water-dive`). Like the plain dome, the marched dome is drawn at the reverse-Z
clear plane in those views, so the sea reaches the true horizon beyond the dome's radius, and
under the dive the clouded sky crosses the water medium (the sky run's set carries the real
placement and aerial table beside the density brick). The run modes are in `sky_run.h`;
`unit.world_sky_run` checks them, `smoke.world_reference_clouds` requires the authored
ocean's horizon to stay in place when `--gpu-clouds` is added, and `smoke.world_water_dive`
repeats the dive under clouds. On the RTX 5060 (Vulkan, 1920 × 1080, whole-frame GPU median over
2 × 40 frames) the authored open sea costs 2.42 ms with the plain dome and 5.04 ms with
balanced clouds, which are marched for the sky and again for its reflection.

![The authored open sea with balanced clouds on Vulkan, frame 15: the marched dome at its own depth (left) and at the clear plane (right)](../../docs/design/images/clouds-ocean-horizon-vulkan-ab.png)


### Cumulus showcase

Capture a camera move in real simulated seconds, with bright skies and a game-authored
cumulus map rather than the demo's accelerated day cycle:

```sh
mkdir -p /tmp/cy-cumulus
build/dev/samples/10-world/cy_sample_world --frames /tmp/cy-cumulus \
    --regions 4 --seconds 2 --fps 24 --width 1920 --height 1080 --seed 20260913 \
    --gpu-clouds --cloud-showcase
```

This optional presentation profile uses a finer world-anchored lattice, 112 integration
steps and four shadow taps. It sends scene-linear sky radiance to the frame resolve and
adds view-only world-space erosion for the fine fringe; ground shadows continue to
read the shared density field. Each pixel offsets its samples within the step by interleaved
gradient noise, fixed per pixel, so rays do not cross the density lattice in lockstep; there is
no temporal reprojection. This does not change the standard or interactive modes.


With `--gpu-clouds`, add `--filter-horizon` to soften the atmospheric transition
between sky and distant ground. This optional CPU filter blends adjacent dome
rings in linear light before the clouds are drawn. It preserves the ground colour
away from the horizon and leaves the cloud sampling budget unchanged. Banding inside
the clouds is handled by the per-pixel sample offsets, not by this filter. The default
and reference paths are unchanged.

### Game quality and measurements

Use `--cloud-quality performance|balanced|cinematic` with `--gpu-clouds` to choose
a resource and view-step budget. The ordinary GPU-cloud mode defaults to balanced;
the authored showcase defaults to cinematic. Either override keeps the same weather,
light, the camera path and authoritative simulation.

| Profile | Density lattice | Max view steps | Light samples |
| --- | ---: | ---: | ---: |
| Performance | 97 × 40 × 97 | 48 | 2 |
| Balanced | 129 × 56 × 129 | 64 | 2 |
| Cinematic | 193 × 64 × 193 | 112 | 4 |

```sh
python3 samples/10-world/benchmark_cloud_profiles.py \
    --sample build/dev/samples/10-world/cy_sample_world --output /tmp/cloud-profiles.csv
```

The benchmark renders three rotated 48-frame runs per profile at 1080p, without writing
frames. Its p95 and worst values are **whole-frame** times on that workload, not cloud
rendering alone. Cloud input preparation is also reported separately, already included
in build time. A blank cloud compute GPU time means this device did not provide usable
timestamps; it is not zero. Performance on full game maps, physical mobile devices,
and under camera or weather stress requires its own measurement. Whole-frame GPU times for
each tier against the default dome, measured on Vulkan at 1080p, are in the
[volumetric clouds guide](../../docs/guides/volumetric-clouds.md#4-quality-tiers-and-what-they-cost).


### Authoring cloud cover and shadows

These options are independent from `--cloud-quality`:

- `--cloud-cover clear|few|broken|overcast`: authored sky presets; omit it for the existing
  weather driver (or the showcase's authored cumulus banks).
- `--cloud-coverage 0..1`: change the weather map's mean coverage. It is an authoring
  weight, not a screen-percentage measurement or a change to the weather simulation.
  Zero clears the volume. The renderer then dispatches one workgroup to invalidate the
  header instead of rebuilding the density grid.
- `--cloud-ground-shadow off|neutral|soft|defined`: projected direct-light shadow on
  terrain, foliage and water. Soft uses a coarser field and gentler transmission curve;
  defined uses finer cells and stronger contrast. Off disables projection, not the
  global attenuation already present in sky lighting.
- `--cloud-self-shadow neutral|soft|defined`: light and dark regions *inside* the clouds.
  Alters contrast with the same light samples and leaves opacity unchanged.

For example, use `--gpu-clouds --cloud-cover overcast --cloud-ground-shadow soft --cloud-quality balanced`.
The cover and self-shadow controls require the GPU cloud mode. Both can also be used
with `--cloud-showcase` for a comparable camera move at constant light.
