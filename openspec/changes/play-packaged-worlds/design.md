# Design

## What the editor's Play mode did before this change

Read from `src/gameplay/play/src/session.cpp` and `samples/05b-editor-window/runtime/`.

| | Play mode | How |
|---|---|---|
| Entities | every live node, with its parent and transform | `PlaySession::enter`, one entity each, named `node<ordinal>` |
| Simulated components | `Collider`, `RigidBody`, `StaticBody`, `KinematicBody` and joints | read by component name; Jolt, 60 Hz |
| Not read | triggers, physics materials, `CharacterBody` | — |
| Terrain | drawn, **not solid** | nothing made a body of it |
| Swift build | `project.build` compiles `<project>/game` to `build/script-module/out/libCyGame_g<N>.so`; Play loads the newest | `cy_swift_module.py`, debug |
| Attaching | one instance for each node with a `ScriptBehaviour`, by its `class` field, in file order | `BehaviourRuntime::create` |
| Exports | every other field of the component overrides the export of its name: Bool, Int, Float, Double, Text; a refused one stops Play and is named | `BehaviourRuntime::set_export` |
| Ticking | physics, then `onFixedUpdate`, animation, `onUpdate`, graphs, once per tick | `tick_gameplay` in `main.cpp` |
| Lifecycle | `onCreate` and `onDestroy`; **no** `onEnterTree`, `onReady`, `onEnable`, because the scene tree was never pumped | — |
| Node paths | `@Node` and `SceneTree.find` **unavailable**, and the authored names were not there to find | — |
| Input | **none**; `Input.action` is unavailable | — |
| Camera | the editor's, or an authored `Camera`; a behaviour **cannot** drive one | — |
| Collisions, queries, forces, characters | **unavailable** | the contacts were raised, and nobody read them |
| Also there | audio, animation rigs, gameplay graphs, GI and VFX parameters | the editor's own services |
| Stop | restores the document byte for byte | snapshot |

A world whose terrain has painted layers **could not enter Play at all**: the ground reads its images on a
job system, Play's animation started another, and a process may have one. They now share it
(`shared_workers.h`). And Play pressed in the first seconds, before the editor had the terrain built, would
have dropped everything; it is refused by the terrain's name.

So Play mode was not yet a reference for a game with a player. It is now the same code as the packaged
one, and the rows in bold are filled for both.

## Decisions

**1. One runtime, two hosts.** `AuthoredPlay` owns what a game on an authored world is: module, scene
bridge, bodies, queries, characters, camera, ground, and the order of a tick. A host gives it a
`PlaySession`, an input server and, when it has them, services of its own. The editor keeps what only an
editor does: finding the newest build, hot reload, the catalogue of exports, audio, animation, GI, VFX.
Porting the packaged game to a runtime of its own would have been two implementations to keep equal.

**2. The order of a tick.** Input is resolved, the solver steps, contacts are delivered, behaviours run in
file order, characters move, placements are written back. Physics first is what Play already did, and it
means a behaviour reads this tick's contacts.

**3. The ground is the drawn triangles.** `describe_collision` makes a height field, which drops every
quad touching a hole's samples: up to four times the hole. A body would fall through a rim that is drawn.
One static triangle mesh of the region's own snapshot, from which the hole's triangles are already gone,
is solid exactly where there is ground. Its cost is in `evidence/cost.txt`.

**4. A fixed set of actions.** Projects have no input map in the editor. Both hosts declare the same seven
actions (`gameplay_input.h`), and a behaviour reads them by name. The packaged fly-through keeps its own
actions; consumption is per action, so the two sets share keys without hiding each other.

**5. A behaviour's camera replaces the fly-through when it asks.** `Camera.setTarget` and `overridePose`
are the existing calls. Until one is made, a packaged world flies as before. The rig pulls in at solids
and ignores characters. Distance 0 is first person.

**6. A character's node is its capsule's centre**, as a body's node is its body's. The behaviour owns the
rotation.

**7. The package compiles Swift itself**, in release, with `--static-stdlib`, from `<project>/game`. The
newest editor build is a debug one and may be older than the source. It ships in `lib/`,
where the signed `ship.manifest` covers it like the game's own binary, so an altered one is refused by
name. `module.toml`, in the world's own checked list, states the ABI it was compiled against, and an
older engine refuses it before the library is opened.

**8. Refusals come before the window.** The packager refuses a world naming a class its module lacks, and
the game checks again at launch, because a package can be damaged after it is made.

**9. The window is tested too.** The comparison drives the editor's Play code without its window, which did
not show the job system. `smoke.editor_window_play` plays the level in the editor a person opens.

**10. State is compared as text.** `AuthoredPlay::describe` prints every node's placement and every export
by their bits. A run prints it, so two runs, or a run and Play mode, differ by a readable line.
