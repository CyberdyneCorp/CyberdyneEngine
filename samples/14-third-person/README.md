# samples/14-third-person — a third-person game, written in Swift, drawn by the engine

A hero runs across a courtyard, climbs its stairs, jumps, turns the camera round itself until a wall
pushes the camera in, runs down a ramp and up a hill, jumps again and looks back down the valley.
**Every decision is the Swift game's** (`game/`); the C++ host (`host/`) builds the level, binds the
engine's adapters and draws the frame.

![The run: on the stairs, a jump on the platform, the camera pulled in by the north wall, down the ramp, a jump onto the hill, and the view back down](../../docs/design/images/third-person-run.png)

[The video](../../docs/design/videos/third-person.mp4), with the game's own sound: the footfalls on
stone and on grass, the jumps and landings, the wind and the birds. The wind is a STREAMED track
(issue #87): `content/audio/ambience/hillside_wind.ogg`, cooked at build time by `cy_audio_cook` into
`hillside_wind.cyaudio` beside the binary, read from disk a chunk at a time on the async service and
decoded on the job system into a half-second ring.

```
just play-tps                                  PLAY IT: the hillside in a window (below)
just run-sample third-person                   1200 frames of scripted play, headless, then the report
just run-sample third-person --no-behaviours   the negative control: the same host with no game
cy_sample_third-person --render <dir>          the run drawn at 1920x1080: seven stills
    --width <n> --height <n>   --video <dir> [--video-every <n>]   --audio <file.wav>
    --upscale native|quality|balanced|performance   --no-upscale   --no-gi   --no-ao
    --grass off|low|medium|high   --no-plants   --no-clouds   --baked-ground
    --no-shadows   --no-validation   --stills <every n>   --trace <every n>   --frames <n>
just capture-third-person                      the images and the video below
just capture-play-tps                          the played film and its stills
ctest -R third_person                          the run, its digest, the golden, the budget, the play
```

## Playing it

`just play-tps` opens the hillside in a window through the desktop play host
([`samples/play`](../play/README.md)), and the hero is yours to run anywhere on it — walls a metre in
from the terrain's edge, not drawn, keep it on the map. The picture needs the Vulkan renderer
(`-D CY_RENDERER_VULKAN=ON`); `--window`, `--fullscreen`, `--no-vsync` and `--bindings <file>` are
the play host's.

| | Keyboard and mouse | Pad |
|---|---|---|
| move | W A S D, in the camera's frame | left stick |
| orbit the camera | the mouse (raw counts, relative mode), or the arrow keys | right stick |
| run | left Shift | left stick pressed, or east (B, Circle) |
| jump | Space | south (A, Cross) |
| pause | Esc | Start |

The mouse orbits the camera at the director's 0.0025 radians a count, scaled by the sensitivity the
pause menu sets — applied once, there — and the camera's collision rig keeps it off the walls as it
does in the scripted run; when the look rests and the hero moves, the camera swings back in behind
it. Esc, or the window losing the focus, pauses: the menu sets the sensitivity, inverts the look's Y,
and resumes or quits.

Played at 1920x1080 without v-sync on the RTX 5060 (`smoke.third_person_play`'s timed run), a
frame's work is **7 to 11 ms at the median, 14.0 ms at the 99th percentile and 16.0 ms at worst**
over six runs, against 16.7 ms, with no validation error in any frame. The test holds the 99th
percentile and the worst frame as well as the mean. Before December 2026 the 99th percentile was 27
to 33 ms. The GI's distance field re-solved the slab it uncovered from every placement in the
courtyard each time the hero crossed a brick ([the guide](../../docs/guides/third-person-demo.md#frame-spikes)).
`--frame-log <file>` writes every frame's phases and the game's own timings as CSV.

[Video: the hillside played](../../docs/design/videos/third-person-play.mp4), its hands a script
pushed through the platform (`play/capture.input`).

| The camera orbited | Up the stairs | On the hill | The pause menu |
|---|---|---|---|
| ![](../../docs/design/images/third-person-play-orbit.png) | ![](../../docs/design/images/third-person-play-stairs.png) | ![](../../docs/design/images/third-person-play-hill.png) | ![](../../docs/design/images/third-person-play-menu.png) |

`samples/04-character` is the same kind of game at ABI 1.0 — a capsule, headless, its every value
carried across components by its host. This one is what the ABI has grown into: the game calls the
engine itself, and the engine draws it.

## Shipping it

`just package tps <linux|windows|macos|host>` packages the hillside as a self-contained artefact — the
executable, its Swift module, its cooked content cut into chunks under a signed manifest, the
licences and the changelog. Unpacked anywhere, `./bin/cyberdyne-tps` verifies every file before it
starts and plays with no arguments; its settings file, crash reports and unpacked content live in the
user's directories. Its settings are `window`, `fullscreen` and `vsync`. [`docs/guides/shipping.md`](../../docs/guides/shipping.md) is the guide.

## What the game does, and through what

| The game does | Through | Phase |
|---|---|---|
| makes the hero a capsule on its own node: 1.8 m, a 0.35 m step offset, a 50-degree slope limit | `CharacterController.create` | none (`onCreate`) |
| gives it an animator over the host's `hero` rig, and plants its feet | `Animator.attach`, `Animator.set("feet")` | none |
| reads the stick, the jump and the sprint | `Input.action` | fixed (`onFixedUpdate`) |
| turns the stick into the camera's frame, accelerates, turns the hero's facing by a half-life, jumps with coyote time | its own arithmetic, `CharacterController.move` | fixed |
| sets the locomotion blend space's speed, fades foot placement out in the air, plays jump, fall and land | `Animator.set("speed")`, `Animator.play` | fixed |
| hears the clips' footfalls and plays a step at the foot that fell, stone or grass by what the capsule stands on | `Animation.events`, `Animator.jointPose`, `CharacterController.state`, `Audio.play(at:)` | frame (`onUpdate`) |
| reads where its feet were placed | `Animator.footPlacement` | frame |
| turns the camera with the look stick, swings it in behind a moving hero, pulls it back at speed, and asks for that framing | `Input.action`, `Camera.active`, `Camera.setTarget` | frame |
| sees how far a wall pulled the camera in | `Camera.view` | frame |
| starts the wind — the host's streamed bed (`Audio.stream`, ABI 1.18) when it registered one, else the in-memory loop — and a bird in the woods every few seconds | `Audio.track`, `Audio.stream(options:)` or `Audio.play(options: loop)`, `Audio.play(at:)` | none, then fixed |

Two components cross the boundary, both from the game to the host (`game/Contract.swift`):
`HeroPose`, the hero's facing, which the host turns the hero's node by when it moves the node to the
capsule — ABI 1.14 has no entry that turns a scene node — and `HeroReport`, what the game counted,
which the host prints and never acts on.

## What the engine does

| | |
|---|---|
| **the hero's legs** | `cy::animation::AnimationSystem` over the `hero` rig the build cooks (`hero/`, `cy_hero_cook`) and the host loads by asset id (`host/hero_rig.h`): a CC0 soldier of 63 joints, six clips of a CC0 motion library retargeted onto it, and a program whose locomotion state is a one-dimensional **blend space** over idle, walk and jog, synchronised by the clips' foot markers, through **foot placement** on both legs. Its ground is the physics world (`animation::PhysicsGroundProbe`), so the feet stand on the stair the capsule climbed and on the slope it runs up |
| **the stairs and the slope** | `cy::physics::CharacterController` over the Jolt world: the terrain as the triangle mesh the renderer draws, the courtyard's pieces and the map's buildings as boxes. Eight 18 cm risers climbed, a 10-degree ramp, a 20-degree hillside |
| **the camera** | a third-person rig on the camera server — target, orbit, shoulder offset, **collision**, lens (`host/tps_host.cpp`) — whose batched collision and occlusion queries `cy::game_backend::CameraCollisionResolver` answers against the physics world every frame: a sphere swept from the hero's head toward where the rig wants the camera, the hero's own capsule passed through |
| **the sound** | the audio server with a listener at the camera, six clips synthesised at start-up (`host/sounds.h`), and a stream player on the hero rig's job system streaming the cooked ambience as the track `ambience.hillside` (`--ambience <file>` names another; a build with `CY_AUDIO` off cooks none and the game plays its loop) |
| **the trees** | fir trees, broadleaves, bushes and ferns derived from CC0 models ([`content/vegetation`](../../content/vegetation/README.md)), cooked by `cy_plant_cook` into `hillside.cyplants` and drawn through [`cy::rendering-foliage-surface`](../../src/rendering/foliage_surface/README.md): leaves cut out and lit through, three levels with a dithered cross-fade, and a breeze. The level's scatter says where they stand. `--no-plants` draws the kit's stylised ones instead |
| **the frame** | `host/render.h`: the cooked hillside shaded from photographed layers, its foliage and kit, the courtyard's masonry with its relief, the engine's volumetric clouds, the hero skinned on the device, the sun's 2048-texel shadow map round the hero, ambient occlusion, the device GI over the courtyard's boxes, **grass** expanded on the device where the level is painted with it (`host/grass.h`, [the guide](../../docs/guides/third-person-demo.md#grass)), and the **temporal upscaler** at Quality — the scene at 1286x724 reconstructed to 1920x1080 |

## The frame budget, measured

On the RTX 5060 at 1920x1080, Development, no validation layer (`smoke.third_person_render`'s timed
run): **a frame 11.7 ms on average**, on a machine shared with other work — recorded, submitted and
waited for — against a budget of **16.7 ms** (sixty frames a second); the wait for the device about
9.5 ms, of which the GI 3.1 ms. The game's own frame — the hero, the camera, and the GI's host
update, which is most of it — is about 1 ms. Side by side with the kit's trees the plants add about
1 ms to the device's time and 1 ms to the processor's
([the measurements](../../openspec/changes/add-forward-foliage/evidence/cost.txt)). Natively at
1920x1080 with temporal antialiasing instead of the upscaler the frame is about 20 ms, over the
budget. The guide has the frame with each feature off, measured before the plants.

## What the tests check

`integration.third_person_sample` runs the host as a separate process, headless, and reads the
report: the hero stepped up at least eight risers and its feet reached the platform's 1.44 m and the
hillside above it; it ran at the run's speed and walked; it jumped twice and landed twice, and every
state of the program played; foot placement solved on all but the first frame, moved a foot by more
than four centimetres on the stairs and the slope and lowered the hips; footfalls were heard on
stone and on grass and no voice was dropped; the wind and a bird played; the physics world answered
the camera's sweeps, the north wall pulled the camera to under half its distance, and the game saw
it closer than it asked for. Two runs print the same report and the same **digest** — every frame's
hero placement, camera position and skinning matrices folded together. With `--no-behaviours`
every line of C++ runs and nothing moves, sounds or collides.

`integration.third_person_hero` reads the cooked hero as the host does: the figure stands 1.8 m tall
with every vertex's weights summing to one, planted feet slide under 6% of the walk's and the run's
speed, a jump from a stride is a leap with the arms down, a landing in stride does not crouch, and damaged records are refused.

`integration.third_person_play` plays the game headless with hands written down in `play/*.input`
and pushed through the platform: a mouse count orbits the camera by the director's 0.0025 radians,
W and Shift run the hero the way the camera looks at the game's run speed, Esc pauses the hero and
the camera until Esc again, and a pad orbits and walks. `smoke.third_person_play` draws it in a
window: every frame presented without a validation error, the game the headless play run's, and a
1080p frame's work under 16.7 ms.

`smoke.third_person_render` draws the run three ways — headless, at 480x270 with the validation
layer, at 1920x1080 without — and holds the drawn run's gameplay to the headless one's, frame 880 to
`tests/references/third_person_0880.png` texel for texel, and the 1080p frame to 16.7 ms.

## Three defects this demo found, fixed at their roots

1. **A character stepping from one body onto another was thrown by the distance between their
   origins.** `CharacterController::update_ground` measured a platform's motion against the ground
   body it had just overwritten, so the step from the terrain onto a stair's tread read as a
   platform that moved four metres in a tick: the hero was thrown four metres back from the first
   riser, and forward again from the next. `integration.physics_behaviour`'s "walking from one static
   body onto another is not a ride on a platform".
2. **A camera pulled in by a wall poked through it on every other frame, and snapped out when it
   cleared.** The rig's collision node published its next queries from the position the last answer
   had pulled it to, which the next sweep found clear; and a clear answer did nothing, so the
   recovery never eased. `unit.camera_system`'s two wall cases.
3. **The device GI's frame was not the same twice once its screen probes ran out of room.** The
   adaptive probes took their slots with an atomic, so which candidates a spent capacity refused was
   the order the device reached them in. They now take them in cell order, as the host does.
   `render.gi_gpu_resolve`'s spent-capacity case; the golden here depends on it.

## Known limits

* The plants are not in the physics world: the hero walks through them, as through the kit's. The
  breeze is a formula of the sample (`host/breeze.h`), one for every tree and blade, not the
  engine's wind field. Their textures are uncompressed, 46 MB beside a 12 MB level.
* The level's pieces are boxes, and the ramp a turned one: there is no stair mesh, arch mesh or
  railing in the RTS kit, and the GI holds the ramp as the box round it.
* The run is the library's jog with a little of its walk; the sprint it also has is not used. The hero
  does not lean into a turn.
* The clouds cast no shadow, and the GI's sky is one constant radiance rather than the sky drawn.
  Clouds that cross the top of the frame smear a little where the volume is coarse.
* The scripted run has no mouse: its camera turns with the arrow keys. `--play` is the mouse, the
  pad, the window and the pause menu; `--render` still draws offscreen and writes images.
* No sound device when played: the mix goes to the null backend, as the scripted run's does unless
  `--audio` writes it to a file.
* Linux and Vulkan only were run. The frame's shaders compile for Metal and D3D12; the sample needs
  Swift, `CY_ANIMATION` and `CY_PHYSICS`, and declares nothing without them.
