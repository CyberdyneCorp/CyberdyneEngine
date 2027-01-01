# samples/17-authored-world — a world made in the editor, as a game

![The packaged world beside the editor's viewport](../../docs/design/images/packaged-painted-foliage.png)

`project/` is an editor project: a hill, a road, two painted layers, a sun, clouds, and fir trees,
broadleaf trees, shrubs, ferns and grass painted on the ground. This sample turns it, or any project
like it, into a game that holds the same ground and the same plants.

The project's second world, `worlds/dusk.cyworld`, is a path through a wood at dusk in a drifting mist, two lamp posts, a
lantern and a floodlight over a slatted roof. `dusk.cyscript` makes it. Its lamps are as bright as real ones, 2200 candela
in a post and 9000 in the floodlight, under an `Exposure` of EV 3.7.

![The dusk world: cones under the lamps, and the floodlight cut into shafts by the slats](../../docs/design/images/volumetric-fog-lamps.png)

The third, `worlds/abbey.cyworld`, is a ruined abbey by moonlight, for the pictures of the README and the
[volumetric fog guide](../../docs/guides/volumetric-fog.md). `abbey.cyscript` makes it: it imports the models and the
stone's image that `tools/content/make_abbey_kit.py` made, and gives them the graphs in `project/materials/`. The stone
and the boulder come from the CC0 rock in `content/terrain` and `content/rocks`. `just photograph-abbey` draws its
pictures.

![The abbey with the fog off and on](../../docs/design/images/volumetric-fog-abbey-off-on.png)

`playable/` is a second project, a level to play: a road, a pit, crates, a gate and a player, a relic and its
guard, driven by five Swift behaviours in `playable/game/`. Its `project.json` declares a name, a version and an
icon, and the packaged game carries them; [the shipping
guide](../../docs/guides/shipping.md#a-world-made-in-the-editor) says how.

![The packaged level being played](../../docs/design/images/packaged-playable-world.png)

![In the packaged level: the embers by the gate, the guard at its post, and on its way to the player](../../docs/design/images/packaged-animation-and-effects.png)

```
just package world linux                                     the sample, packaged
just package world linux --project <dir> --world <file>      a world of your own
just author-sample-world                                     make project/ again from its three scripts
just author-playable-world                                   make playable/ again from its author.cyscript
ctest -R "authored_world|packaged_world|playable_world"      the tests below
```

From a build tree, without packaging:

```
S=build/dev/samples/17-authored-world; P=samples/17-authored-world/project
$S/cy_world_cook --source $P/export/wood.cyground --project $P --engine . \
    --plants build/dev/samples/plants/vegetation.cyplants --out /tmp/wood
$S/cy_sample_authored-world --world /tmp/wood --play           fly through it
$S/cy_sample_authored-world --world /tmp/wood --picture a.png  one picture; --seconds <s> is the time it is of,
                                                               and --ticks <n> plays n steps before it
$S/cy_sample_authored-world --world /tmp/wood --check          load it and say what it holds
```

Playing: WASD and the mouse, or a gamepad's sticks; Q and E go down and up; Shift hurries. In a level whose
behaviours drive the camera, the same keys are the player's, and Space jumps.

## What runs in a world

`cy::game-backend-play` (`src/game_backend/play/`) runs the world, and the editor's Play mode runs it with
the same code.

| In the world | In the game |
|---|---|
| `ScriptBehaviour` | An instance of its Swift class, with the exports its author set, ticked at 60 Hz |
| `Collider`, `RigidBody`, `StaticBody`, `KinematicBody`, joints | Bodies in the solver. A behaviour moves one with `RigidBody`: the solver writes its node, so writing the node does nothing |
| "Global Illumination" | Lights the surfaces and the fog as it does in the viewport, in a mode that lights a frame. The bodies that move, move in it. A world without the node pays nothing for it |
| The terrain | Solid where it is drawn, open where a hole is cut |
| A character a behaviour creates | Walks the ground; its node is the capsule's centre |
| A rig a behaviour attaches with `Animator` | Animated after the behaviours in each tick, and drawn as it is posed. Its events come with the next `onUpdate`, each once |
| `cy::vfx::Effect` | Simulated after each tick where its node is, with the object's parameters, and drawn. A behaviour reads and sets them with `VfxEffects` |
| `Input.pointer()`, `Widget` and `World.highlight` | The pointer in the picture, an interface over it, and outlines round what is selected. [`samples/12-rts`](../12-rts/README.md) is a game made of them |
| `Camera.active()` | The view, from the first time a behaviour sets it; until then you fly |

A behaviour reads these actions by name: `move`, `look`, `pointer`, `jump`, `sprint`, `interact` and `fire`
(`gameplay_input.h` has the keys), or the project's own from `game/input/actions.cyinput`, which the cook
stores as `input.cytables`. `--state <file>` writes where everything was left and a digest of every
tick, `--state-at 110,600` keeps it in `<file>.110` and `<file>.600` as well, as it was after those ticks,
and `--input-script <file>` plays a recording: `play/open-the-gate.input` plays the level through.

What the game writes with `UserData` goes to the folder that `--user-data <dir>` names. A packaged world has a folder of
its own for each player, made when the first file is written; without either, `UserData` is unavailable.

## What is heard

`cy::game-backend-sound` (`src/game_backend/sound/`) plays the world's sound, and the editor's Play mode plays
it with the same code.

| In the project | In the game |
|---|---|
| `game/audio/mixer.cymixer` | The buses. The player's volumes multiply the levels of the master, `Music` and `SFX` |
| `AudioSource` with `autoplay` | Its cue, from where it was authored, by distance and side from the camera |
| `Audio.play` in a behaviour | The cue of that file name (`game/audio/cues/step.cycue` is `step`), as it is authored where the call does not say otherwise |

- **What is packaged**: the mixer, and the cues and clips the enabled sources name. A world with behaviours takes
  every cue of the project, because a behaviour can name any of them. The packager plays each one through, and
  stops at one a game cannot play, naming the source's object, or the cue.
- **A clip is a 48 kHz, 16-bit WAV**, and is carried as it is.
- **With no sound device, or one that is lost**, the game says so and goes on in silence. `--audio off` asks
  for that.

## From the editor to the game

| Step | What it does |
|---|---|
| `world.ground.export` (editor) | Writes `<project>/.cy/cooked/worlds/<world>.cyground`: the world, and the terrain, foliage and heightmap requests the viewport's engine is sent |
| `cy_world_cook` | Evaluates those requests once with the editor's own services, and writes a directory: `world.cypak`, the ground images, meshes and materials the world uses, its material graphs and effects compiled, the baked rigs, and the cooked plants |
| `cy_sample_authored-world` | Loads the directory, checks it, and draws it with the editor viewport's `AuthoredFrame` |

- **The ground's images are compressed by the cook**, as one `.cylayer` record a layer, because a game
  holds no encoder. That takes most of a cook, so `--kept-ground <dir>` keeps the records under the
  digest of their images and a second cook reads them.
- **Where the plants stand is stored, not the strokes.** That is 87 KB here, ground included. Nothing is
  placed when the game starts, so a later change to the placing code cannot move a shipped game's plants.
- **The world keeps its path.** Every node's identity follows from it, and the clouds are shaped by one:
  read under another path, the game would have another sky than its author saw.
- **Only the species used are listed**, with what drawing them needs, so the game does not read
  `plants.txt`. The plants' models and images are one cooked file, `vegetation.cyplants`, and it is carried
  whole.
- **The same saved world and files cook to the same bytes.**
- **What is not whole is refused.** The package's entries are checked against their hashes as they are
  read, and every file beside it against the size and hash the cook recorded. The game names the file and
  does not start. The cook names the object whose file is missing, and refuses a navigation world whose
  mesh was never baked, is stale or is damaged.
- **Material graphs are compiled here, not in the game.** Each distinct graph is compiled once, and its
  shaders, parameters and images are stored in `project/.cy/cooked/surfaces/`. The cook refuses what the
  viewport cannot draw, such as a see-through graph, naming the object and the material.
- **Rigs are carried as they were baked.** The editor's `animation.bake` made them; the cook plays each once, and
  refuses one that does not load, naming it. It carries all of the project's, since a behaviour names its rig in
  Swift. A level whose editor runs without an engine bakes with `cy_world_rig_bake <project> <graph> <model>`.
- **Effects are compiled here, not in the game**, once for each `.cyvfxdoc`, into `project/.cy/cooked/effects/`.
  The cook refuses one that does not compile, or an object that sets a parameter it lacks, naming both.
- **A release build has no shader compiler**, so its packaging runs the cook of a development build in
  `build/`. `just build-engine --profile dev` makes one.

## Tests

- `integration.authored_world`: cook, load and compare plants and identities; two cooks; every refusal; bytes altered across the
  package.
- `smoke.packaged_world` (`tools/ship/test_packaged_world.py`): the world painted from nothing by an
  editor staged as a release stages it, packaged twice, unpacked, run, and compared plant by plant.
- `integration.world_sound`: a world with a source cooked, loaded and heard, near and far, left and right; the
  refusals by name; an altered clip. `integration.project_sound`: the player under it.
- `smoke.packaged_material_cook`: the level's graphs compiled, stored and loaded, and every refusal.
- `integration.packaged_presence`: the level's rig and effect carried and loaded, and every refusal.
- `integration.packaged_play`: the cooked level played with a behaviour in C: each animation event given once,
  as many motes as the effect's object asks for, a parameter the behaviour changes, and the wind
  once it has ended the first of two.
- `smoke.packaged_materials` (`tools/ship/test_packaged_materials.py`): the level cooked twice, the game
  searched for a compiler, broken shaders refused at launch, and the game's picture compared with the
  viewport's. `smoke.packaged_light` compares the level's with GI, and the abbey's;
  `smoke.packaged_waters` compares it with a wind, an ocean, a lake and a river, over the water and in it.
- `integration.authored_play`: the runtime over a real solver, with a module in C.
- `integration.authored_trunks`: a character goes round a painted tree and through a bush, an erased tree is gone, and an agent crosses a grove on a baked mesh without touching a tree.
- `smoke.gltf_textures` and `smoke.gltf_editor` (`tools/ship/`): a textured glTF in the wood, imported from the
  command line and by the editor, and the game's picture compared with the viewport's, with Play's and with the
  colours each map should give. The guide is [Importing a glTF model](../../docs/guides/importing-models.md).
- `smoke.world_module_build`: the level's Swift, compiled before the entries below and outside their time.
- `smoke.playable_world` (`tools/ship/test_playable_world.py`): the level made by the editor, packaged, played
  twice with a recording, compared with the editor's Play mode, the guard's pose included, and heard; played
  by a project's own keys; drawn, with the guard posed and the embers over their fire; an altered or missing
  module refused; installed in a home of its own and started from its menu entry, under the project's name and
  icon. In a build with no shader compiler it checks that the level is refused, and plays a copy in one colour.
- `smoke.playable_world_faults` (the same file, `--faults`): a behaviour that throws, and the worlds, the name
  and the icon the packager refuses.
- `smoke.editor_window_play` and `smoke.editor_window_play_input` (`samples/05b-editor-window/`): the level in the
  editor's own window, first untouched, then played with a synthesised keyboard and mouse.
- `smoke.ship_games` packages and launches it with the other games.

## What it does not do

- Only the trunks of painted trees are solid: branches, bushes and ferns stop nothing, and a game cannot fell a
  tree.
- No gameplay graphs or Swift `@System`s in a packaged world. The editor's Play mode has graphs.
- A mesh with a rig takes an imported material or a graph of one colour, whether or not anything animates it.
  The cook refuses a graph with a shader of its own on one, and the viewport reports it on one that is animated.
- Nothing notices that an animation graph was edited after its rig was baked. Bake it again.
- An effect's particles are drawn as sprites, as in the viewport. Effects are not in the compared state: they
  change nothing in the world.
- No streamed music (`Audio.stream` finds no track), and a source does not follow a node that moves. Neither
  does in the editor.
- A Swift trap (an index out of range, a forced nil) ends the game: a thrown error is reported and the game
  goes on.
- The simulation is drawn as its last tick left it, with no smoothing above 60 frames a second.
- The navigation mesh stays as it was baked, but for its obstacles, which come, go and move with their objects.
- Cut-out and see-through graphs cannot be packaged; the viewport does not draw them either.
- A behaviour cannot ask or change the Global Illumination, as it can in the editor's Play mode.
- Terrain, plants and characters throw back no light, and a material graph throws it back grey, as in the viewport.
- Linux with Vulkan only.
- One icon size, which desktops scale, and one name for every language.
- One terrain, unrotated and unscaled, as in the viewport.
