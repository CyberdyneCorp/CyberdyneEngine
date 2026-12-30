# `samples/`

Small, complete programs that exercise the engine through its public surface. Each milestone's
closing artefact is a sample, which is what keeps the milestone gate executable rather than
narrative.

| Sample | Milestone | What it proves |
|---|---|---|
| `00-empty/` | M0 | Opens a window, runs an empty loop through `Runtime::tick()`, writes a trace, exits cleanly. [`00-empty/ios/`](00-empty/ios/README.md) is the same project as an iOS bundle, which the `mobile` workflow packages and launches on a hosted runner (M11.e's spike) |
| `09b-animated-character/` | M8.d | Imports four Mixamo FBX exports, retargets three clips onto one rig, drives idle → walk → run → death through a compiled locomotion machine, and skins the character on the GPU — the first thing here that draws an imported mesh |
| `11-ship/` | M11.d | One project **built, cooked, packaged, installed and launched from a single recipe** — the first packaged project here, and the first thing in this repository ever to present a frame to a **window**. It is **not a game**: `m11b:the-game-exists` is red and a packaging proof does not close it. `just run-ship` |
| `12-beauty/` | M11.c | Photographs a committed scene through the engine's own assembled frame with three materials authored on the editor's node-graph canvas, compiled by the material compiler at capture time and bound as BC7 and BC5 blocks — the first frame here in which a **material** decided a pixel. `just capture-beauty-shot` |
| `12-rts/` | `order-an-army-in-an-authored-game` | The first step of a strategy game that is **only a project of the editor**, played by `17-authored-world`'s program: a map with two bases, two hundred soldiers in Swift, a strategy camera, selection by click and box, and orders along one flow field. Since then an economy, battles, a fog of war, an opponent, sound, a minimap and control groups. `smoke.rts_game` plays it packaged and in Play and compares them. [README](12-rts/README.md) |
| `13-rts-api/` | `add-swift-game-api` | An RTS unit written **only in Swift** over ABI 1.3: a camera panned by keys and the screen edge, a unit picked under the pointer by a camera ray and a physics raycast, sent to a clicked ground point by navigation, heard arriving, and built from a prefab. The host binds six adapters and carries nothing; `integration.rts_api_sample` drives it with synthetic input. `just run-sample rts-api`; with `--render <dir> --map <package>`, the session drawn on the RTS test map ([`content/rts/`](../content/rts/README.md)); with `--battle`, a battle fought in the lockstep path (ABI 1.16) with effects, lights and sound where the fog lets blue see, and a topographic minimap |
| `13-rts-selection/` | — | A strategy game's selection drawn by the engine: a squad selected by a drag box, an enemy under the cursor and a unit behind a building, marked as `SelectionHighlight` components on their entities and outlined by the frame's `SelectionOutlines` stage. `cy_sample_rts_selection --out <dir>` |
| `plants/` | — | Not a sample: the cook, the draw and the breeze of `content/vegetation`'s trees and bushes, shared by the third-person game and the RTS map |
| `14-third-person/` | — | A **third-person game written in Swift and drawn by the engine**: a skinned hero whose locomotion is a synchronised blend space through foot placement climbs stairs and runs up a hill on a cooked hillside, a camera rig whose collision node the physics world answers keeps off the walls, footsteps and ambience are heard, and the frame — shadows, ambient occlusion, the device GI, the temporal upscaler — holds 16.7 ms at 1080p. `cy_sample_third-person --render <dir>`; `just capture-third-person`; **played** in a window with the mouse orbiting the camera: `just play-tps` |
| `15-first-person/` | `add-first-person-demo` | A first-person shooter **written in Swift**: a character that walks, sprints, jumps and crouches, a first-person camera with recoil and a weapon view, hitscan shots by physics raycast, crates pushed and targets driven by the engine's AI, and a flash, bursts, sparks and scorch marks through ABI 1.11 and 1.15 — drawn with the device GI and the temporal upscaler at 6.2 ms a frame at 1080p. `just run-sample first-person`; `--render <dir>` draws it; `just capture-first-person`; **played** in a window with a HUD, a magazine, respawning targets and a pause menu: `just play-fps` |
| `16-menus/` | #29, #91 | A game's menus **in Swift over documents made in the UI layout editor**: a main menu, settings (resolution, quality preset, upscaler, GI quality, per-bus volumes, and input rebinding through the input system, saved and loaded), a pause menu and an inventory with drag and drop and tooltips — every screen by keyboard, gamepad or pointer. `integration.menus_sample` plays it with a scripted gamepad and reads the engine's state; `smoke.menus_frames` holds four frames against goldens. `just run-sample menus --script samples/16-menus/tests/navigate.script` |
| `17-authored-world/` | `package-painted-foliage` | A world **made in the editor, as a game**: sculpted ground, a road, painted layers, 177 plants of four species and grass, evaluated once by `cy_world_cook` and drawn by the editor viewport's own frame. `smoke.packaged_world` paints it with a staged editor, packages it, and holds the game's plants to the editor's bit for bit. `just package world linux`, or `--project <dir> --world <file>` for one of yours. `playable/` is a level with a player and three Swift behaviours, which `smoke.playable_world` packages, plays from a recording and compares with the editor's Play mode |
| `play/` | — | The **desktop play host** 14 and 15 are played under with `--play`: an SDL3 window, the platform's input through the game's action maps (keyboard, raw mouse, pads; rebindable), a fixed-step loop with interpolated presentation, a pause on Esc and on focus loss, the game's HUD and menu through the ABI, and the picture presented to a Vulkan swapchain. A game implements `cy::play::PlayGame` and gets all of it. [README](play/README.md) |

Run one with `just run-sample <name>`; `--headless` runs it under the headless display server, which
is how the smoke test runs it in CI.

```
just run-sample empty                      a window on the desktop, until you close it
just run-sample empty --headless           no window system at all
just run-sample empty --frames 120         stop after 120 frames — what makes it testable
just run-sample empty --trace /tmp/a.cytrace
just run-headless --frames 120             the same thing, spelled as CI runs it
just diagnose-trace <path>                 read the trace it wrote, without linking the engine
```

With no `--trace`, the capture is written to the platform's user data directory — the only place the
engine may write to — and the sample prints the path it chose.

## What a sample looks like

`00-empty` is deliberately the first thing a contributor reads. Four objects and one loop: the
host — `main.cpp` — owns the platform, the display server, the runtime and the loop; the runtime
owns the frame. Nothing owns the other direction, which is what lets a platform that drives frames
itself replace `run_host_loop()` and change nothing else (`design.md` §3).

A run ends in one of three ways, and all three end the same way — `Platform::request_exit()` records
the intent, the loop observes it, `main()` returns: the window is closed, the process is interrupted
(`SIGINT`, `SIGTERM`), or the frame limit is reached.

## Adding one

A directory, a `cy_add_module(NAME cy_sample_<name> LAYER tools TYPE EXECUTABLE ...)`, and one
`add_subdirectory()` line in `samples/CMakeLists.txt`. `just run-sample` finds the binary as
`samples/*/cy_sample_<name>`, so there is no manifest to keep in step. Samples sit at the top of the
layer stack: they consume the whole engine and nothing consumes them.

**Governed by**: `delivery-roadmap` (milestone artefacts), `testing-and-quality` (smoke tests).
