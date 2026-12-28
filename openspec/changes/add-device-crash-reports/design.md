# Design

## The markers

| Backend | Pass markers | Draw-group markers | The driver's account |
|---|---|---|---|
| Vulkan with `VK_AMD_buffer_marker` | the extension's write, before and after | the same, inside the render pass | `VK_EXT_device_fault` |
| Vulkan without it | `vkCmdFillBuffer`, behind a barrier for "completed" | none | `VK_EXT_device_fault` |
| D3D12 | `WriteBufferImmediate`, marker in and out | the same | DRED page faults, the removed reason |
| Metal | the command buffer's encoder execution status | none | the command buffer's error |
| Null | written by the host as it "executes" | the same | none |

A **draw group** is what a pass draws or dispatches with one pipeline. Marking every draw would cost
a write each and name nothing more: the report names the pipeline.

**Every word is written once.** The first version kept one pair of words for a pass's current group
and rewrote it at each bind. Synchronisation validation refused it on two drivers: a second write
needs a barrier, and a render pass admits none. So each group has its own pair, up to 64 a pass.
Past that the report lists the pipelines and says which group it cannot tell.

**A word holds the pass's serial**, which is not reused while its record lives. A word with another
value is an earlier pass's (this one has not begun) when the slot agrees, and torn when it does not.

**The first group not completed is named, not the last begun.** The device reads ahead: it can have
reached the fifth pipeline with the third still drawing.

## The most likely pass

The oldest pass begun and not completed, over all queues. If none was running, the first that had
not begun: the device stopped in the barriers or the wait before it. If all had completed, the last
of them, and the report says the loss is outside the render graph.

## The end of a wait

Waits are cut into slices. A device is hung when, for the whole limit, no queue's timeline moved and
no marker changed, with work submitted and not completed. A slow frame keeps moving markers, so it
is not taken for a hang. `vkDeviceWaitIdle` takes no limit, so the timelines are waited for first.

## What the player sees

The report is written before the error returns, so it exists whatever the game does next. The play
host then shows the system's own message box, which needs no device. A run nobody watches (headless,
scripted, limited in frames) gets the same words on stderr and never a box.

## Not chosen

- **`VK_NV_device_diagnostic_checkpoints`**: NVIDIA only, needs a live queue to read, and the card
  tested has the AMD extension too.
- **A report from inside the crash handler**: a lost device is not a signal. The report is written in
  ordinary code, by the thread that saw the loss.
