# Leave a report when the graphics device is lost

## Why

`diagnostics-profiling-and-crash`, "Graphics device diagnostics", asks for an artefact that names the
pass and the pipeline the device was in when it was lost. Nothing wrote one. A game whose device was
lost printed `vkWaitSemaphores` and closed, and issue #235, a device timeout in the third-person game
on an RTX 5060, could not be diagnosed from what it left.

The markers that existed could not have helped. One set of slots was shared by every frame, so the
second frame in flight overwrote the first one's, and a game with two frames on the device turned
them off. Nothing read them back.

## What changes

- **The device marks what it runs.** Each render-graph pass has words of its own in host memory: one
  written when the device reaches the pass, one when it has completed it, and a pair for each
  pipeline the pass binds. Overlapping frames never share a word.
- **The host keeps what each pass is**: its queue, frame, submission, pipelines, shaders, resources
  with their states, and barriers. 512 passes, allocated with the device.
- **A lost device writes a report** in the crash report's format and directory, named
  `crash-*-graphics.txt`. The diagnosis comes first: the pass and the pipeline most likely
  responsible, and why that one.
- **No wait outlives the device.** A wait with no limit of its own ends when nothing on the device
  has moved for ten seconds (two minutes on a software device), and that is a loss too.
- **After a loss every call fails at once.** The game ends, and `samples/play` tells the player.
- **A loss can be asked for**, with `CY_RHI_LOSE_DEVICE`, in any program and a packaged game too. It
  is made at the API: the submission is not handed over and the card is not harmed. The report says
  it was simulated.
- `VK_EXT_device_fault`, D3D12's DRED and Metal's encoder status are added to the report where the
  driver has them. None is required.
- `DeviceCapabilities::driver_version()` is the driver's own string on Vulkan. NVIDIA's 580.95.05 was
  reported as 580.380.320.

## Not in this change

- **Recovery.** No specification asks for a game to go on after a loss, and nothing here rebuilds a
  device.
- **A real loss.** No card was hung. Every loss tested is simulated, but one: on the software
  device a queue is left waiting for a signal that never comes, and the wait itself finds it.
- **D3D12 and Metal were not compiled or run.** Both are written against their headers.
