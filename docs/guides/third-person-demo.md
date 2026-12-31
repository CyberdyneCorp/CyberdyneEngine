# A third-person game

How `samples/14-third-person` is put together, so that a game of your own can be: a hero written in
Swift that moves, jumps, climbs and is heard; its legs animated through a blend space and planted
by foot placement; a camera that keeps off the walls; a cooked level; and the frame that draws it
all inside a 16.7 ms budget at 1080p. The sample's [README](../../samples/14-third-person/README.md)
is the reference for what it does; this guide is the route through the pieces.

![The run](../design/images/third-person-run.png)

## The split

| Where | What it decides |
|---|---|
| `samples/14-third-person/game/` (Swift) | everything a player would call the game: speeds, acceleration, turning, the jump and its coyote time, when to walk, run, jump, fall and land, where the camera looks from and how far back, which footstep is heard where, when a bird sings |
| `samples/14-third-person/host/` (C++) | content and engine plumbing: the level's colliders, the hero's rig and look, the camera rig's topology, the sounds, the adapters bound on the ABI host, the frame loop, the frame |
| `samples/14-third-person/hero/` (C++) | the hero's cook: the character and motions of `content/third-person/hero/` imported, retargeted and packed |
| `content/third-person/hillside.cymap` | the level: terrain, painting, foliage, placements ([its README](../../content/third-person/README.md)) |

Nothing crosses from the host to the game but what the engine's entries answer. Two components cross
the other way: the hero's facing (`HeroPose`), which the host turns the hero's node by, and the
report the sample prints.

## The hero, in Swift

`game/Hero.swift` is one behaviour on the `/Level/Hero` node. In `onCreate` it gives its own entity a
character controller and an animator:

```swift
try CharacterController.create(on: entity, CharacterController.Description(
    radius: 0.3, height: 1.8, maxSlopeRadians: 0.87, stepOffset: 0.35, start: Pose(position: spawn)))
try Animator.attach(to: entity, rig: "hero")
```

Every fixed tick it reads the stick, turns it into the camera's frame (the camera director's yaw,
from a component on the camera's node), eases its velocity toward the stick's, turns its facing by a
half-life, and moves:

```swift
try character.move(velocity: velocity, jump: jumping ? jumpSpeed : nil)
let after = try character.state
try animator.set("speed", to: groundSpeed)               // the blend space's axis
try animator.set("feet", to: Float(planted ? 1 : 0))     // foot placement's weight
```

The blend space and the feet are the rig's (below); the game sets two parameters and plays the
states the program has: `jump` the tick the jump is taken, `fall` once it is coming down, `land` on
the tick it touches down, and `locomotion` again when the landing has played.

In `onUpdate` it hears its footfalls — the clips carry a `footstep` event at each foot's contact,
its parameter the foot — and plays a step at that foot, stone or grass by the entity the capsule
stands on:

```swift
for event in try Animation.events(for: entity) where event.name == "footstep" {
    let at = try animator.jointPose(event.parameter < 0.5 ? "toe.L" : "toe.R").position
    try Audio.play(groundEntity != terrain ? "step.stone" : "step.grass", at: at)
}
```

## The rig: a blend space through foot placement

The hero is a CC0 character and six clips of a CC0 motion library
([`content/third-person/hero`](../../content/third-person/hero/PROVENANCE.md)). The build cooks them
with `cy_hero_cook` (`samples/14-third-person/hero/`), which does what a content pipeline does:

1. imports the character's skeleton and mesh and the library's clips with `cy::import`;
2. maps both skeletons to the humanoid profile by their joint names — Rigify's are known — and
   retargets each clip onto the character;
3. measures each stride: when each foot lands, which places the `l_down` and `r_down` markers and
   the `footstep` events, and how fast a planted foot travels;
4. retimes the walk so its feet travel at the game's 1.8 m/s, and places the jog in the blend space;
5. compiles the pose graph with `graph::pose::compile_pose` and packs everything as cooked records.

`host/hero_rig.cpp` loads the package by asset id through `AnimationLibrary`. It links no importer. The
locomotion state is:

```
pose.clip idle (0 m/s) ─┐
pose.clip walk (1.8)   ─┼─ pose.blend1d  x_parameter=speed  sync=true ─ pose.foot_ik weight=feet ─ state
pose.clip jog  (its own)─┘
```

`sync` aligns the three clips by their MARKERS — `l_down` at the left foot's contact, `r_down` at the
right's — so at any speed between a walk and a run the two put their feet down together. Every clip
in a synchronised space needs the same markers; a clip without them sends the whole space back to
normalised time. Foot placement names the legs' joints (`thigh.L`, `shin.L`, `foot.L` and the right's),
its `pole` is the direction the knees bend (−Z here: the hero faces −Z), `ankle_height` is the
skeleton's, and `max_pelvis_drop` is 0.2 m: on a stair a walk's trailing foot can be three treads
below, and hips that dropped to reach it would climb squatting.

**Jumping is a blend by speed.** The library's jump is a hop with the arms held straight out, right for
nobody at a run. The cook cuts two more clips from the jog — its flight, off the right foot, and the
reach for the ground with the left — slows them to the jump's length, and the `jump` and `fall` states
blend from the hop to them over `speed`.

**So is landing.** A crouch is right for a hero who lands standing. Played at a run it drags
both feet, so the `land` state blends from the crouch to the locomotion space by speed.

Two things a host must do for the feet to land:

* **Hand the animation system a ground.** `AnimationSystem::set_ground_probe` with an
  `animation::PhysicsGroundProbe` over the world the character walks in. It skips the character's
  own capsule by the entity in its user data, which `CharacterAdapter` puts there.
* **Keep the character's node's WORLD transform current.** The system places each foot's probe
  through the entity's `WorldTransform`; a host that sets the node's local transform must
  `SceneTree::propagate()` before the frame's Animation stage. Without it every probe is cast at the
  world's origin.

## The camera, and what keeps it off the walls

The game asks for a framing; the camera server's rig decides where that puts the camera. The rig
(`third_person_rig` in `host/tps_host.cpp`) is the composition `camera-system` names: a target, an
orbit, a shoulder offset, a collision node and a lens. Each frame:

```cpp
camera.begin_frame();
camera.evaluate(rig, context);          // the collision node publishes a sweep and a ray
resolver.resolve(camera);               // the physics world answers them for the next evaluation
```

`cy::game_backend::CameraCollisionResolver` (`cy/game_backend/camera_collision.h`) answers a
collision query with a sphere swept from the target toward where the rig wants the camera, and an
occlusion query with a ray back. `set_ignored` takes the framed character's own body. The node's
`PullIn` response puts the camera in front of the wall at once and eases it back out by its
`recovery_half_life` when the wall clears.

`Camera.setTarget` carries an absolute yaw, pitch and distance; the orbit takes look deltas and a
normalised zoom. The host turns the difference between the framing asked for and the one last
applied into the orbit's intent. **Ask with a non-zero `blendSeconds`:** zero is a CUT, which resets
the rig's smoothing — and with it the collision's recovery — every frame. The director cuts on its
first request and blends after.

## The level

The RTS test map's cook is a general one: `cy_rts_map_cook` takes any `.cymap`, and the sample's
`CMakeLists.txt` cooks `hillside.cymap` beside the binary. The host loads the package by id and
builds its colliders: the terrain as the triangles the frame draws (one static triangle mesh), each
placement as the box round its mesh, and the courtyard's pieces (`host/level.cpp`) as boxes, the ramp
turned. The trees' trunks are solid too, a body for each kind of tree in each 16 m of ground
(`samples/plants/plant_trunks.h`); bushes and ferns are walked through. The sample runs on **Jolt**: the reference backend collides every shape as its bounding box,
which makes a ramp a block and a hillside a plateau.

## The frame

`host/render.cpp` follows `samples/13-rts-api/host/map_render.cpp`: `FrameAssembly` and
`FrameRecorder`, the standard material and its texture table, one geometry lookup for rigid and
skinned draws. What this frame adds:

