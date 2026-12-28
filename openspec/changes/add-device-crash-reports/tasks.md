# Tasks

## 1. The engine

- [x] 1.1 `CrashSignal` carries sections and a file suffix, and the process knows its last report
- [x] 1.2 The journal: a record per pass, the marker words, their reading (`device_journal.h`)
- [x] 1.3 The report from the journal and the driver's account (`device_loss.h`)
- [x] 1.4 The render graph names each pass, its resources and barriers, and marks its begin and end
- [x] 1.5 Vulkan: markers, bounded waits, `VK_EXT_device_fault`, the driver's own version string
- [x] 1.6 The null device: the same, executed by the host
- [x] 1.7 `CY_RHI_LOSE_DEVICE` and `CY_RHI_MARKERS`

## 2. The game

- [x] 2.1 The play host ends and tells the player, and waits on nobody when nobody watches
- [x] 2.2 The presenter marks overlapping frames, which it used to leave unmarked

## 3. The reader

- [x] 3.1 `crash_inspect.py` prints the diagnosis, the queues and the unfinished passes

## 4. Written and not run

- [ ] 4.1 D3D12: build it with MSVC and lose a device with `CY_RHI_LOSE_DEVICE`
- [ ] 4.2 Metal: the same on a Mac

## 5. Proof

- [x] 5.1 The report from chosen marker states, on several queues, torn, cut and reused (`unit.rhi`)
- [x] 5.2 A program's loss read back, with no path in it, on the null device, lavapipe and two cards
- [x] 5.3 A packaged game's loss, played drawn (`smoke.ship_games`)
- [x] 5.4 The faults put back and caught (`evidence/falsification.txt`)
- [x] 5.5 The cost at 1080p, markers off against on, interleaved (`evidence/cost.txt`)
