# samples/13-rts-api — an RTS unit, written in Swift, through ABI 1.3, 1.5, 1.6, 1.7, 1.8 and 1.16

The end-to-end proof of `add-swift-game-api`. A Swift behaviour runs a small RTS: a camera the
keyboard and the screen edges pan, a unit picked under the pointer, sent to a clicked ground point,
heard arriving, and a new unit built with a key. **Every one of those decisions is Swift calling the
engine.** The C++ host binds six adapters and loads content; it does not carry a single value
between the game and a server.

```
just run-sample rts-api                    420 frames of scripted play, headless, then the report
just run-sample rts-api --no-behaviours    the negative control: the same host with no game
just run-sample rts-api --no-systems       the scheduler's control: Swift systems never installed
just run-sample rts-api --no-ui            the interface's control: no interface, so no HUD
just test-named rts_api_sample             the test: the claims below, the controls, and two runs
```

ABI 1.5 (`add-swift-m12-gaps`) adds four things the game does, each through the engine rather
than the host: the commander and a scout are behaviours on level NODES, so the scene tree's pump
drives their `onEnterTree` and `onReady` and resolves their `@Node` paths; `trainUnits` is a Swift
`@System` the engine's scheduler runs every fixed tick, ordered against a native system reading the
same column; the scout walks a hero with a character controller and jumps once; and it kicks a
crate with an impulse.

ABI 1.6 (`add-swift-ui-bindings`) adds the HUD. The commander mounts, in CyberUI's store, the
resource bar, selection panel with health bars and minimap of `samples/13-rts-selection` — written in
Swift (`game/Hud.swift`), element for element — plus a Build button. Every frame it writes the HUD
from the game: gold less what was spent, food against the cap, the selected unit's health, a dot per
unit and the camera's frame on the minimap. A click on Build reaches the commander through the
engine's `ui_event`, and the next fixed step builds a worker; a left click over the HUD is the HUD's,
not a selection, because the commander asks `UI.hitTest` first.

