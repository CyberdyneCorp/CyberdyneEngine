# When the graphics device is lost

A graphics driver takes the device away from a program when the card hangs, when a shader reads
memory it must not, or when the driver itself resets. The game cannot go on. What it can do is say
what the card was doing, and that is this guide: the report, how to read it, and how to make one
without hurting a card.

## Reading the report

It is a crash report like any other, in the same directory, named `crash-<pid>-<time>-graphics.txt`:

```
just diagnose-crash                        # the newest report in the crash directory
just diagnose-bundle --crash <report>      # pack it to send
```

The `[graphics]` section starts with the diagnosis:

```
gpu_loss: the graphics driver reported the device lost
gpu_reason: VK_ERROR_DEVICE_LOST (-4) from vkWaitSemaphores
gpu_likely_pass: "shadows" on graphics, frame 796, running
gpu_likely_because: the oldest pass the device had begun and not completed
gpu_likely_pipeline: "shadow foliage" code=0x... shader="foliage.slang"
gpu_likely_draw_group: 2 of 3
```

| Field | What it says |
|---|---|
| `gpu_loss` | the driver reported it, the device stopped making progress, or it was `SIMULATED` |
| `gpu_likely_pass` | the render-graph pass, its queue, its frame and its state |
| `gpu_likely_because` | why that pass, so you can disagree |
| `gpu_likely_pipeline` | the pipeline, or how many it could be when the device marks passes only |
| `gpu_fault` | the driver's own account, with addresses, where it has one |
| `gpu_device`, `gpu_driver` | the card, and the driver's version in the driver's words |
| `gpu_memory` | used and budget at the loss. Used near the budget is worth a look first |
| `gpu_queues` | per queue: submitted, completed, and the last pass of each |
| `gpu_passes` | every pass from the oldest unfinished frame on: completed, running, not begun |
| `gpu_graph` | what each of those passes binds, reads and writes, and the barriers before it |

**The likely pass is a suspect, not a verdict.** The device overlaps work, so two passes can be
running. A shader that writes out of bounds in one pass can hang the next. `gpu_passes` shows every
pass that was running. `gpu_graph` shows what the suspect read, and so who wrote it.

- **`not-begun`, and "no pass was running"**: the device stopped in the barriers or the wait before
  that pass. Look at its `barrier before it` lines.
- **`completed`, and "outside the render graph"**: presentation, or an upload.
- **`unreadable`**: a marker held neither this pass's value nor an earlier one's. The raw words are
  printed.

Names lose their directories before they are written: a pipeline named after a file keeps the file's
name only.

## What the player sees

A game under [the play host](playing-a-game.md) shows the system's own message box: what happened,
what to try, and where the report is. The box needs no graphics device. A headless, scripted or
frame-limited run prints the same words on stderr and waits for nobody. The game then ends. Nothing
rebuilds the device.

Any program that installs the crash handler gets the report. One that installs none still gets the
error, and a line in its log that names the pass.

## It never hangs

Every wait on the device goes through one function. It ends when nothing on the device has moved for
ten seconds: no queue's timeline and no marker. That limit is
`DeviceDescription::hang_limit_ns`, and it is two minutes on a software device. A slow frame keeps
moving markers, so it is not taken for a hang. After a loss every submission, wait, acquire and
present fails at once.

## Making one

`CY_RHI_LOSE_DEVICE=<submission>[:<passes completed>[:<draw group>[:torn]]]` works in any program,
a packaged game included:

```
CY_RHI_LOSE_DEVICE=40:2 ./my-game --play
```

The fortieth submission finds the device lost, with two of its passes done and the third running.
**The card is not touched**: the submission is never handed to the driver. The markers are written as
a device that stopped there would have left them, and everything after that is the real path. The
report says `SIMULATED`.

Do not make a real hang on a card a desktop is using. The driver resets it for every program.

## What it costs

About 0.02 ms of a 5.7 ms frame on the card, so markers are on by default. Measured at 1080p on an
RTX 5060, the levels interleaved, device time a frame:

| Level | Beauty scene, 8 rounds | First-person game, 12 rounds |
|---|---|---|
| `off` | 5.71 ms | 5.01 ms |
| `passes` | 5.74 ms | 5.03 ms |
| `draws` (the default) | 5.73 ms | 4.94 ms |

The game's runs differ by more than the levels do. A device without `VK_AMD_buffer_marker` marks
passes with a fill behind a barrier: 0.03 ms in the beauty scene, with the extension refused on the
same card. The processor's cost was not settled, because the machine was busy: recording took 0.05 ms
longer with `draws`, paired by round, where runs of one level differ by 0.45 ms.

`CY_RHI_MARKERS=off|passes|draws` sets the level for one run, and `DeviceDescription::markers` for a
program.

## What each backend can say

| | Vulkan | D3D12 | Metal |
|---|---|---|---|
| Passes | yes | yes | yes, from the command buffer's encoder status |
| Pipelines inside a pass | with `VK_AMD_buffer_marker` (NVIDIA and Mesa have it) | yes | no: the report lists the pass's pipelines |
| The driver's account | `VK_EXT_device_fault` | DRED page faults, the removed reason | the command buffer's error |
| Run | RTX 5060, UHD 770, lavapipe | **not run** | **not run** |

The D3D12 and Metal halves are written against their headers and were neither compiled nor run on
their own platforms. No real loss has been observed on any backend.

## The suites

| Suite | What |
|---|---|
| `unit.rhi` | the report from marker states a test chose: every state, several queues, slots reused, torn words, a cut report, the hang watch |
| `integration.render_graph_scale` | a frame that loses the null device, and every call after it |
| `integration.device_loss_null`, `smoke.device_loss_vulkan` | a program that loses its device, its report read by `crash_inspect.py` and packed by `bundle.py`, with no path in it |
| `smoke.vulkan_frame` | the markers under synchronisation validation, with frames overlapping |
| `unit.play_host` | the player's words, and who gets a dialogue |
| `smoke.ship_games` | a packaged game played, its device lost, its report read back |

## Pitfalls

- **Name your pipelines.** The report can only repeat `description.name`.
- **A marker is written once.** Writing a word twice in a pass needs a barrier that a render pass
  does not admit. Synchronisation validation catches it.
- **Work outside the render graph is not marked.** A loss there names the last pass completed.
- **Two programs, one card.** A loss another program caused is reported by every program using the
  card. If all the passes look innocent, ask what else was running.