* **The temporal upscaler.** `AssemblyDescription::post.temporal_upscaling`, `render_width` and
  `render_height` from `upscale::render_extent_for`, `produced_temporal_stage`, the jitter from
  `upscale::jitter_config_for`; `upscale::TemporalUpscalePass` bound to the assembly's temporal
  framework and handed to `FrameSinks::temporal`. Every screen-space stage — ambient occlusion, the
  GI — is created at the RENDER extent; the material sampler takes `upscale::texture_lod_bias`.
* **A sky** (`host/clouds.h`). The engine fills a volume of cloud density on the device
  (`sky::CloudDensityPass`) and gives the march through it (`cy.volumetric_cloud`). The game's half is
  `shaders/hillside_sky.slang`, drawn in the frame's sky pass where the depth is still clear: a clear
  day's gradient and the sun, with the clouds over them. Over a valley the clouds in view are low
  and ten kilometres off, so the volume is the finest profile's: the others' cells are 340 m wide
  and more, and show as boxes. The march is the balanced one. `--no-clouds`, and a device that cannot fill
  the volume, draw a dome of bands instead.
* **A ground of photographs.** The terrain is shaded from its layers
  ([`cy::rendering-layered-ground`](../../src/rendering/layered_ground/README.md), the RTS map's) by a
  pipeline chosen for that one draw. Its layers are 1024 texels a side, kept compressed on the device
  and sampled anisotropically, so paving stays paving at a glancing angle. The boulders and the outcrop
  turn into that ground at their foot (`meets-ground` on their material). `--baked-ground` draws the
  cook's albedo and the rocks without it.
* **Materials with relief.** The hero, the walls and the paving bind normal and
  occlusion-roughness-metalness maps; the hero's visor binds an emission map. The stone's colour and
  data are BC7. Its normals are not: BC7 bent them by three degrees on average and by far more at a
  joint.
* **Trees.** The level's scatter says where a pine, an oak, a bush or a fern stands; `render.cpp`
  maps each to a plant of `content/vegetation`, and `foliage_surface::FoliageSurface` gives the
  recorder a pipeline for their draws in the depth, shadow and opaque passes. Each plant is an
  instance with its own level and sway. [The module's
  README](../../src/rendering/foliage_surface/README.md) has the four things a renderer does.
* **The sun's map round the hero**, 52 m across, rather than round what the camera looks at: the
  shadows that matter in a third-person view are the ones at the character's feet.

## Grass

![The hill and the view back down, without grass and with it](../design/images/third-person-grass.png)

The hillside's grass is generated on the device. `host/grass.cpp` lays patches once, at start-up
(`foliage::cover_ground`): one square metre each, where the cooked layer map is painted with grass or
meadow. None is laid on the road, the rock, the sand or the courtyard, under a building, on a slope
past 38 degrees or under the pond. Every frame the processor picks the patches in view, nearest
first, and a compute pass turns them into blades that two indirect draws put in the frame's own
passes, so they take the sun's shadows, the GI, ambient occlusion and fog. The hero lays the grass
flat where it treads, and it stands up again over twelve seconds. The blades sway to
`cy/foliage_wind.slang`. They cast no shadow: a blade is narrower than the shadow map's texel. Within
three and a half metres of the eye a blade is held under it (`foliage::grass_height_by_eye`), or a
camera orbited down to the ground would see three blades and no hero.

`--grass off|low|medium|high`, `high` by default. A device that cannot expand grass draws none, and
the report's `tps render grass` line says why.

![The same ground at off, low, medium and high](../design/images/third-person-grass-tiers.png)

RTX 5060, 1920x1080 (the scene at 1286x724), Development, no validation layer, averaged over the
scripted run, with the trees, on a machine busy with other builds:

| Tier | Reach | Blades drawn, mean / most | Ceiling | Expand | Prepass | Opaque | Whole device wait |
|---|---|---|---|---|---|---|---|
| off | — | 0 | — | — | — | — | 8.3 ms |
| low | 30 m | 11,247 / 37,380 | 80,000 | 0.02 ms | 0.02 ms | 0.06 ms | 8.4 ms |
| medium | 48 m | 67,915 / 148,558 | 200,000 | 0.04 ms | 0.08 ms | 0.14 ms | 8.5 ms |
| high | 70 m | 229,243 / 370,432 | 400,000 | 0.08 ms | 0.25 ms | 0.31 ms | 9.0 ms |

Medians of three runs each, taken while the renderer still waited for every frame. The GI goes from 2.2 to 2.4 ms with it, because it resolves a busier picture.
Planning costs the processor 0.3 to 0.8 ms. `high`
meets its ceiling in 193 of the 1183 timed frames, on the hill, where the farthest patches are left
out.

[Measured](#measured) has the trees and the grass together, and what they cost on the hillside.

## Testing a game like this

* **A digest.** The host folds every frame's hero placement, camera position and skinning matrices
  into one number; two runs must print the same. It is what catches a host that is not
  deterministic, before a golden image does.
* **A scripted player** (`host/script.h`): key edges at fixed frames through `InputServer::inject`,
  the door a recorded replay uses. A tap is both edges in one frame.
* **A negative control.** `--no-behaviours` runs every line of C++ with no game behind it.
* **A golden still and a budget** (`smoke.third_person_render`), the drawn run's gameplay held to
  the headless run's.

## Measured

RTX 5060, 1920x1080, Development, no validation layer, the 1200-frame run with everything on and no
stills written. Five runs of each in turn, the medians of the runs, on a machine other builds shared
(load 3 to 10 on 24 threads):

| Run | p50 | p99 | worst | on the device, p50 / p99 |
|---|---|---|---|---|
| waiting for each frame, shadows cast by the tree on screen | 10.3 ms | 15.4 ms | 16.3 ms | 7.5 / 12.3 ms |
| as it is | 7.9 ms | 12.6 ms | 13.6 ms | 6.4 / 10.5 ms |

**The 99th percentile holds 16.7 ms** in all five, at 12.2 to 16.1 ms. In the slowest run five frames
went over, to 19.3 ms: every host stage in them took two to four times as long at once, with the thread
running. Two things made the difference:

* **The game runs beside the device.** The renderer submits a frame and leaves it. The next step and
  the grass's plan run while the device draws, and the host waits just before the GI's update, the
  first thing to write what the device reads. Only one frame is ever on the device.
* **A tree's shadow is cast by a coarser tree**, in a draw of its own, and a tree the camera does not
  see is drawn into the shadow map alone. That is 1.4 ms of the device on the hill.

`--pass-log <file>` writes each pass's device time as CSV. On the grassy hill, the dearest place:

| Pass | Before | Now |
|---|---|---|
| everything | 11.5 ms | 10.0 ms |
| the GI's probe trace | 2.4 ms | 2.4 ms |
| opaque | 2.0 ms | 1.6 ms |
| depth prepass | 1.5 ms | 1.1 ms |
| the sun's shadow map | 1.6 ms | 1.0 ms |
| temporal upscale | 0.9 ms | 0.9 ms |
| ambient occlusion, both passes | 1.4 ms | 1.4 ms |

Every run, with its load and clocks, is in
`openspec/changes/add-third-person-character/evidence/budget.txt`, and what each feature costs in
`combined-cost.txt` beside it.

## Playing it

`just play-tps` plays the hillside in a window under the desktop play host — [Making a game
playable](playing-a-game.md) is how. W A S D (or the left stick) move the hero in the camera's frame,
left Shift (or the left stick pressed) runs, Space (south) jumps, the mouse (the right stick, the
arrow keys) orbits the camera, and Esc (Start) pauses. The mouse turns the camera by
`CameraDirector`'s `mouseRadians`, 0.0025 a count, times the menu's sensitivity; a mouse at rest
hands the yaw back to the hero's heading as a still stick does. The camera's focus is the hero at
the frame's own time between ticks, as the host draws it. Walls a metre in from the terrain's edge,
not drawn, keep a played hero on the map. `integration.third_person_play` and
`smoke.third_person_play` are the suites.

## Frame spikes

Played at 1080p, the game averaged well inside its 16.7 ms, but a few frames in two hundred took 25
to 35 ms. `--frame-log <file>` found them. It writes one CSV row for each frame, with the play
host's phases and the game's own numbers: Swift's frame, the stages, the GI host and its field,
probe and card stages, the bricks the field solved and the placements it sampled, audio, and the
renderer's recording, device wait and GI device time.

Every slow frame was the game's update, and inside it the GI's distance field. The hero had crossed
a 1.25 m brick, the clipmaps scrolled, and the field solved the 256 bricks it uncovered, or 512 when
the 2.5 m level crossed too. Each brick sampled about 44 of the courtyard's 53 placements. The cull
that should have skipped the far ones compared their bounds against the brick's largest sample, and
that largest was folded with `max` from 1e6, so no placement ever failed the comparison.

The fix is in `DistanceField`. Far placements are taken nearest first and the loop stops at the
first one that cannot lower a sample, so a brick samples 1.7 placements on average. A scroll's bricks
are also solved on the job system the field is given (`set_job_system`; the game gives it the hero
rig's four workers), with every level's bricks in one batch, and stored in the order a serial scroll
stores them.

| 6 runs, 1026 frames | p50 | p99 | worst | device wait p99 |
|---|---|---|---|---|
| before | 10.4 ms | 32.0 ms | 36.5 ms | 6.8 ms |
| after | 10.6 ms | 14.0 ms | 16.0 ms | 6.8 ms |

These runs were made with the processor's clock down: the frame waits idle for the device, and the
powersave governor slows the processor. With the clock up the median is 7 ms. A scroll frame still
costs 3.5 ms of field and 1 to 2 ms of probe and card work, and it is the worst frame of a run.
`smoke.third_person_play` holds the 99th percentile and the worst frame's work, and the device wait,
to the budget. The change's records are in
`openspec/changes/fix-third-person-frame-spikes/evidence/`.

### The scripted run's worst frames

`--frame-log` works on the `--render` run too, and writes the device's own time and, on Linux, how long
the frame's thread ran and how long it was ready but not running. That tells the engine from the
machine. The run's frames of 30 ms and more were four things:

* **The sky, integrated again as the eye climbed.** The irradiance and the view table were rebuilt on
  one thread, 9 ms, each time the camera rose half a metre, on the same frames of every run. They now
  hold until the eye has moved four metres (`sky::same_sky_place`), and are built on the workers,
  eight frames to a table when only the eye has moved (`SkyViewTable::follow`).
* **The device's clock after a still.** While a PNG is written the device idles, and the next few
  frames take it four to six times as long. All 31 such frames in twelve runs were within 12 frames of
  a still. Playing writes none, and `--no-stills` times a run without them.
* **The processor's clock.** Under the powersave governor the thread is running, and everything on it
  takes four times as long.
* **Other processes**, where the thread was queued: 8 of the 35 frames over 25 ms.

## Pitfalls

* **A turned box held upright.** The GI once held the ramp as the upright box round it, and the hero
  went black over its foot: to the GI it stood inside a stone. `GiBox` keeps its turn
  (`integration.third_person_light`).
* **Adaptive screen probes over grass.** The GI adds one where depth breaks inside a tile, and over
  grass that is every tile: a third of its time there, for a picture no different. The demo adds none.
* **A character on two coplanar floors** — the terrain flattened at zero and a floor box at zero —
  stands on whichever the sweep met first. The courtyard's floor collider is a centimetre higher, so
  the game hears stone there.
* **A placement on the scripted path** is an obstacle the script does not steer round: the log pile
  once stood across the ramp's foot and the hero ran in place against it for a second.
* **A shadow map that follows the hero** moves a whole texel at a time (`set_camera`). Moved by less,
  every edge crawls while the hero walks.
* **A material colour above one** reflects more than it receives, and the GI then feeds its own cache
  until the picture is blue noise. The map's cook refuses one; brighten the texture instead.
* **Golden images and the device GI**: a GI frame is the same twice only if its screen probes' slots
  are taken in a fixed order. They are (`render.gi_gpu_resolve`'s spent-capacity case); a change
  that brings back an atomic in the placement brings back a flaky golden.

## Not built yet

No stair, arch or railing mesh in the kit.
The clouds cast no shadow on the ground, and the
GI's sky is one constant radiance. The hero does not lean into a turn. The grass has no flowers, seed
heads or clumps of other species, and beyond its reach the hillside is a bare texture. Root motion is not used: the clips are in place and the game moves the
capsule. Metal and D3D12 compile the frame's shaders and have not run it.
