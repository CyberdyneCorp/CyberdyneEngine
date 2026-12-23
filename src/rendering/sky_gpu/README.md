# Volumetric clouds for game renderers

Link `cy::rendering-sky-gpu`. The CPU atmosphere and `CloudField` remain available
separately through `cy::rendering-sky`. No ECS components, terrain, scene format, weather
producer, sample executable, asset, or tone mapper is required by the device pass.

1. Own a `cy::rendering::sky::CloudDensityPass` per independently rendered view and each
   in-flight frame slot used by that view. Call `supported(device)` and `create(device, settings)`.
   Settings control the near and far ranges, lattice dimensions, and weather-map capacity.
2. Once that slot's previous submission is complete, call `prepare(frame)` with your
   `CloudField`, camera in the field's metre coordinate system, planet radius, time and cloud
   quality. It uploads only weather and parameters. Supply a null field to render no clouds.
3. Add `pass.declare(graph)` before the sky consumers. Bind `pass.volume()` as an integer storage
   buffer and declare the returned graph resource with `FragmentStorageRead` in the sky pass and
   any reflection pass that samples it. Do not prepare again until the slot's GPU work completes.
4. Import `cy.volumetric_cloud` in your shader and implement `ICyCloudBrickSource::word(uint)`
   over your bound buffer. Call `cyMarchCloudBrick` with a unit view ray, clear sky in scene-linear
   light, unit vector toward the sun, and your directional and ambient radiance. The engine helper
   returns scene-linear RGB; the game owns exposure, tone mapping, depth and reflection policy.
   A high-quality view may use `cyMarchCloudBrickWithBudget` with up to 112 steps, four shadow
   taps and a stable horizontal camera origin for world-space fringe detail. Give it
   `cyCloudRayOffset(pixel)` from the fragment's pixel coordinates: each pixel then places its
   samples at a different point within the step, so distant clouds show fine dither instead of
   wood-grain bands. The offset is fixed per pixel and never depends on the frame number.

Both marchers turn the optical depth toward the sun into sunlight with three
multiple-scattering octaves, darken thin samples with a powder term when the view looks
away from the sun, and let sky light fall off toward the bottom of the layer, most under
optically thick clouds. Looking toward the sun increases direct scattering where both the
sun and camera paths still transmit light. The opacity integral weights this contribution,
so empty space adds no light. All tiers reuse their existing shadow samples and keep the
same view extinction.

Set `anchor_to_world` to align the near lattice to world cells as the camera moves.
This reduces re-sampling drift, but is not a substitute for temporal cloud reconstruction.

Use `cloud_render_profile(tier)` to set the density dimensions and the matching shader
view-step budget together. Start with `Performance` on constrained hardware, `Balanced`
when detail matters, and reserve `Cinematic` for captures or a separately measured
budget. Callers own any policy for quality changes and must retire the old in-flight
instance before switching its density volume.

For art direction, use CyberSky's `cloud_cover_recipe` or author your own `CloudField`.
The recipe selects layers and the map's starting coverage; it does not select a render tier.
Use `CloudGroundShadowStyle` on the field producer for projected ground shadows and the
optional shader shadow style (neutral, soft or defined) for contrast inside cloud volumes.
A clear field dispatches only one workgroup to clear the volume header.

A build with no shader compiler uses the checked-in Metal and Vulkan kernels. Unsupported
backends should stay on the game's existing fallback. Game views leave diagnostic `readback` off and the brick stays GPU-local. To compare a test
frame, enable staging in the description and call `declare(graph, true)` for that frame only.
The device must outlive every pass; release the pass after GPU work is idle. This is an opt-in
renderer integration, not an automatic change to existing scenes.

`render.cloud_density_pass` uses an independently authored map and camera without the world
sample, including a weather map whose edge is not a power of two seen from negative coordinates.
The world demo exercises the full fragment path and water reflections. The
[volumetric clouds guide](../../../docs/guides/volumetric-clouds.md) has the measured cost of each
tier on Vulkan and the remaining gaps. Temporal cloud
reprojection, authored scene tooling and native runtime verification beyond the tested backends
are separate milestones.
