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
| D11 | A node destroyed in Play went on being drawn, and one its author had hidden or disabled was drawn and ran | `gameplay-framework` | working | regression tests "what is destroyed is not drawn, and Stop has it back" and "a node its author hid or disabled is so from the start of Play", `integration.gameplay_play` and `integration.authored_play` |
| D12 | An agent on a path of its own never looked at the mesh again, so it walked through an obstacle put across its way | `navigation` | working | regression test "one on its way goes round an obstacle put across its path", `integration.game_backend_navigation` |
| D13 | The queue of path searches kept every query ever made, and those of agents that were gone: memory that grew with the length of the game | `navigation` | working | regression tests "a queue forgets the queries that are done with, and only those", `unit.navigation`, and "the query of an agent that is gone is taken back", `integration.game_backend_navigation` |
| D14 | A behaviour that made another from its own callback left the dispatch reading memory that had been freed | `native-abi` | working | regression test "a behaviour makes others from its own step, and they take part from the next", `unit.abi` |
| D15 | The place of a behaviour that was gone was never used again | `native-abi` | working | regression test "the slot of a behaviour that is gone goes to the next, which waits its turn", `unit.abi` |
| D16 | Every object that came or went while playing cut the picture's history: a flash of noise at each one trained | `temporal-rendering` | working | regression test "authored frame drops its history when the picture changes and only then", `smoke.editor_authored_frame_vulkan` |
| D17 | What a game may take away, and what is only a pattern to copy, was baked as ground, and its hole stayed | `navigation` | working | regression test "editor runtime: what may go away is not baked as ground", `integration.editor_window_navigation` |
| D18 | What a character wears was baked where it stood: forty workers' hats were forty floors in the air with no way down, and four of them could not leave | `navigation` | working | regression test "editor runtime: a model posed by a skeleton is not baked as ground", `integration.editor_window_navigation` |
| D19 | Escape paused every packaged game, so nothing that one had open could be closed with it | `input-and-actions` | working | regression test "Esc pauses, unless a tool the game has open closes on it", `unit.play_host` |
| D20 | Whoever was sent past a crowd that stood across the way, alone or in a group, stopped at it for ever, still "on its way": a recruit whose rally point was behind the army never got there | `navigation` | working | regression tests "one a standing crowd has stopped passes through it, then avoids others again" and "a group that a standing crowd has stopped passes through it", `integration.game_backend_navigation` |
| D21 | The floor nearest to a node was taken for the one it stood on. A model's node is its middle, so beside a rock of 0.9 m that was the rock's top: a recruit was lifted onto it and could not leave | `navigation` | working | regression test "one that stands beside a rock is on the ground, not on the rock", `integration.play_navigation` |
| D22 | An obstacle marked the polygons whose centre it covered, whole. A bake by Recast has them larger than a house on open ground, which so stood in nobody's way, or took ground that it was not on. The engine's own bake, which the sample uses, has one for each cell | `navigation` | working | regression tests "a house on open ground is walked round, along its own walls", `integration.navigation_carve`, and "a house on open ground is gone round, wherever on it", `integration.play_navigation` |
| D23 | `navigation.obstacle.add` given `shape.half_extents` kept the radius that a new obstacle has, and with a radius the engine takes it for a cylinder: a barracks of nine metres was a post of one, and workers walked through it | `navigation` | working | regression test `an_obstacle_given_half_extents_is_a_box`, `cy-editor-services` |
| D24 | A group's field had cells of its own size, laid across those of the mesh, and what each may be off by added up: at the end of a wall a soldier was pressed 4 cm into it | `navigation` | working | regression test "nobody of a group cuts the end of a wall", `integration.game_backend_navigation` |
| D25 | The whole way of a group was searched in the update of the order: a frame of 16 to 22 ms on the strategy game's map, and another whenever a building came or went under it | `navigation` | working | regression test "an order across a large map holds no update up", `integration.game_backend_navigation` |
| D26 | A building that came or went had the tiles it touches, and those beside them, taken apart and joined anew, whole: up to 8 ms of a tick for a barracks on the strategy game's map | `navigation` | working | regression test "a house that comes or goes costs what lies along its walls, not its tiles", `integration.navigation_carve` |
| D27 | An agent on a path of its own went wherever the others pushed it, off the mesh too, and stayed there | `navigation` | working | regression test "one that is pressed at the edge of the mesh stays on it", `integration.game_backend_navigation` |

### Capability gaps: closed by step 1

A project made in the editor had none of these, and `order-an-army-in-an-authored-game` adds each with its test:
the pointer and the size of the picture, a cursor that is free, an interface drawn over the game, selection marks
in Play and the package, one order for a group of agents, copies of an entity in a grid, and a wheel in a
recorded hand.

