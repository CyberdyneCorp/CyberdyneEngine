# Keep the uploads between frames out of the frame ring

## Why

`fix-ui-atlas-upload-frame` found that an upload which runs a device frame of its own — `begin_frame`,
submit, `wait_idle`, `end_frame` — between two of the host's frames advances the RHI's frame ring
behind the host's back: the host's next frame runs in the slot its previous one used, and what a frame
retired is freed one host's frame later instead of `frames_in_flight`. On the RTS battle that lost the
device. The change fixed `UiRenderer::upload_atlas` and left eight more places that did the same, on
the ground that they run at creation, before the first frame.

They do not all. A mesh or a material first seen in the middle of a game uploads its texture then
(`MaterialTextureTable`); the editor's viewport uploads a GI view's image each frame it draws one from
the processor (`GiDebugOverlayTexture`); turning the GI on, or rebuilding it, builds its structures
(`GpuGiFrame`).

No device loss has been traced to these eight. This removes the known hazard, not a known crash.

## What changes

- **`execute_between_frames`** (`cy/rendering/graph/upload.h`): execute a graph and wait for it without
  a device frame. It is the only way the rendering modules now do this.
- The eight call sites use it: material textures, the decal table, grading's table, the irradiance
  volume, lightmaps, the GI debug overlay, the LTC table and the GI's structure build.
- **`MaterialTextureTable` keeps its staging buffer** between uploads, up to 96 MiB. The frames an
  upload used to run also freed the staging of the uploads before it; a level that loads its textures
  one at a time runs none, and would otherwise hold every texture's staging at once.
- Tests: `integration.table_uploads` (seven modules, null device, every leg), a case in
  `smoke.vulkan_frame` for the retirements and one in `smoke.gi_gpu_probe_quality` for the structures.

## Impact

No signature and no result changes: a table is still on the device when its upload returns. A host's
frame n runs in slot n modulo the frames in flight whatever is uploaded between frames. What an upload
retires is freed when the host's frames have come round, so later than before.

`samples/12-beauty` draws stills with device frames of its own for its uploads, and is unchanged: it
has no frame loop for them to disturb.