ABI 1.7 (`add-swift-animation-api`, issue #76 stage 4) makes the units ANIMATE from Swift: every
unit the commander enlists gets an animator over the host's `worker` rig, walks while its agent
follows a path, stands idle when it stops, cheers on arrival, and is stood down to idle by the
cheer's own `cheer_done` event. The host cooks that rig — eight joints, an idle, a walk with
footstep events and a held cheer, and a program with no transitions because the game picks the
state — into a memory mount, loads it back by asset id through the asset system and
`AnimationLibrary`, and installs the engine's `AnimationSystem` in its schedule
(`host/worker_rig.*`).

ABI 1.8 (`add-deterministic-math` stage 8) gives the commander a LOCKSTEP COMPANY: sixteen units
in two groups on a field of their own, which the host runs as a fixed-point lockstep session — an
issuer, and a follower driven by the issuer's command log alone. The commander enlists them in
`onCreate` and, every 90 ticks, orders each group to the next waypoint of a patrol, a point it
computes entirely in fixed point: the waypoint's angle is integer arithmetic on a binary `Angle`, its
cosine and sine are the engine's (`Detmath.cos`, `Detmath.sin`), and the point is CyberdyneKit's
`Fixed` `*` and `+` (`game/Company.swift`). `host/company.h` states the same scenario in C++, and
`determinism.cross_leg` runs that C++ twin on all four CI legs, publishing `detmath-company-digest`
for `cross-leg-compare`; the sample's test holds the digest the SWIFT-driven session ends in to the
same committed `company::kCompanyDigest`. So the orders a Swift game computes are bits, and the
session they drive is the same on x86-64 and arm64, Linux, macOS and Windows. The commander also
writes the lead unit's authoritative x into a `Fixed` field of `RtsReport` (`component_set_fixed`).

ABI 1.9 (issue #35, the live half) gives the commander the BASE'S LIGHT: the host hands its level to
the engine's global illumination (`host/illumination.*` — the 32 m ground, the barracks, a glowing
beacon beside it and the crate, the crate moved every frame from its body) and binds the ABI 1.9
adapter, and the game decides the rest (`game/Lighting.swift`): a GI volume over its base at Epic
quality and twice the update rate, placed in `onCreate`; the beacon put out by its glass's material
name at frame 151 and lit again at 251; and the light on a guard's chest facing it read before,
between and after. With `--render <dir>` the host draws the session every frame on a device, lit by
the engine's device GI over that same system (`gi_gpu::GpuGiFrame`, `host/render.*`): the frame is
the pipeline suites' scene shaped into the level, seen from the game's camera.

```
just run-sample rts-api --render <dir>            the session drawn with the device GI: four stills
just run-sample rts-api --render <dir> --gi off   the control: the same frames without the GI
just test-named rts_api_gi                        the picture and its cost (smoke)
```

![Without the GI, with it, the beacon put out from Swift and lit again](../../docs/design/images/rts-api-gi.png)

Measured on the RTX 5060 (`smoke.rts_api_gi`, 480x270): a frame 4.65 ms together — the game's
0.56 ms with the GI's host update 0.37 ms of it, and the GI 0.64 ms on the device (6.3, 1.1 and
1.0 ms before the GI's host decisions were bounded and its card shade widened); the frame round the beacon's foot falls from 169 to 148 when the game puts it out and
returns to 170 when it lights it again, and without the GI reads 197 throughout. The GI runs from
the ground point the camera looks at, with probe and card ladders sized to the level
(`host/illumination.cpp`); headless, with the caches on the processor, a run of 420 frames takes
under two seconds.

ABI 1.10 gives the game FOG OF WAR. The host keeps the grid — `cy::game_backend::FogAdapter` over
the level's 32 x 32 metres, or over the RTS test map's whole terrain on a run with `--map`
(`host/fog_grid.h`), updated after every fixed step from where each entity with a vision stands
(`host/fog.*`) — and places an enemy camp in the level: `/Level/RaiderNear`,
`/Level/RaiderFar` and `/Level/Watchtower`. Everything else is the game's (`game/Fog.swift`): in
`onReady` it gives its workers blue's sight (7 m) and its barracks a ghost-leaving vision, and the
camp it resolved by `@Node` red's; every worker it builds gets blue's sight in the fixed step that
enlists it; in `onUpdate` it reads which of the camp blue sees, shows a raider's minimap dot only
while blue sees it and the watchtower's as a ghost, puts the fog's overlay page on the minimap, and
is refused once when it tries to give sight from a frame. By frame 420 blue sees both raiders — the
far one came into sight when the ordered worker arrived — and remembers the tower it walked away
from at frame 90.

```
just run-sample rts-api --render <dir> --fog       blue's fog in the frame, the camp by blue's sight
just test-named rts_api_fog                        the picture and its cost (smoke)
```

![frames 150 and 420, without the fog and with blue's: the far raider unseen, then seen; the tower a ghost](../../docs/design/images/rts-api-fog.png)

Measured on the RTX 5060 (`smoke.rts_api_fog`, 480x270): the fog stage takes about 0.011 ms of
device time a frame, the host's half a few microseconds, and a frame with the fog and the GI 4.84 ms
against 4.68 ms without the fog.

## The RTS test map

`--map <package>` draws the same session on **The Frontier** (`content/rts/frontier.cymap`), a map
that looks like a game rather than a test: hills and a lake round the level, a forest the engine's
foliage placement grew, a village, a keep, farms, gold, stone and timber, and the enemy camp — and
the game's units as the skinned worker, walking, cheering and standing as the Swift game plays them.

```
just build-engine                                          cooks build/<p>/samples/13-rts-api/frontier.cypak
cy_sample_rts-api --render <dir> --map frontier.cypak      the session drawn on the map, 1920x1080
    --width <n> --height <n>   --view overview   --video <dir> [--video-every <n>]
    --gi off   --no-fog   --no-hud   --no-ao   --no-shadows   --no-validation
    --ground high|medium|low|baked                         how the ground is shaded; high unless asked
just capture-rts-map                                       the images and the video below
just test-named 'rts_map|rts_api_map'                      the cook, the load, the run, the golden, the budget
```

![The player's view of the map at frame 420: blue's fog, the HUD, the camp's tower a ghost](../../docs/design/images/rts-map-game.png)

![The same session over the boxes it was drawn with before, and on the map](../../docs/design/images/rts-map-before-after.png)

![The same frame with the ground from the baked image, left, and from its layers, right](../../docs/design/images/rts-map-ground.png)

![Without shadows, ambient occlusion, the GI and the fog; with shadows; with ambient occlusion and the GI; with the fog and the HUD](../../docs/design/images/rts-map-features.png)

[The video](../../docs/design/videos/rts-map.mp4): the orbit over the level and the company's field
under blue's fog — the ground blue's workers see, the ground they saw greyed, and the rest of the
map, the company's field included, black. `--no-fog` draws the map as it is.

**Where it comes from.** The build cooks the source (`map/map_cook.h`, `cy_rts_map_cook`): the
terrain is the engine's modifier stack evaluated by `terrain::evaluate_region`, the call the editor's
terrain tools preview with — noise, hills, the carved lake, the flattened level and company field,
roads, and brush strokes that raise, smooth and paint — its painted layers baked with the slope's
rock and the shore's sand into one 2048-texel albedo, and written again as layers — a map of each
texel's four strongest and three block-compressed textures a layer (colour BC7, normal BC5, and roughness, occlusion and height BC7); the forest is `foliage::generate_region` over
a `TerrainQuery` of the cooked tiles, with the source's species, rules and exclusion zones; every
building, resource and plant, and the skinned worker on the worker rig's eight joints, is built from
primitives at cook time (`map/map_meshes.cpp`). The package is 34 assets in the cooked-asset
envelope under fixed ids (`map/map_format.h`), and the host reads it back BY ID through
`AssetSystem` (`map/map_load.h`), each payload checked against its header's kind and content hash.
`content/rts/README.md` is the source's reference.

**How it is drawn** (`host/map_render.h`): the engine's frame — `FrameAssembly` and `FrameRecorder`
with the standard material, its base colour texture table (the albedo and `content/beauty`'s
stone, gravel and copper), the sun's 2048-texel shadow map with the percentage-closer soft filter,
`occlusion::AmbientOcclusionPass`, the device GI over the level's `IlluminationSystem` the game tunes
(the map's buildings and resources are boxes it holds besides its own), blue's fog over the whole
map — the host's grid is sized from the cooked map's bounds (`map::map_bounds`), so ground blue
never saw is black wherever it lies, and the company's second group is drawn only where blue sees
it — with the minimap's overlay page from the same field, the
HUD the game built through `UiRenderer`, and every unit skinned on the device by
`skinning::SkinnedScene`: the workers posed by the engine's animation system the game drives, the
company's sixteen and the camp's raiders by the rig's clips sampled for the session's state. The
forest is merged into one mesh a 32 m square, species and tint, so it is a few hundred draws rather
than a draw a plant.

**The ground** (`src/rendering/layered_ground/`) is shaded from its layers by
`cy/layered_surface.slang`, in a variant of the opaque pass only the terrain's draw selects; its
depth and shadow are the frame's own. `--ground` is the tier:

| tier | what a pixel gets | opaque pass over the bake, 1920x1080 |
|---|---|---|
| `high` (default) | normal maps, slopes textured from the side, the repeat broken up, eight samples along a slant | +0.41 ms |
| `medium` | normal maps, slopes textured from the side | +0.32 ms |
| `low` | the four layers blended by height, planar | +0.29 ms |
| `baked` | the 2048-texel albedo, 6.25 cm a texel | — |

The report's `ground=` is the tier drawn and `opaque_device_ms=` the pass's device time. A device
that binds fewer than four descriptor sets, or a frame whose texture table has no room for the
layers, draws `baked` and says why on the error stream. The eye's place on the ground is written
every frame, into a buffer of that frame's own slot, because the frame before may still be drawing.
The layers' textures are kept as blocks on the device, and decoded to half-size RGBA8 on one without
them; `--uncompressed-ground` takes that path, and `rts map ground texels=` reports which was taken.
`--uncompressed-plants` and `rts map plants texels=` are the same for the trees, which decode at full size.
`--look x,y,z,x,y,z` renders from a fixed eye towards a target. The costs above are the 200-unit stress's;
at eye height along a road, where the slant is longest, `high` takes 1.1 ms in all.

**The rocks meet the ground** at `medium` and `high`: the lowest 30 cm or so of a rock turns into the
ground's colour, roughness and facing, with an uneven edge. A material asks for it with `meets-ground` in
`content/rts/frontier.cymap`; the kit's buildings do not.

**The map does not touch the game.** `smoke.rts_api_map` holds every line of the gameplay report
to the run with no picture — the lockstep company's digest `a61e5414c179f54a` included — save the GI's
light readings, which the map's buildings are part of; and the same at every tier of the ground.

Measured on the RTX 5060 at 1920x1080, Development, no validation layer (`smoke.rts_api_map`'s
third run): **a frame 12.1 ms on average** — recorded, submitted and waited for, so the processor's
half and the device's in series — against a budget of 16.7 ms (sixty frames a second), the worst
frame 15.2 ms. The device's half is 8.3 ms, of which the GI 3.7 ms and the fog 0.075 ms; the game's
own frame before it 1.7 ms. 437 draws (624 of them from the skinning pass over the frame's three
geometry passes), 195 instances, 100 000 triangles, 684 plants. The cook takes about a second; the
package is 12.8 MB on disk and 43 MB loaded, read in about 100 ms.

**One cost found on the way**, fixed at its root: assembling a frame integrated the sky's
irradiance — 32 directions through the atmosphere — every frame although nothing it depends on had
moved, 4.6 ms of the 5.5 ms the assembly took. `FrameAssembly` now reuses it while the atmosphere,
the eye's height and the sun are exactly what they were (`integration.render_assembly`'s 'the
sky's irradiance is reused while the atmosphere, the eye and the sun hold'); every frame of every
caller pays it once, and the frame it shades with is the one it would have integrated, bit for bit.

## The battle (ABI 1.16)

`--battle` fights a battle on the company's field instead of patrolling it: blue's ten swordsmen,
ten archers and four catapults against red's eight swordsmen and eight archers, before red's
watchtower and barracks. The host places `/Level/Battlefield`, by which the game knows to fight, and
everything else is the game's (`game/Battle.swift`): it spawns a soldier for every unit — the node
blue's fog of war places its vision by — enlists and arms it (`Lockstep.arm`), places red's buildings
(`Lockstep.fortify`), and gives the plan's thirteen orders from a fixed step: both armies attack-move
at each other on tick 0; on tick 540 blue's soldiers push on while its catapults turn on the
watchtower; on tick 720 the soldiers join them; on tick 960 all of blue goes for the barracks. Every
number is a `Fixed` or an integer, and the session decides the battle (`lockstep_combat.h`).

Every frame the game reads what the ticks did (`Lockstep.events(from:)`, a cursor kept) and, where
blue's fog lets blue see the place, plays it: launch puffs and a bowstring or a catapult's thump,
sparks and a clash for a blow, sparks that bounce off the ground for an arrow, an explosion with a
short-lived light, smoke and a boom for a catapult shot or a falling building, a fall for a death; a
trail on every projectile's arc, and smoke over a damaged building. The host registers the five
effects (`host/battle_effects.*`), a pool of lights and five generated cues (`host/battle_host.*`),
and after every tick stands each soldier's node where its unit stands.

```
just run-sample rts-api --battle                                 1200 frames, headless, then the report
cy_sample_rts-api --battle --render <dir> --map frontier.cypak   drawn on the RTS test map
    --minimap-upload                                             the minimap's page re-made with
                                                                 upload_atlas each time (the control)
just capture-rts-battle                                          the images and the video below
just test-named 'game_backend_lockstep|rts_api_sample|rts_map|rts_api_map|cross_leg'
```

![The battle from the player's camera at frames 180, 330, 960 and 1150](../../docs/design/images/rts-battle.png)

[The video](../../docs/design/videos/rts-battle.mp4) is the battle from the player's camera.

**The battle is the C++ twin's, bit for bit.** `host/battle.h` states the same battle and
`run_battle()` runs it; `determinism.cross_leg` publishes its digest as `detmath-battle-digest` on all
four CI legs, and `integration.rts_api_sample` holds the Swift-driven battle to the committed
`310fcf0defc657b8` and to the twin's damage (3 364 points), survivors (17 blue, 1 red) and events
(888), with both of red's buildings fallen.

**The map draws it** (`host/map_render.*`): a figure for every unit, striking while it is engaged,
facing what it strikes, falling and lying where it fell; red's buildings from the map's kit,
darkening as they are damaged and sunk and charred once they fall; the effects' particles; the
blasts' lights beside the sun. **The HUD's minimap becomes topographic** — the whole map baked from
its heights, painted colours, roads and lake with a contour every metre (`map/map_minimap.*`,
`cy::rendering-minimap`), blue's fog over it, the battle's units and buildings as icons — redrawn
where the fog moved every sixth frame and staged into the HUD's page inside the frame
(`UiRenderer::stage_atlas`). `--minimap-upload` re-makes the page with `upload_atlas` instead, the
path that once lost the device (`fix-ui-atlas-upload-frame`); both draw the same pictures.

![The minimap at frame 1150](../../docs/design/images/rts-battle-minimap.png)
![The Frontier's minimap, baked](../../docs/design/images/rts-topographic-minimap.png)

Measured on the RTX 5060 at 1920x1080, Development, no validation layer (`smoke.rts_api_map`'s
battle case): **a frame 11.95 ms on average** against 16.7 ms, the worst 18.1 ms; the device's half
8.6 ms, the GI 4.2 ms of it; the game's frame 3.9 ms; up to 1 280 particles and fourteen projectiles;
the minimap's bake 2.6 ms once and a composition 0.4 to 1 ms every sixth frame.
[The guide](../../docs/guides/rts-combat.md) has the rest.

## Playing the RTS

`--play` makes the battle a game a person plays, in a window, in real time: blue's army under your
mouse and keyboard, red's under an opponent, until one side has won.

```
just play-rts                                              a window on The Frontier, your hand on blue
just play-rts --record game.log                            the same, and the session's command log kept
just play-rts --replay game.log                            watch it again: its orders, nobody else's
cy_sample_rts-api --play --headless --input <script>       no window: a written hand through SDL's queue
just capture-rts-play                                      the images and the video below
just test-named rts_api_play                               the tests: integration and, on a device, smoke
```

| Do | With |
|---|---|
| Pan the camera | WASD or the arrows, or the pointer against a screen edge |
| Zoom | the mouse wheel |
| Turn the camera | hold the middle button and drag sideways |
| Jump the camera | a left click on the minimap |
| Select | a left click on a unit, or drag a box round several; Shift adds (a click on a selected unit takes it out); E selects the whole army |
| Control groups | Ctrl+1 to Ctrl+9 keeps the selection; 1 to 9 calls it back, twice brings the camera to it |
| Attack | a right click on an enemy unit or building |
| Move | a right click on the ground |
| Attack-move | Ctrl and a right click, or F (or the Attack button) then a left click on the ground |
| Stop | H, or the Stop button |
| Pause | P |
| Menu | Esc, or the Menu button: Resume, Quit |

**You win** when both of red's buildings have fallen and **lose** when no blue unit is left; a result
screen says which, with what each side lost, and either keeps watching or quits.

![A played skirmish: the box round the swordsmen, the army sent on red's line, the melee before the barracks, the watchtower falling](../../docs/design/images/rts-play.png)

| | |
|:---:|:---:|
| ![Swordsmen outlined after their box, the archers' box being dragged](../../docs/design/images/rts-play-select.png) | ![The result screen: Victory, what each side lost, Keep watching and Quit](../../docs/design/images/rts-play-victory.png) |
| The swordsmen outlined, the archers' box being dragged | The result screen, the toolkit's dialog over the held session |

[The video](../../docs/design/videos/rts-play.mp4) is a whole skirmish, played by the written hand
`play/skirmish.input`: a look round, three boxes and three control groups, an attack-move, an
attack on the watchtower, a pause, the Esc menu, two window resizes, the whole army on the barracks,
and the result screen.

**Every decision is the Swift game's** (`game/Skirmish.swift` and its neighbours): what a click
picks, which units a box catches, what a right click means, the formation a group moves into, the
opponent's every order, the pause and the end. The host's part is a desktop game's loop
(`host/play.*`): the platform's window and events (`Sdl3DisplayServer`), the platform's keyboard and
mouse feeding the engine's input server (`Sdl3InputSource`), frames at sixty a second whatever the
display's rate, the frame drawn by `host/map_render.*` and presented to the window's swapchain
(`host/present_pass.*`), and the command log written when the session ends (`host/replay.*`).

**Orders are lockstep commands.** A right click on five units is five `Lockstep.order` commands —
the session addresses a group, so a skirmish enlists every unit in a group of its own — each to the
unit's slot in a square formation round the point, given from the fixed step after the click; the
opponent (`game/RedOpponent.swift`) thinks every half second from the session's state alone and
gives the same commands. So a played session is fully described by its command log, and
`--replay <file>` records the logged orders into a fresh session on their ticks — the game gives
none — and ends in the digest the played session did (`rts replay ... match=1`).

**The pause is asked for.** The game writes `SkirmishControl` — `paused` and `quit` — every frame,
the one component the host reads to act on. While `paused` is set the host runs frames without a
fixed step: the session, the bodies, the animation clock, the effects and the sound stand, and the
camera, the selection and the menus still answer.

**A window of any size.** The frame is drawn at a fixed 16:9 extent (`--width`, 1920 by default) and
drawn onto the window's swapchain image letterboxed; the game lays out, picks and hit-tests in a
1280 by 720 view, and the platform's pointer mapping (`cy::PointerMapping`) inverts the letterbox
where the pointer is first read, so the game never sees a window coordinate.

**A written hand.** `--input <file>` (`host/input_script.h`) replays keys, pointer moves, clicks, the
wheel and window resizes by pushing real SDL events into SDL's queue (`cy::Sdl3EventInjector`), so a
test or a capture drives the game through the door a person's input comes through; `aim unit` and
`aim field` look where the game's camera shows a unit or a point now, as a person's eyes would.

Measured on the RTX 5060 at 1920x1080, Development, no validation layer (`smoke.rts_api_play`, the
whole skirmish): **the frame 10.7 ms on average** — recorded, submitted and waited for — against
16.7 ms, the worst 24 ms; presenting it, waiting for the window's image included, 3.6 ms more. The
skirmish ends in victory at tick 1538. Since the strategy stress (below), the renderer does not wait
for the device as soon as it submits: the host builds the next frame beside it and waits only for
the frame before last (`RtsHost::set_device_fence`), and the frame's cost holds the part of that
wait the host did not cover.

## Strategy stress: 200 units

`--play --stress` enlists M12's armies — two hundred blue units (eighty swordsmen, a hundred archers,
twenty catapults) and sixty red — and the written hand `play/stress.input` selects the whole army
three times and gives it an attack-move into red's line, a move back and an attack on red's
barracks, while the armies fight under the fog with the topographic minimap, the GI, shadows,
ambient occlusion, the skinned soldiers and the HUD. `--frame-log <file>` writes a line for each
frame: the host's half (the Swift game's fixed step, the lockstep ticks, physics, fog, the Swift
frame, the GI's host half, the UI), the renderer's (its wait for the frame before, preparing,
assembling the frame's graph, recording) and the device's timestamps (`host/frame_timing.h`).

```
cy_sample_rts-api --play --stress --map frontier.cypak --input play/stress.input \
    --width 1920 --height 1080 --frames 1000 --frame-log frames.csv
just test-named rts_api_stress                              the check, on a device
```

**The whole frame is the budget.** A player pays for the host's frame and the renderer's in the same
16.7 ms, so `smoke.rts_api_stress` holds their sum, frame by frame, at its 99th percentile and its
worst — not an average that one slow frame in a hundred disappears into. Presenting, which waits
for the display, is apart, as above.

Measured on the RTX 5060 at 1920x1080, Development, no validation layer, 1 000 frames, on a
machine other builds were sharing (`openspec/changes/fix-rts-frame-budget/evidence/frame-times.txt`
has every run):

| | mean | p99 | worst |
|---|---|---|---|
| before | 20.6–25.3 ms | 32.6–37.2 ms | 49.9–51.4 ms |
| the causes below fixed | 12.8–13.4 ms | 15.8–18.9 ms | 20.7–23.4 ms |
| with frames in flight | 8.5–9.0 ms | 12.6–15.0 ms | 17.3–22.8 ms |

**Two frames are in flight.** The renderer prepares, assembles and records a frame while the device
draws the one before, and waits only for the frame before that (`MapRenderer::settle_oldest`). The
poses have a copy per frame slot, the GI's uploads are staged (`GpuGiSceneDescription::frames_ahead`)
and the device keeps its frames in order (`ExecuteOptions::wait_previous_submissions`). Drawing
the 1 200-frame battle with no window takes 11.0 s instead of 19.9 s
(`openspec/changes/overlap-renderer-frames/evidence/frame-times.txt`).

**The check's worst frame still depends on the scheduler.** The 99th percentile holds the budget in
every run. The worst frame holds it on the i9-12900K's performance cores (15.3 and 15.5 ms with
`taskset -c 0-15`). Otherwise a few frames in a thousand run with every host stage two to three
times slower and miss it. So a windowed run keeps its main thread on the fast cores itself
(`cy/platform/thread_placement.h`): the `rts cores` line says so, and `--any-core` leaves it to the
system. On a machine busy with other work that has not made this battle's frames any steadier
(`openspec/changes/keep-the-main-thread-on-fast-cores/evidence/frame-times.txt`, 19 pairs of runs); it
does for samples/12-rts.

What the frame log found, each fixed at its root:

* **The beacon re-solved the GI's distance field.** Putting it out or lighting it again is a
  `MaterialChanged` invalidation, which re-solved 3 072 distance-field bricks — 31 to 57 ms in one
  frame — although no surface moved. A material change now leaves the field alone.
* **The render graph's transient pool grew 64 bytes at a time.** A pool reserved at exactly each new
  peak was reallocated, the device idle, fourteen times in a run, 3 to 14 ms each; it now grows by
  a quarter when it must grow.
* **The processor waited for the device.** About 9 ms of every frame went by with the CPU idle; the
  host's next step now runs while the device draws. The GI's update retires what an earlier frame
  gathered on the device, so the host waits for that frame there (`RtsHost::set_device_fence`).
  Without the fence the GI raced the device: `smoke.rts_api_map`'s golden image differed by 173 to
  1 272 texels, a different count each run.
* **The lockstep follower doubled the tick.** The in-process follower ran each tick after the issuer;
  it now runs beside it on the job system the host already has
  (`LockstepAdapter::run_follower_on`), with the same digests.
* **The crowd scored candidates that could not win**, and took a `sincos` for each; it skips and
  caches them now, with the same winner and the same bits.

The order tick still plans two hundred A* paths on the issuer, 4 to 8 ms, because the skirmish
addresses one group for each unit; the device's wait hides most of it, and flow fields for a group
order are M12's (task 1.2).

**Two resizes and a present after each** (`smoke.rts_api_play`): the Vulkan swapchain's resize
keeps the caller's handle (`samples/play`'s change, #149, which found the same defect from the
first- and third-person games); the skirmish's run is a second regression test of it, and it is red
on the code before that fix (`openspec/changes/add-playable-rts/evidence/`).

## Playing online

`--host` and `--join` make the skirmish a match between two (or four) machines
([the guide](../../docs/guides/online-rts.md)):

```
cy_sample_rts-api --play --host --port 0 --key-file /tmp/rts.key --name Blue
cy_sample_rts-api --play --join 127.0.0.1 --key-file /tmp/rts.key --name Red
    --slots 4   a 2v2         --drop-ai   a dropped army is the host's opponent's
    --ready, --start          the lobby from the command line (R and Enter in the window)
    --record <file>           the match's log, which an offline --replay plays to its digest
    --inject-desync <t>:<u>   a point of health off unit u at tick t, on this machine alone
just capture-rts-online       the pictures and the video below: two windows, two hands, one match
just test-named 'rts_api_online|net_lockstep|networking_lockstep'
```

![Blue's window and red's, at four moments of one match: the start, the pause the host asked for, the melee, the result](../../docs/design/images/rts-online.png)

[The video](../../docs/design/videos/rts-online.mp4) shows the two windows side by side.

**The game is the same game.** Orders are still `Lockstep.order` from the fixed step. With a match
bound, the engine submits each one to the host, and every machine runs it a turn delay later
(`host/online.*`, `cy::game_backend::OnlineLockstep`). The host's frame loop changes only its
pacing. Every frame the match takes its turn on the network and says how many fixed ticks to run:
none while the next tick is not closed, more than one to catch up. The closed tick's orders are
recorded into the session before the tick, and its state hash is published after it
(`RtsHost::TickSource`).

**The player is a side** (`game/Online.swift`). `NetMatch` says which slot this machine holds, and
the engine which units that slot may order. A joiner is red: its camera starts over red's army, its
boxes and clicks pick red's units, the map, its minimap and the battle's effects are drawn under
red's fog, and its result is red's. A click is answered on the ground in the frame it is made, and
the units follow when the tick comes. P pauses the match for both machines at one tick. Banners
show a pause, a drop, a wait for the other player and a divergence. Under `--drop-ai`, red's
opponent plays a dropped red army from the host.

Measured over the loopback (`integration.rts_api_online`, `just capture-rts-online`): the two
windows of the capture ran 2 100 ticks in 41.9 s with a 10-tick delay, at 3.4 KB/s each way, and
both ended in digest `c0db27970c2aa2a9`. A joiner's `--record`, replayed offline, ends in the same
digest. `--inject-desync 100:30` is reported on both machines as `entity 30, combat (3).health (5):
129 against 130` at tick 120, after 4 probes.

## Shipping it

`just package rts <linux|windows|macos|host>` packages the RTS as a self-contained artefact — the
executable, its Swift module, its cooked content cut into chunks under a signed manifest, the
licences and the changelog. Unpacked anywhere, `./bin/cyberdyne-rts` verifies every file before it
starts and plays with no arguments; its settings file, crash reports and unpacked content live in the
user's directories. Its settings are `vsync`, `width`, `validation` and `fast_cores`. [`docs/guides/shipping.md`](../../docs/guides/shipping.md) is the guide.

## What is here

| | |
|---|---|
| `game/` | **The game.** `Commander.swift` (the squad, the selection, the orders, the build key and button, the HUD's model, its tree callbacks), `Hud.swift` (the HUD, and `HudShowcase` for `render.rts_api_hud`), `Scout.swift` (a character-controlled hero and a kicked crate), `RtsCamera.swift` (panning), `Contract.swift` (content names, collision layers, the report components and `Veterancy`), `Game.swift` (the module's entry points and the `trainUnits` system). |
| `host/rts_host.*` | Servers, the adapters bound on the ABI host, the scene bridge, the schedule with the script systems in it, the Swift module, the interface (store, text, `UiAdapter`), and the frame loop. |
| `host/level.*` | Content built in code: the ground, a navigation tile, the worker prefab, the arrival click, the input actions, and the `/Level` nodes with the crate. |
| `host/worker_rig.*` | ABI 1.7: the worker's rig authored, cooked into the records a build would write, and loaded back by asset id. |
| `host/company.h` | ABI 1.8: the lockstep company's field, spawn layout and waypoints, and `run_company()`, its C++ twin, which `determinism.cross_leg` runs on every leg. |
| `game/Company.swift` | ABI 1.8: the commander's company — enlisting, fixed-point waypoints, orders through `Lockstep.order`. |
| `host/units.*` | Plumbing for navigation agents (an agent's position is its scene node, and it has a kinematic capsule on collision layer 1), the one entity-to-body map, and the native `Veterancy` reader. |
| `host/script.*` | The scripted player: synthetic key and mouse events, aimed with the camera projection. |
| `host/illumination.*` | ABI 1.9: the level as the GI sees it (`field_boxes`), the `IlluminationSystem` and the adapter the game tunes it through, updated once a frame from the camera. |
| `host/render.*` | `--render`: the session drawn on a device, lit by `gi_gpu::GpuGiFrame` over the level's GI; the stills and the cost line `smoke.rts_api_gi` reads. |
| `game/Lighting.swift` | ABI 1.9: the base's volume, the beacon out and on, the light read. |
| `host/fog.*` | ABI 1.10: the fog grid over the level, the enemy camp's places, and the placer that tells the grid where every entity with a vision stands. |
| `game/Fog.swift` | ABI 1.10: the squad's, the barracks' and the camp's visions; what blue sees of the camp, for the minimap and the report. |
| `game/Battle.swift` | ABI 1.16: the battle — its squads, arms, buildings and plan as `host/battle.h` states them; enlisting, arming and fortifying; the orders; the events read and drawn where blue sees; the trails and smoke. |
| `host/battle.h` | ABI 1.16: the battle and `run_battle()`, its C++ twin, which `determinism.cross_leg` runs on every leg. |
| `host/battle_host.*` | ABI 1.16: the battlefield node, the soldier prefab, the soldiers' nodes after every tick, the lights, the cues, and the battle's report. |
| `host/battle_effects.*` | ABI 1.16: the five effects the game plays, authored with `StageBuilder`, and their simulation world. |
| `map/map_minimap.*` | ABI 1.16: the map as the topographic minimap reads it — heights, painted colours, roads, water. |
| `map/` | The RTS test map: `map_source.*` (the `.cymap` reader), `map_cook.*` (the cook) and `cook_main.cpp` (`cy_rts_map_cook`), `map_meshes.*` (the kit, built from primitives), `map_format.*` (the package's assets and their payloads), `map_load.*` (the package read back by id through the asset system). `map_layer_pack.cpp`, `map_compress.*` and `map_cook.*` are the cook's alone (`cy_sample_rts_map_kit`): a game links `cy_sample_rts_map`, which holds no encoder. |
| `host/map_render.*` | `--map`: the session drawn on the cooked map with the engine's frame, its shadows, ambient occlusion, GI and fog, the units skinned, and the HUD. |
| `tests/test_rts_map.cpp` | `integration.rts_map`: two cooks of `tests/small_map/` byte-identical, a second cook of the map equal to the build's package, a package loaded back by id to the content cooked, the map's terrain, layers, buildings and forest, and damaged, mistyped, newer and truncated assets and malformed sources refused. |
| `tests/test_rts_api_map.cpp` | `smoke.rts_api_map`: the session on the map against the headless run's gameplay, its golden stills (`tests/references/rts_map_420.png`, the ground baked, and `rts_map_420_layered.png` and `rts_map_orbit_250_layered.png`), every tier of the ground, and its frame at 1080p within 16.7 ms. |
| `tests/test_rts_api_fog.cpp` | `smoke.rts_api_fog`: the session drawn with blue's fog and without, the camp by blue's sight, and what the stage costs. |
| `tests/test_rts_api_gi.cpp` | `smoke.rts_api_gi`: the session drawn with the GI and without, the game's calls seen in the frame, and what a frame costs. |
| `tests/test_rts_api_sample.cpp` | `integration.rts_api_sample`, declared from this directory's `CMakeLists.txt`; with the battle's digest, damage and events against its C++ twin. |
| `game/Skirmish.swift` | `--play`: the battle a person plays — the hand read, the camera, selection, groups, orders, the opponent, the end, `SkirmishControl`. `SkirmishCamera.swift`, `SkirmishArmy.swift` (the frame's units, the field, the formation, the outcome), `SkirmishOrders.swift` (selection, groups, orders as commands), `RedOpponent.swift`, `SkirmishUI.swift` (the command bar and the toolkit's menu and result dialogs). |
| `host/play.*` | `--play`'s loop: the window, the platform's input, frames at sixty a second, the frame drawn and presented, the written hand, the command log. |
| `host/online.*`, `game/Online.swift` | `--host`, `--join`: the socket, the secure transport, the match and the session's driver; the player's side, the lobby and the match's banners. |
| `tests/test_rts_api_online.cpp` | `integration.rts_api_online`: a host and a joiner as two processes over the loopback — one digest, the record replayed, a divergence named, a drop and the AI seat. |
| `host/present_pass.*`, `shaders/present.slang` | The frame drawn onto the window's swapchain image, letterboxed (`letterbox.h`). |
| `host/replay.*`, `host/input_script.*` | A session's command log written and replayed; the written hand's script. `play/*.input` are the tests' and the capture's hands. |
| `tests/test_rts_api_play.cpp` | `integration.rts_api_play`: `--play --headless` — a select-and-attack and a camera scroll through SDL's queue, the log replayed to the same digest and a moved order not, two sessions writing one log, pause and the menu. |
| `tests/test_rts_api_play_device.cpp` | `smoke.rts_api_play`: the skirmish in a window to victory at 1080p within 16.7 ms, two resizes, the outlines, no validation error. |
| `tests/test_rts_api_stress.cpp` | `smoke.rts_api_stress`: the strategy stress — two hundred units selected and ordered three times — with the whole frame's p99 and worst within 16.7 ms at 1080p. |
| `host/frame_timing.h` | `--frame-log`: each frame's host and renderer costs, and the whole frame's mean, p50, p99 and worst. |
| `tests/test_rts_api_hud_device.cpp` | `render.rts_api_hud`: the Swift HUD against `samples/13-rts-selection`'s C++ HUD, as a primitive stream and on a device, and with its button against `tests/references/rts_api_hud.png`. |

## What the game calls, and in which phase

| The game does | Through | Phase |
|---|---|---|
| resolves `units/worker` and `unit.arrived`, spawns two workers, makes them agents | `spawn_resolve`, `spawn_instantiate_many`, `audio_find_cue`, `nav_agent_configure` | none (`onCreate`) |
| pans the camera with WASD and with the pointer at a screen edge | `input_action_state_by_name`, `input_pointer`, `camera_active`, `camera_view`, `camera_set_target` | frame (`onUpdate`) |
| left click: selects the unit under the pointer | `camera_screen_to_ray`, `physics_raycast` with the unit layer's mask | frame |
| right click: records the ground point under the pointer | `camera_screen_to_ray`, `physics_raycast` with the ground layer's mask | frame |
| sends the selected unit to the recorded point | `nav_agent_move_to` | fixed (`onFixedUpdate`) |
| plays the arrival cue where a unit stops | `nav_agent_state` (the one-tick ARRIVED event), `audio_play` | fixed |
| builds a worker when B goes down | `input_action_state_by_name`, `spawn_instantiate`, `nav_agent_configure` | fixed |
| counts the tree reaching it, finds `../Barracks` and `../Crate` | the vtable's `enter_tree` and `ready`, `node_find` | none (the pump) |
| trains every unit one tick | `register_system`, then the engine's scheduler over `world_chunks` | fixed (Simulation stage) |
| walks the hero, jumps once | `character_create`, `character_move`, `character_state` | none, then fixed |
| kicks the crate | `physics_apply_impulse`, `physics_get_velocity` | fixed |
| mounts the HUD | `ui_root`, `ui_create`, `ui_set_layout`, `ui_set_style`, `ui_set_text`, `ui_set_progress`, `ui_set_visibility` | none (`onCreate`) |
| writes the HUD from the game | `ui_set_text`, `ui_set_progress`, `ui_set_visibility`, `ui_set_layout`, `ui_set_style` — only what changed | frame |
| keeps a click on the HUD from selecting | `ui_hit_test` | frame |
| hears the Build click, builds | the vtable's `ui_event`, then `spawn_instantiate` | frame, then fixed |
| gives every unit an animator over the `worker` rig | `animation_attach` | none (`onCreate`) or fixed (the build key) |
| plays walk while a unit's agent follows a path, idle when it stands, the cheer on arrival | `animation_play` | fixed |
| reads the footfalls and the cheer finishing, and stands the unit down on the next tick | `animation_events`, then `animation_play` | frame, then fixed |
| enlists the lockstep company | `lockstep_enlist` | none (`onCreate`) |
| computes each waypoint in fixed point and orders the company every 90 ticks | `detmath_cos`, `detmath_sin`, `lockstep_status`, `lockstep_order` | fixed |
| hears arrivals and reports the lead unit's x as a `Fixed` field | `lockstep_unit`, `component_set_fixed` | fixed |
| gives the squad, the barracks and the camp their sight | `fog_set_vision`, `fog_get_vision` | none (`onReady`), and fixed for a built worker |
| reads what blue sees of the camp for the minimap and the report | `fog_sight`, `fog_status` | frame |
| finds the battlefield, spawns, enlists and arms the soldiers, places red's buildings | `node_find`, `spawn_instantiate`, `lockstep_enlist`, `lockstep_arm`, `fog_set_vision`, `lockstep_fortify` | none (`onCreate`) |
| gives the battle's orders, takes the fallen off the field | `lockstep_status`, `lockstep_order` (attack-move, attack), `lockstep_combatant`, `spawn_destroy` | fixed |
| reads what the battle did and draws it where blue sees | `lockstep_events`, `lockstep_projectiles`, `lockstep_structure`, `fog_cell`, `effect_play`, `light_spawn`, `audio_play` | frame |

The pointer and the camera are refused in a fixed step and spawning is refused in a frame, so a
click is recorded in `onUpdate` and acted on in the next `onFixedUpdate`. That is the pattern
`openspec/changes/add-swift-game-api/design.md` gives for an RTS; a lockstep game would put a command
stream between the two.

## What the test checks

`integration.rts_api_sample` runs the host as a separate process, so each run loads the module into a
fresh image, and reads the report it prints:

* the keyboard pan moved the camera about +6 m and the edge pan about -6 m;
* the entity the scripted player clicked is the one the game selected;
* the game issued one order, the unit arrived within its arrival distance of the clicked point, and
  the unit that was not clicked did not move;
* the game saw one arrival, the audio adapter accepted the cue, and the audio server had a voice;
* the build key made a third worker: three `Worker` nodes, three agents, three bodies;
* with `--no-behaviours` none of that happens;
* two runs print the same report;
* ABI 1.5: `onEnterTree` and `onReady` reached the commander exactly once and both `@Node` paths
  resolved; `trainUnits` ran on all 420 fixed ticks, the native reader saw three units the first of
  which had served 419, and the scheduler ordered the two by their declarations; the hero walked
  about 4 m, was airborne once and stands on the ground; the crate left at 5 m/s and slid;
* with `--no-systems` the system never runs and nothing else changes, and with `--no-behaviours`
  no tree callback, hero or kick happens;
* ABI 1.6: the commander mounted 41 elements; after 420 frames the store shows gold 1150, food 4/10,
  "Selected: 1 unit" with the hurt worker's 64/100 and a 32-pixel fill of a 50-pixel bar, and one
  minimap dot per unit; the scripted click on Build was routed as one click, heard by the
  commander's `onUIEvent`, and built the fourth worker; the unit selected at frame 81 is still
  selected, because the click was the HUD's;
* with `--no-ui` there is no HUD, the same click on the same pixel builds nothing and lands on the
  world (dropping the selection), and nothing else changes.
* ABI 1.7: all four units carry an animator; the ordered unit walked while its agent followed the
  path, cheered on arrival and was back in idle after the cheer's event; the other three never left
  idle; the pose moved; the game read the footfalls and the one cheer finishing, each once; with
  `--no-behaviours` nothing is animated, no pose moves and no event is read, and with `--no-ui` the
  worker the HUD did not build is one animator fewer.

It was proven red by breaking `physics_raycast` (the hit is never written back: selection, order,
arrival and cue fail) and `audio_play` (every play dropped: the cue and voice checks fail), each
restored and md5-verified. The ABI 1.5 half was proven red by a scheduled body that never runs
(`most` stays 0); the rest of its mutations are in
`openspec/changes/add-swift-m12-gaps/evidence/falsification.md`. The ABI 1.7 animation half was proven red by
a game that always plays idle (`walked` and `footsteps` fail) and one that ignores the cheer's event
(`idle_after` fails), recorded in `openspec/changes/add-swift-animation-api/evidence/falsification.md`.

## Known limits

* The navigation funnel returns a staircase rather than a taut line off a cell row
  (`design.md`, "Risks"). Units still arrive; the test checks the arrival, not the path.
* A prefab here is a `SceneDescription`. Spawning a cooked `EntityTemplate` through the ABI is a
  follow-up recorded in the change's tasks.
* Single-player. The click-to-order hand-off is in-process; `gameplay_submit_command` is the append
  a lockstep RTS needs. `--play`'s session is one peer and its follower in one process.
* `--play` draws only with the Vulkan renderer (as `--map` does), so a window opens on Linux and
  Windows with a Vulkan device; `--play --headless` runs everywhere. The frame's extent is fixed when
  the window opens; a larger window shows it scaled.
* No units are trained during a skirmish: a lockstep session enlists its units before its first
  tick, so the armies are the battle's forty.
