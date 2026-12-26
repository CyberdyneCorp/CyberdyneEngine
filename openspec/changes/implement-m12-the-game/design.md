# Design — M12, The Game

## The defect register

Every defect the slice finds is repaired in a change carrying a **regression test** that fails
without the repair. This table is the register the gate reads: a defect row with no named test is
the state `m12:defects-carry-their-regression-test` refuses.

**A defect found in a row recorded Complete is a finding about the ladder**, not only about the
code — the `Tier when found` column is there so that stays visible rather than being absorbed into
a fix.

| ID | Defect | Row | Tier when found | regression test |
|---|---|---|---|---|
| D1 | The baked mesh kept no distance from a wall with a flat top, and a radius of one cell eroded nothing: units walked through the sides of walls | `navigation` | working | regression test "an agent is kept its radius from a wall whose top is flat, on either back end", `integration.navigation_build` |
| D2 | Finding the nearest polygon measured every polygon of its tile: 17 ms of a tick for 200 units | `navigation` | working | regression test "find_nearest looks only at the polygons its extents reach", `integration.navigation_build` |
| D3 | An agent that stood kept the velocity it was pushed with, and others walked through it | `navigation` | working | regression test "an agent that stands is walked round as one that stands", `integration.game_backend_navigation` |
| D4 | A flow field joined the two sides of a thin wall, and cells that touch at a corner | `navigation` | working | regression test "a field over cell centres never steps between two cells that touch at a corner", `integration.navigation_fields` |
| D5 | A packaged game copied every frame's picture back to the host and never read it: 3 ms at 1080p | `build-and-packaging` | working | regression test "authored frame copies its picture back only for who looks at it", `smoke.editor_authored_frame_vulkan` |
| D6 | Play in the editor gave its solver less room for bodies than the package has, so a world could play in one and not the other | `gameplay-framework` | working | regression test "the solver has room for two bodies on each node, and the trees", `integration.authored_play` |
| D7 | `Ctrl+D` was bound to a command that did not exist | `editor-rust-application` | complete | the `duplicate` regression tests of `cy-editor-services` |
| D8 | A character was baked as an obstacle where its author put it, and rows of them shut each other in: 41 of 200 never arrived | `navigation` | working | regression test "editor runtime: a model posed by a skeleton is not baked as ground", `integration.editor_window_navigation` |
| D9 | The last of a group walked into those who stood, and one could stop inside another: the last of 200 took 40 s | `navigation` | working | regression tests "one sent where another stands goes to the place beside it, and pushes at nobody" and "one whose place is taken as it comes stands beside whoever took it", `integration.game_backend_navigation` |
| D10 | The last of a group could wait half a minute more in a doorway the others fill, or never stand; in which march depended on how the machine rounds: 37 of 800 were late on the strategy game's map, and the smoke's on arm64 | `navigation` | working | regression tests "the last through a doorway the others fill stands", "one that touches another does not wait for places it cannot get to" and "one in a crowd without room soon stops trying places", `integration.game_backend_navigation` |

### Capability gaps: closed by step 1

A project made in the editor had none of these, and `order-an-army-in-an-authored-game` adds each with its test:
the pointer and the size of the picture, a cursor that is free, an interface drawn over the game, selection marks
in Play and the package, one order for a group of agents, copies of an entity in a grid, and a wheel in a
recorded hand.

### Capability gaps: open

Declared, not fixed. The step that meets each first is named.