### Capability gaps: closed by step 2

`gather-and-build-in-an-authored-game` adds each with its test: copies of an authored node made and removed by a
project's game while it runs, with their behaviours, bodies, agents and models; nodes shown, hidden, enabled and
disabled; obstacles that come and go, with agents sent round them; and an agent that passes through others.

### Capability gaps: closed by step 3, its first part

`fight-in-an-authored-game` adds each with its test: health, damage, range, cooldown and orders to attack, stop and hold
for a project's game, under the lockstep session's rules; sides that block each other; and a tick in which a hundred
die or a dozen buildings fall within the frame's time.

### Capability gaps: closed by step 3, its second part

`fight-in-an-authored-game` adds each with its test: shots that fly and hit when they arrive; health that a game gives
back; an attack that goes on when its target has fallen; the fog of war for a project's game, over its terrain, in the
editor's Play and in the package; and bars over whoever is hurt. Two sides wear two colours through imported materials.

### Capability gaps: closed by step 4

`play-against-an-opponent` adds each with its test: a game that asks its host to start over or to end (ABI 1.27,
`play_request`), and an authored level's navigation baked without the editor's window. Whether units should fight by the
fog is decided there: they fight by their own sight, which never reaches past the fog they open themselves, and the two
rules that did give something away, a building's site and an attack on somebody who hides, are the game's and closed.

### Capability gaps: open

Declared, not fixed. The step that meets each first is named.

| Gap | Met by |
|---|---|
| One shadow map is fitted to the whole world, so more ground means coarser shadows. A map of 96 m in 288 m of terrain hid the terrain's edge, and the soldiers lost their shadows | Not step 4, which did without: fit the shadow to the view, then carry the ground on past the map |
| The system may move the game's thread to one of a processor's slow cores: 25 to 41 of 1,250 frames over 16.7 ms, 0 and 2 when kept to the fast ones | M13 |
| A posed model takes no material graph: two sides wear two colours through an imported material each | none yet |
| A button's text begins at its very edge, whatever padding its layout has | Step 4, with a space or two before the text |
| All who walk share a tick's budget for finding ways, so what one side does can hold up another's units by a tick or two | Step 4; none yet |
| The tick in which a whole army is sent off takes twice the others: 11.5 to 12.2 ms instead of about 6 with 200 a side, and its frame 17.2 to 18.4 ms | Step 4 (`evidence/cost.txt`); none yet |
| A crowd fills from its near side as well as its far one, so the last arrive slowly: of 200 sent through the pass, 162 stand after 22 s and the last after 35 s, or 42 s in the worst of 2,000 marches | Step 3 |
| The ABI has no strategy camera; the game drives the camera's pose itself | none yet |
| The picture keeps the size the window started with, and is letterboxed after | M13 |
| Play in the editor runs one tick for each frame drawn, so a slow frame is a slow game | none yet |
| A free cursor in a window is not kept in it, so an edge of the picture is easily overrun | M13 |
| Posed models are not batched: 600 draws for 200 soldiers in view | M13 |
| Each frame waits for the device before it returns, so the CPU's and the GPU's times add up | M13 |
| Nodes are looked up one after another when they are drawn: fine at 200, not at 2,000 | M13 |
| A prefab's instance cannot be duplicated | none yet |
| A script of editor commands names an entity by its identity only | none yet |
| A crowd that stands is no obstacle to a path or a field: whoever comes up to one of their own side waits a second and passes through, and nobody plans a way round a line of enemies | none yet |
| In a lockstep session a melee blow counts at once, so of two equal units the first in order wins; landing them together changes the committed digest of its battle. An authored game does not have this | none yet |
| A node with a material graph takes one of 128 places and never gives it back, so what a game copies has imported materials | none yet |
| The colour of a `MeshRenderer` is not in the editor's schema, so a plan in green and red is two models | none yet |
| `@System`s do not run in a project's game, and it has no prefab assets: what it copies stands hidden in its world | none yet |
| The host has no word for a string in a game's state, so an export that is text is not compared | none yet |
| In the editor's Play, Escape always gives the mouse back, so a game never hears it there | none yet |
| A project cannot give the interface a picture of its own, so the minimap's ground is a thousand panels | Step 5, with panels |
| A cue is heard from where the camera is, and one high above the map hears everything as faintly. The volume that a game plays a cue at replaces the cue's own | Step 5, by where it puts its voices |
| A project's music plays from memory, as a cue of 3 MB: streams are for programs of their own | none yet |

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
