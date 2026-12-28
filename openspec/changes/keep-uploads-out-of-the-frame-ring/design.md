# Design: one way to submit between two frames

## Why not the next frame's graph, as `upload_atlas` does

`upload_atlas` stages its texels into the next frame's own graph. That is right for a page that is
re-made while a game runs, because it also avoids the wait. Here it would change every module's
contract: a lightmap's or a material's `upload` promises that the image can be sampled when it returns,
and each host would have to declare one more pass per module, in the right place, in every frame. The
bisection in `fix-ui-atlas-upload-frame` has the line this rests on: the same graph submitted WITHOUT its
`begin_frame`/`end_frame` was clean.

## Why a submission needs no frame

- Command buffers come from the slot the last `begin_frame` chose. Its pool is reset when the ring comes
  back to it, after waiting for the last value that slot signalled on each queue — this submission's.
- `wait_idle` returns before the caller gives its staging back, and a buffer given back is freed by the
  retirement queue as any other, `frames_in_flight` of the host's frames later.
- The null, Vulkan, Metal and D3D12 devices all record and submit outside a frame. Metal keeps command
  buffers per slot as Vulkan does; D3D12 recycles them at the next `begin_frame`, after an idle wait.
  Only Vulkan and the null device were run for this change.

## What it does not guard

`begin_frame` refused a second open frame, so an upload called inside the host's frame failed. A
submission is not refused there. The headers say to call it between frames, as they did.

## The staging buffer

Kept at one and a half times the size asked for, so that slowly growing sizes do not each make another,
and never beyond 96 MiB: a 4096 x 4096 RGBA8 chain is 85 MiB. A batch larger than that gives its buffer
back at once.