| Gap | Met by |
|---|---|
| `Spawn` is not available to a project's game, and an entity made while playing would not be drawn | Step 2: a barracks makes soldiers |
| One shadow map is fitted to the whole world, so more ground means coarser shadows. A map of 96 m in 288 m of terrain hid the terrain's edge, and the soldiers lost their shadows | Step 2: fit the shadow to the view, then carry the ground on past the map |
| The system may move the game's thread to one of a processor's slow cores: 25 to 41 of 1,250 frames over 16.7 ms, 0 and 2 when kept to the fast ones | M13 |
| A posed model takes no material graph, so two factions cannot wear two colours | Step 3 |
| The fog of war is not reachable from a project | Step 3 |
| An agent sent alone, not in a group, can still be pushed off the mesh by the others; avoidance is soft for all | Step 3: fights are crowded |
| A crowd fills from its near side as well as its far one, so the last arrive slowly: of 200 sent through the pass, 162 stand after 22 s and the last after 35 s, or 42 s in the worst of 2,000 marches | Step 3 |
| A flow field is rebuilt whole when the mesh changes, and the mesh does not change while playing | Step 2: a building is an obstacle |
| The ABI has no strategy camera; the game drives the camera's pose itself | none yet |
| The picture keeps the size the window started with, and is letterboxed after | M13 |
| Play in the editor runs one tick for each frame drawn, so a slow frame is a slow game | none yet |
| A free cursor in a window is not kept in it, so an edge of the picture is easily overrun | M13 |
| Posed models are not batched: 600 draws for 200 soldiers in view | M13 |
| Each frame waits for the device before it returns, so the CPU's and the GPU's times add up | M13 |
| Nodes are looked up one after another when they are drawn: fine at 200, not at 2,000 | M13 |
| A prefab's instance cannot be duplicated | none yet |
| A script of editor commands names an entity by its identity only | none yet |

## Why the register is a table and not prose

The gate counts rows and counts tests, and requires the two to be equal. A paragraph saying "we
fixed several issues" is the shape this ladder has refused eleven times: a claim no machine can
check. The register is deliberately mechanical.

## Reuse the playable Swift skirmish before adding a new one

The repository already has a playable Swift skirmish in
[`samples/13-rts-api`](../../../samples/13-rts-api/README.md). It has command-log replay,
a two-process loopback match, side-specific fog, and victory/defeat logic. These are useful
starting points, not acceptance evidence for the M12 workload. Reuse its Swift behaviours,
input fixtures and online harness; do not build a second lobby, command log or camera for M12.
The proposed `samples/12-rts` artefact must remain independently identifiable and runnable,
even where it shares code with the existing sample.

| Existing evidence | What it does not establish |
|---|---|
| `integration.rts_api_play` runs scripted SDL input headless and checks replay determinism | Both terminal outcomes for the M12 map, or a match that exercises the economy |
| `integration.rts_api_online` runs a host and joiner as separate processes, compares digests and replays the joiner's command log | Determinism for the same M12 scenario at the target unit count, or a live match across two architectures |
| `smoke.rts_api_play` exercises a complete skirmish on a graphics device and measures frame time | The budget with 200 moving units; a skipped device test is not evidence |
| Navigation and physics sweeps exercise a 20,000-agent flow-field workload and the fixed-step Physics stage separately | Both behaviours together, under the M12 game workload |

## What the slice is scoped to exercise

A capability is not accepted here merely because a component test passed or an existing demo
looks similar. The slice must exercise these behaviours together on one map:

| Clause | Row it drives | Evidence the M12 slice still owes |
|---|---|---|
| 200 units ordered across one map | `navigation` | Verify the units consume a shared flow field in the running game; do not substitute 200 independent path queries |
| Units drawn at unit count | Culling and virtual geometry | Record draw counts, frame cost, preset, hardware and build alongside the 200-unit scene; compare the frame result to the 16.7 ms budget |
| Fog of war, economy and victory rule | `gameplay-framework` | Exercise earned and spent resources, observe distinct visibility for each side, and reach both win and loss from a new game using scripted inputs |
| Two clients, one seed | `simulation-and-determinism` | Compare canonical tick digests for two processes playing the same M12 scenario; preserve the command log, test a changed command separately, and record the architectures actually run |
| Physics under load | `physics` | Prove the fixed-step path stays deterministic under the game workload rather than citing the isolated Physics-stage test |

Start with the headless scenario and its resource/terminal-state assertions, then reuse the
loopback harness for the same scenario. Add the device frame budget after the gameplay workload
is stable. Do not tick an M12 gate from this inventory; M11.e is the entry gate and the new
tests and measured artefacts are the exit evidence.
