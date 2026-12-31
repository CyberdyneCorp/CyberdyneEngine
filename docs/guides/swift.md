# Swift gameplay in CyberEngine

A tutorial for a gameplay programmer, and for the engine contributor who extends what gameplay can
reach: how a Swift game is put together, built, loaded and hot-reloaded; the behaviour and system
models, with systems scheduled by the engine and the tree callbacks it drives; the game services of
ABI 1.3 to 1.7 (time, input, camera, physics queries, forces and impulses, character
controllers, the interface, animation, navigation, audio, spawning) with the real API; a walk through the
Swift-only RTS sample; and the
bindings underneath,
including how to add an ABI entry end to end without breaking a module that already shipped.

**Governed by**: [`swift-scripting`](../../openspec/specs/swift-scripting/spec.md) (the package,
the generated overlay, behaviours, systems, macros, lifetime, concurrency, hot reload, debugging,
packaging) and [`native-abi`](../../openspec/specs/native-abi/spec.md) (the flat C interface, the
versioned table, module entry, handles, marshalling, errors, reload, the compatibility gate, the
Rust SDK overlay). The game services were added by the open change
[`add-swift-game-api`](../../openspec/changes/add-swift-game-api/design.md), whose design is the
per-entry reference for phases, determinism, ownership and errors; ABI 1.5's scheduled systems, tree
callbacks, node paths, bodies and characters by
[`add-swift-m12-gaps`](../../openspec/changes/add-swift-m12-gaps/design.md); ABI 1.7's animation by
[`add-swift-animation-api`](../../openspec/changes/add-swift-animation-api/design.md); ABI 1.8's
deterministic math and lockstep path by
[`add-deterministic-math`](../../openspec/changes/add-deterministic-math/design.md) (§13). The module READMEs linked below
are the detailed reference; this guide is the route through them.

| Where | What |
|---|---|
| [`bindings/swift/`](../../bindings/swift/README.md) | The `CyberdyneKit` Swift package a game depends on: four targets, the tests, the module builder |
| [`src/abi/`](../../src/abi/README.md) | The C ABI: `cy_abi.h`, the interface table, the module loader, hot reload, the game thunks, `ScriptSystems` |
| [`src/game_backend/`](../../src/game_backend/include/cy/game_backend/) | The adapters behind the game entries: input, camera, physics queries and bodies, characters, navigation, audio, spawn, and the scene bridge; animation in [`src/game_backend/animation/`](../../src/game_backend/animation/include/cy/game_backend/animation_backend.h) |
| [`tools/abi/`](../../tools/abi/README.md) | The ABI description and its compatibility gate |
| [`tools/gen/swift/`](../../tools/gen/swift/README.md), [`tools/gen/rust/`](../../tools/gen/rust/README.md) | The Swift overlay generator and the editor's Rust SDK generator |
| [`samples/13-rts-api`](../../samples/13-rts-api/README.md) | An RTS written only in Swift, through ABI 1.3, 1.5, 1.6 and 1.7, whose HUD is Swift's and whose units animate |
| [`samples/05b-editor-window/project`](../../samples/05b-editor-window/project/) | The editor project whose `game/SpinCube.swift` runs when you press Play |

![The editor's Inspector showing the SpinCube node's ScriptBehaviour component, with its class field
and the degreesPerSecond value authored beside the Swift @Export declaration](../design/images/editor-script-export-inspector.png)

*`SpinCube`'s `@Export var degreesPerSecond` as an authored `ScriptBehaviour` field in the
Inspector ([`samples/05b-editor-window`](../../samples/05b-editor-window/README.md), "Swift cube
during Play").*

## Contents

1. [The layering, and why the boundary is a flat C table](#1-the-layering-and-why-the-boundary-is-a-flat-c-table)
2. [A game project: create, build, load, run](#2-a-game-project-create-build-load-run)
3. [Behaviours](#3-behaviours)
4. [Components, values, entities and systems](#4-components-values-entities-and-systems)
5. [The game services (ABI 1.3)](#5-the-game-services-abi-13)
6. [Worked example: `samples/13-rts-api`](#6-worked-example-samples13-rts-api)
7. [The bindings, and adding an ABI entry](#7-the-bindings-and-adding-an-abi-entry)
8. [Hot reload, determinism, testing, debugging, pitfalls, and what is not built](#8-hot-reload-determinism-testing-debugging-pitfalls-and-what-is-not-built)
9. [Further reading](#9-further-reading)

---

## 1. The layering, and why the boundary is a flat C table

The engine core is C++20 and never links Swift (`integration.swift_no_runtime` checks that no engine
binary links or embeds the Swift runtime). A game is an ordinary Swift package that depends on
`CyberdyneKit` and builds a shared library; the engine opens it as a module and the two talk only
through one C header, `src/abi/include/cy/abi/cy_abi.h`.

```mermaid
flowchart TD
    game["Game Swift<br/>@Behaviour classes, @Component structs,<br/>@GameModule enum"]
    kit["CyberdyneKit<br/>hand-written: Behaviour, @Export, Input, Camera,<br/>Physics, NavAgent, Audio, Spawn, Time, Log"]
    macros["CyberdyneMacros<br/>compiler plugin: @Behaviour, @Component,<br/>@System, @GameModule"]
    core["CyberdyneCore<br/>generated: Status, VarType, Phase, Vec3,<br/>Interface, Engine, World, Entity"]
    cabi["CyberdyneABI<br/>generated copy of cy_abi.h + module map"]
    table["CyInterface<br/>flat, append-only table of C function pointers<br/>src/abi/src/interface.cpp"]
    thunks["Thunks<br/>src/abi/src/*.cpp, src/abi/src/game/*_thunks.cpp"]
    backends["cy::abi::game backends<br/>adapters in src/game_backend/"]
    servers["Engine servers and the ECS<br/>InputServer, CameraServer, PhysicsServer,<br/>navigation, AudioServer, SceneTree, World"]

    game --> kit
    game -.->|"expanded at compile time"| macros
    kit --> core
    core --> cabi
    cabi -->|"cy_get_interface(major, minor)"| table
    table --> thunks
    thunks -->|"1.0 to 1.2: entities, components, behaviours"| servers
    thunks -->|"1.3: game services"| backends
    backends --> servers
```

| Target | Written by | Contents |
|---|---|---|
| `CyberdyneABI` | the generator | `cy_abi.h`, copied verbatim with a "GENERATED COPY" banner, and a module map. Its one C source compiles the header as C on every build. |
| `CyberdyneCore` | the generator | `Generated/ABI.swift`, `Enums.swift`, `Math.swift`, `Interface.swift`, `Handles.swift` |
| `CyberdyneKit` | by hand | the ergonomic layer, one file per concern under `Sources/CyberdyneKit/` |
| `CyberdyneMacros` | by hand | the macro plugin's `@main`; `swift-syntax` pinned `exact: "603.0.2"` in `Package.swift` |
| `CyberdyneMacroExpansions` | by hand | the four macros themselves, a library so the macro tests can link them without the plugin's `main`, which collides with the test runner's on Windows |

A game writes `import CyberdyneKit` and nothing else: `Exports.swift` re-exports the other two
(`@_exported import CyberdyneABI`, `@_exported import CyberdyneCore`).

### Why a flat C table

`cy_abi.h` states four rules at its top. The two that shape everything a gameplay programmer sees:

> 1. C CONSTRUCTS ONLY. `extern "C"` functions, opaque pointer handles, POD structs with explicit
>    layout, fixed-width integers, function pointers. [...] C++ has no stable ABI across compilers,
>    standard library versions or optimisation settings; C does, and that is the whole reason this
>    boundary is C.
>
> 2. APPEND-ONLY WITHIN A MAJOR VERSION. Every struct that a module may have compiled against
>    carries `struct_size` as its first member, and `CyInterface` carries `CyInterfaceHeader` with
>    `table_size`. New entries are appended at the end and the size grows; an existing entry is
>    never reordered, removed, or given a different signature.

The engine exports exactly one symbol, `cy_get_interface`; everything else is a pointer in the
returned table. That is what lets a module built against an older minor keep running on a newer
engine without recompilation: the first entries of today's table are the older table, byte for
byte, and a module reads only the prefix it knows. Failure crosses as a value (`CyResult`), never as
an exception, and every service handle is an integer the engine resolves and generation-checks,
never an engine address.

### Why the overlay is generated

`bindings/swift/README.md` gives the reason: *a declaration that can drift from the thing it
describes will.* A hand-written Swift mirror of a C struct whose member order disagreed would still
compile, and read the wrong bytes. So `CyberdyneCore` is generated by
`tools/gen/swift/overlay_gen.py` from the description `tools/abi/abi_describe.py` computes — the
one parser of `cy_abi.h` in the repository — and the Rust editor SDK is generated from the same
description (section 7). The generated overlay does **not** mirror C structs at all: Swift's C
importer already produces `CyPose`, `CyTime` and the rest from the header, so only the vectors, the
enums, the table wrapper and the handle wrappers are generated.

The version this tree is at, from `cy_abi.h` and `Generated/ABI.swift`:

```c
#define CY_ABI_MAJOR 1u
#define CY_ABI_MINOR 6u
#define CY_ABI_PATCH 0u
```

```swift
public static let interfaceTableSize: UInt32 = 880
```

The table has 122 entries (`just quality-abi` reports 123, counting the header): 43 from 1.0 to
1.2 (diagnostics, values, entities, components, behaviours, component description, hierarchy,
`world_chunks`, the editor service envelope), the 38 game-service entries 1.3 appended after
`service_poll` together with `CyBehaviourVTable.frame_update`, 1.4's two VFX parameter entries,
1.5's eleven (scheduled systems, `node_find`, bodies, characters) with the tree callbacks, 1.6's
fourteen interface entries with `CyBehaviourVTable.ui_event`, and 1.7's fourteen animation entries.

---

## 2. A game project: create, build, load, run

### The toolchain

Install Swift with `swiftly` as [the building guide](building.md#swift-m4--playable) describes, and
put the environment line in `~/.bashrc`, not only `~/.profile`: every Swift invocation in the tree
goes through `bash -lc '. ~/.local/share/swiftly/env.sh; …'`, but a terminal or a tool that does not
will not find `swift`. `just env-doctor` diagnoses the case. Every measurement in
`bindings/swift/README.md` is Linux with Swift 6.3.3. Continuous integration installs the version in
the justfile's `swift_pin_version` (6.0.3, which is also what Xcode 16.2 ships) on every leg that
builds Swift: setup-swift on Linux x86-64, swift.org's signed tarball through `just ci-swift-install`
on Linux arm64, Xcode 16.2 on macOS and compnerd/gha-setup-swift on Windows. On Windows,
`just ci-swift-windows-sdk` then replaces 6.0.3's `ucrt` and `vcruntime` module maps with those
of a pinned swiftlang/swift commit (checked by SHA-256), because 6.0.3's own cannot import the C
runtime from Windows SDK 10.0.26100 (`tools/ci/swift_windows_sdk.py` explains the choice).
`tools/ci/check_workflows.py` fails a workflow that installs another version or none. The pin is
also checked where every Swift build starts: `cy_swift_module.py --probe` compares the toolchain it
finds with the pin, and with `CY_SWIFT_PIN_ENFORCE=1` — which the workflow sets for every job — a
different version is a configure error. On a developer's machine, without that variable, it is a
configure warning.

Without a Swift toolchain the engine still configures and builds: `integration.swift_package`,
`integration.swift_reload`, `samples/04-character` and `samples/13-rts-api` are not built or
registered, and the configure says so.

### The smallest module

Two declarations make a loadable module: a behaviour and a `@GameModule`. From
`samples/13-rts-api/game/Game.swift`:

```swift
import CyberdyneKit

@GameModule
enum RtsGame: GameModule {
    static let behaviours: [any BehaviourClass.Type] = [
        Commander.self
    ]
}
```

`@GameModule` emits `cy_module_entry` and `cy_module_shutdown` into the **game's** module. They
cannot live in `CyberdyneKit`: it is linked as a static archive, and a linker drops an unreferenced
object, so an entry point there would be absent from the game's library and the loader would report
a module that "did not export its declared entry symbol" (`Module.swift`). The generated entry calls
`ModuleBootstrap.entry`, which refuses a table it may not call — a different major, or a
`table_size` smaller than `ABI.interfaceTableSize` — by setting the engine's last error and
returning false, which the loader reports and survives.

`GameModule.initialize(at:)` defaults to registering every type in `behaviours` at `InitLevel.scene`
(the levels are `.core`, `.servers`, `.scene`, `.editor`). Override it to do more, such as
registering components or systems (section 4).

### The module manifest

A host that loads a module by hand reads a `module.toml`. `samples/13-rts-api/module.toml`:

```toml
name = "rts-api"
entry_symbol = "cy_module_entry"
min_abi_major = 1
min_abi_minor = 3
hot_reload = true

[platform.linux]
library = "libCyGame_g0.so"

[platform.windows]
library = "CyGame_g0.dll"

[platform.macos]
library = "libCyGame_g0.dylib"
```

`min_abi_minor = 3` because the game calls 1.3 entries. The parser (`parse_module_manifest` in
`src/abi/include/cy/abi/module.h`) accepts a deliberately small TOML subset and refuses an unknown
key by name, so a typo is an error rather than a setting that silently did not apply.

### Building: one library per generation

A module is built by `bindings/swift/tools/cy_swift_module.py`, never by a bare `swift build`,
because hot reload needs two things SwiftPM will not do for you (the tool's header and
`bindings/swift/README.md`, "Hot reload"):

* **a different file per generation**, because `dlopen` of a path already open returns the image
  already loaded;
* **a different Swift `-module-name` per generation**, because name-based type lookup is
  process-global and first-registration-wins, and two resident images called `CyGame` make the new
  one find the old one's metadata.

The tool writes a small package whose target is `CyGame_g<N>`, copies the sources in, and builds it
with SwiftPM:

```sh
python3 bindings/swift/tools/cy_swift_module.py --probe
python3 bindings/swift/tools/cy_swift_module.py --work build/my-game \
    --generation 0=path/to/game --out build/my-game/out [--configuration debug|release]
```

`samples/13-rts-api/CMakeLists.txt` runs exactly this as a custom command, choosing `release` for the
Profile and Shipping configurations and `debug` otherwise.

The tool always passes `--build-system native` to `swift build` and `swift test`. Swift 6.4 made
Swift Build SwiftPM's default, and on Linux its build planner intermittently dies with signal 11
inside libdispatch (`_dispatch_event_loop_drain`, right after swift-syntax resolves;
swiftlang/swift-build#1786). A Swift command that still dies on a crash signal (SIGSEGV, SIGBUS,
SIGILL, SIGABRT, SIGFPE, SIGTRAP) is run again, at most twice, and the tool prints why on stderr; a
compile error, or a build stopped with SIGINT, SIGTERM or SIGKILL, is never retried.

SwiftPM's scratch directory is stamped with the `swift --version` line of the toolchain that wrote it
(`<work>/.cy-swift-toolchain`), and the tool removes it when a different toolchain builds there next.
An older SwiftPM refuses a newer one's state outright (6.0.3 reads 6.4's `workspace-state.json` as
"unknown 'WorkspaceStateStorage' version '7'"), which is what a restored CI cache or a changed local
toolchain would otherwise hit. The first build after a change of toolchain rebuilds swift-syntax.

### A static shipping build

`cy_swift_module.py --static-archive DIR --work W --out O` builds DIR's behaviours as `O/libCyGame.a`
and writes `O/libCyGame.link`, a response file for the game executable's link line
(`target_link_options(game PRIVATE "@O/libCyGame.link")`). It names `cy_module_entry` and
`cy_module_shutdown` as undefined so the archive's members are linked wherever the file lands, then
the archive, and on Linux `swiftrt.o` — without it the link succeeds and the first registration
crashes, because the image's Swift metadata is never registered — the runtime's directories and
the libraries the objects autolink. The executable brings the module up at startup with
`BehaviourRuntime::load_static(manifest, &cy_module_entry, &cy_module_shutdown)`: no library is
opened and no path is searched, and `reload` is refused. `integration.swift_static` is that build,
over the same fixture the editor loads as a shared library.

### A project from the editor's template

```sh
just content-new-project ~/CyberdyneProjects/MyGame --template swift-gameplay
just run-editor-live --project ~/CyberdyneProjects/MyGame
```

The `swift-gameplay` template (`Template::builtin` in
`editor/crates/cy-editor-services/src/settings.rs`) writes `project.json`, the engine's
`types.cytypes`, an empty `worlds/main.cyworld`, and `gameplay/Gameplay.swift` containing one
comment line. It does not write a behaviour, a `@GameModule` or a `Package.swift`; you write those.
**Read the pitfall in section 8 before you build it**: the editor's build compiles `game/`, not
`gameplay/`.

The reference layout is the editor sample's project, `samples/05b-editor-window/project/`:

```
project.json            {"name": ..., "engine": "CyberEngine", "scripts": "game", "worlds": "worlds"}
Package.swift           SourceKit-LSP only: depends on bindings/swift, path "game"
game/SpinCube.swift     the behaviour and the @GameModule
types.cytypes           the engine's component types
worlds/*.cyworld        the scenes; a node's ScriptBehaviour component names the class to run
```

Its `Package.swift` exists so SourceKit-LSP can resolve `CyberdyneKit` for diagnostics and
completion; the runtime generations are built separately by `cy_swift_module.py`. That a game
package works with the standard tools is checked, not assumed: `integration.swift_sourcekit_lsp`
asks `sourcekit-lsp` (what VS Code's Swift extension runs) for the definition of the `Behaviour` a
game's class inherits and requires CyberdyneKit's `Behaviour.swift`, and on macOS
`integration.swift_xcodebuild` builds the same game package with `xcodebuild` (pass
`-skipMacroValidation`, since CyberdyneKit's macros are a package plugin).

### Running it in the editor

The editor's Swift Workspace (`editor/README.md`, "Current authoring surfaces") lists the project's
Swift files, edits them in buffers, and offers two commands:

| Command | Key | What it does |
|---|---|---|
| `project.build` | `Ctrl+B` | runs `cy_swift_module.py` in the background over `<project>/game`, into `<project>/build/script-module/out/libCyGame_g<N>.so` |
| `project.reload` | | asks the attached runtime to load the newest built generation, keeping live state |

A node runs a behaviour when it has a `ScriptBehaviour` component whose text `class` field names a
registered `@Behaviour`. From `samples/05b-editor-window/project/worlds/spinning-cube.cyworld`:

```
type 3 runtime "ScriptBehaviour"
  field 6 text "class" "The registered Swift behaviour to run during Play."
  field 14 float "degreesPerSecond" "SpinCube rotation speed in degrees per second (0–360)."
...
  component 3
    field 6 "SpinCube"
    field 14 45
```

Build, wait for the build to finish, then press Play. The engine process `just run-editor-live`
starts is `cy_editor_window_runtime`; its `ScriptRuntime`
(`samples/05b-editor-window/runtime/script_runtime.cpp`) loads the newest
`libCyGame_g<N>.so`, creates each scripted node's behaviour, applies the authored field values,
and calls `fixed_update` on every Play tick. Pause holds the simulation; Stop restores the authored
world. A successful build during Play reloads the running session; Stop and Play again also loads
the newest build. A scene that names a script with no built module refuses Play with that reason.

It calls `onUpdate` once per Play tick, after the tick's animation, and it binds ABI 1.9's
`Illumination` and `GIVolume` over the GI the viewport is lit by (the GI guide's "Turn on GI in
your game"): a behaviour's volume, emitter switch or class change is in the viewport's next frames,
and Stop applies the document's GI again.

Play runs the world with `cy::game-backend-play` (`src/game_backend/play/`), and so does a packaged world, so
`Input`, `Camera`, `Physics`, `RigidBody`, `CharacterController`, `SceneTree`, `@Node` and the collision and
tree callbacks work in both. The terrain is solid. The Game view follows a camera a behaviour sets. `just
package world linux --project <dir> --world <file>` ships the result:
[shipping.md](shipping.md#a-world-made-in-the-editor).
[`samples/17-authored-world/playable`](../../samples/17-authored-world/playable/) is a level with a player.

**Click the Game view to play with your keyboard and mouse.** The actions are the packaged world's. `Esc`
gives them back to the editor, and so do Pause, Stop and switching to another window; click again to go on.

**Your project can have input actions of its own.** Without them it has the seven in
[`gameplay_input.h`](../../src/game_backend/play/include/cy/game_backend/gameplay_input.h): `move`, `look`,
`pointer`, `jump`, `sprint`, `interact` and `fire`. To change them:

1. Open the **Input Actions** panel and press **Use this project's own actions**. That writes
   `game/input/actions.cyinput`, starting from the seven.
2. Name an action, choose a button, one axis or two axes, and press **Add action**.
3. Press **Bind a key** and then the key. Choose mouse and gamepad controls from the list beside it. To change
   a key, click it and press another.
4. Read it in a behaviour, and press Play. A running game keeps the actions it started with.

```swift
if try Input.action("dash").pressCount > 0 { dash() }   // Button
let throttle = try Input.action("throttle").scalar      // One axis
let aim = try Input.action("aim").axis2                 // Two axes
```

![The Input Actions panel, waiting for a key](../design/images/editor-input-actions.png)

A renamed action keeps its bindings, but a behaviour asks by name: change it there too. The panel warns when
two actions share a control. `Esc` and the gamepad's Start pause the game, so the panel binds nothing to them. A
game that has something open which `Esc` should close binds it, in the file, in a second context that it pushes
with `Input.push(_:)` for as long as that is open: then `Esc` is the game's and does not pause a packaged one. In the
editor `Esc` always gives the mouse back, so offer another way too, such as the right button. A
line the engine cannot read stops Play and packaging, by its number. The package carries the actions.

What this host does **not** do yet is as important:

* `@System`s do not run.
* `Spawn.prefab(_:)` finds nothing, because a project has no prefab assets. Copy a node of the world instead, with
  `Spawn.copy(of:)` ([below](#spawning-prefabs)).

A behaviour that only reads and writes components, as `SpinCube` does, works in the editor today. A
game that uses the services runs under a host that binds them, which is what the RTS sample's C++
host is (section 6).

### Running it headless

The samples run without a window:

```sh
just run-sample rts-api                    # 420 frames of scripted play, headless, then the report
just run-sample rts-api --no-behaviours    # the negative control: the same host with no game
just run-sample character                  # samples/04-character, 900 fixed ticks
```

Each sample host is a small C++ program (`samples/13-rts-api/host/rts_host.cpp`) that brings up
servers, binds the adapters on a `cy::abi::Host`, parses the manifest, and drives a
`cy::abi::BehaviourRuntime`:

```cpp
const auto loaded = runtime_.load(manifest_, options_.module_library);
...
const auto created = runtime_.create("Commander", cy::abi::to_abi(player_));
```

and then, per frame, `runtime_.fixed_update(kStep)` inside the fixed tick and
`runtime_.frame_update(kStep)` after it. There is no generic headless player for an arbitrary
project yet; a game that needs one today writes a host like this one.

---

## 3. Behaviours

A behaviour is a class attached to an entity, with a lifecycle. `SpinCube`, from
`samples/05b-editor-window/project/game/SpinCube.swift`:

```swift
@Behaviour(name: "SpinCube", schema: 1)
final class SpinCube: Behaviour {
    @Export(range: 0...360) var degreesPerSecond: Float = 45

    private var angle: Float = 0
    private var transform = ComponentType.invalid

    override func onCreate() throws {
        guard let world else { throw SpinError.missingWorld }
        transform = world.find(component: "cy::scene::LocalTransform")
        guard transform.isValid else { throw SpinError.missingTransform }
    }

    override func onFixedUpdate(_ delta: Double) throws {
        guard let world else { throw SpinError.missingWorld }
        angle += degreesPerSecond * Float(delta) * .pi / 180
        let half = angle * 0.5
        // The reflected LocalTransform fields begin with rotation x, y, z, w.
        try world.setFloat(sin(half), entity, transform, field: 2)
        try world.setFloat(cos(half), entity, transform, field: 3)
    }
}
```

`@Behaviour(name:schema:)` registers the class: `name` defaults to the class's own name and is how an
instance finds its type again after a reload; `schema` (default 1) is bumped whenever the serialized
shape changes (section 8). `Behaviour` holds `entity` (a handle, never an owning reference),
`world` (re-read from `Runtime.world` on every access, so it is nil before a world is bound) and
`isEnabled`.

### The lifecycle, and which callbacks the engine drives

| Callback | Driven today by | Phase |
|---|---|---|
| `onCreate()` | the vtable's `create`, when the host creates the instance | none (`N`) |
| `onFixedUpdate(_ delta: Double)` | `fixed_update`, from `BehaviourRuntime::fixed_update` | fixed (`F`) |
| `onUpdate(_ delta: Double)` | `frame_update` (ABI 1.3), from `BehaviourRuntime::frame_update` | frame (`U`) |
| `onDestroy()` | `destroy` | none |
| `onAfterReload(restored:)`, `onMigrate(_:_:)` | `deserialize`, during a reload | none |
| `onEnterTree`, `onReady`, `onEnable`, `onDisable`, `onExitTree` | the vtable's `enter_tree` … `exit_tree` (ABI 1.5), from the scene tree's `pump()` through `ScriptSceneBridge` — for a behaviour attached to a **node** | the pump's (`N` in a frame loop) |

Only what a class writes is registered. The `@Behaviour` macro reads the class body and emits
`behaviourCallbacks`, a `CallbackSet`; `BehaviourBridge.swift` then sets `vtable.frame_update` only
for a class that declared `onUpdate`, and each tree entry only for a class that declared that
callback, so a behaviour without one is never called for it — `swift-scripting`'s "Unimplemented
callback costs nothing" decided at registration.

**The tree callbacks need a node.** A host makes every Swift behaviour type a scene behaviour of the
same name (`ScriptSceneBridge::sync_types()`, after loading and after each reload) and attaches one to
a node with `ScriptSceneBridge::attach(node, "Commander")`, or by naming it as a prefab node's
`behaviour` — `onCreate` runs at once. The scene tree's pump then delivers `onEnterTree` parent first
and once per attachment, `onReady` child first, `onExitTree` child first, and `onEnable`/`onDisable`
when the node's effective enablement changes (published by propagation); destroying the node runs
`onExitTree` then `onDestroy`. A behaviour created on a bare entity with `BehaviourRuntime::create`
has no tree and gets none of the five. `samples/13-rts-api` attaches its `Commander` and `Scout` to
`/Level/Commander` and `/Level/Scout`. (It is decided at
compile time because Swift on Linux has no portable way to ask whether a subclass overrode a method,
and the runtime lookups that exist were measured returning a retired generation's metadata.)

Every callback `throws`. A thrown error is caught in the bridge, logged as
`"<Name>.<callback> failed: …. The instance is disabled; the engine keeps running."`, and
`isEnabled` becomes false. A behaviour that never fails may override with a non-throwing method. A
Swift **trap** (a force-unwrap of nil, an out-of-range index, an overflow) has no catch on any
platform and takes the process down; write `guard … else { throw … }` as `SpinCube` does.

`onUpdate` and `onFixedUpdate` are the two halves of every game in section 5: read devices and the
camera in `onUpdate`, change the simulation in `onFixedUpdate`. Where in the tick `onFixedUpdate`
falls relative to the physics step is the host's choice: the editor's hosted runtime calls it after
physics; `samples/13-rts-api`'s host calls `runtime_.fixed_update` before its physics step, so its
queries see the previous tick's step. Instances are dispatched in the runtime's slot order.

### `@Export`, and the Inspector

`@Export` is a property wrapper (`Export.swift`), not a macro: it holds the value and its
constraint; the `@Behaviour` macro supplies the names, by emitting `exportedNames` and an
`exportedStorage(named:)` switch. The type must conform to `Exportable`, a closed set: `Bool`,
`Int64`, `Int32`, `Int`, `Float`, `Double`, `String`, `Vec2`, `Vec3`, `Vec4`, `Quat`, `Entity` and
`Fixed`. `@Export(range: 0...20)` records a `.range` constraint, held as `ClosedRange<Double>`. An
exported `let` is a compile error: an exported property is written by the Inspector and by a reload.
So is an exported type outside that set (`@Export var target: Turret?`, `@Export var path: [Vec3]`):
`@Behaviour` diagnoses it at the property, names the exportable types, and leaves it out of
`exportedNames`. The check reads the written type annotation; a property with none is left to the
type checker, which refuses it against `Exportable`.

An exported property is what a reload carries (section 8). The engine is told about each one when
the class registers (ABI 1.22): its name, the kind it crosses the ABI as (`f32`, `f64`, `bool`,
`string`, a vector, and `i64` for every integer) and its `range:`. The registrar reads the kinds and
ranges off one prototype instance built on the null entity, so a behaviour's `init` must not reach
the engine — it never could, since that entity is attached to nothing.

The editor lists them: `script.behaviour.exports` answers with each export's name, kind and range,
read from the project's built module even when Play is not running. An override is authored on one
entity with `script.set-export` (entity, export, the kind and range the listing reported, value),
which refuses a value outside the range and stores the override as a field of that entity's
`ScriptBehaviour`, beside `class`; `script.clear-export` takes it away again. The other entities
running the same behaviour keep its defaults. Because the override is a field of the world, it
saves with the scene and loads back with it. On Play, `script_runtime.cpp` applies each field
through `BehaviourRuntime::set_export`: converted to the declared kind, checked against the range,
then written to that instance — an out-of-range or misspelled override is refused by name and Play
does not start, rather than the instance running with half its overrides.

`@Node("path")` declares a node reference, resolved by the engine at `onReady` (ABI 1.5): before
the bridge calls `onReady` it resolves every `@Node` the class declares through `node_find`, relative
to the behaviour's own node (`Camera`, `./Rig/Arm`, `../Barracks`) or absolute from the root
(`/Level/Player`). A path that does not resolve leaves the property nil and logs a warning naming
the behaviour and the path; it never traps. The property's type is what the node is read as:
`Entity`, or any `NodeResolvable`. A class with an `@Node` registers `ready` even if it does not
override `onReady`. `SceneTree.find(_:from:)` is the same lookup, callable in any phase.

```swift
@Behaviour(name: "Commander", schema: 1)
final class Commander: Behaviour {
    @Node("../Barracks") var barracks: Entity?

    override func onReady() throws {
        guard let barracks else { return Log.warning("this level has no barracks") }
        // …
    }
}
```

---

## 4. Components, values, entities and systems

### Entities and handles

`Entity` is a value wrapping a 64-bit `CyEntity`; `Entity.null` and `isNull` are generated in
`Handles.swift`. Holding one keeps nothing alive. `World` (generated in `Handles.swift`, extended in `Components.swift`) has:

```swift
let e = try world.makeEntity()
world.isAlive(e)                       // the question swift-scripting requires a stale handle to answer
try world.destroy(e)
```

`destroy` removes one entity. To remove a spawned prefab and its subtree, use `Spawn.destroy` or
the static `World.destroy(_:)` (section 5).

### Components

A Swift component is a struct with `@Component`. From `samples/13-rts-api/game/Contract.swift`:

```swift
@Component
struct RtsReport {
    /// The unit that is selected now, or null.
    var selected: Entity = .null
    /// Move orders handed to navigation.
    var orders: Float = 0
    ...
}
```

The macro emits `componentName`, the `componentFields` table (name, `VarType`, offset, size) and
`init()`. It refuses a class, a stored property without an explicit type annotation, and any field
type outside `Bool`, `Int64`, `Float`, `Double`, `Vec2`, `Vec3`, `Vec4`, `Quat` and `Entity`: the ECS
moves a component's bytes when an entity changes archetype, and a moved class reference is a leak or
a double free. (That is why `RtsReport` counts in `Float`.)

Register it with `Components.register(_:in:)` and add it:

```swift
report = try Components.register(RtsReport.self, in: world)
if !world.has(report, on: entity) {
    try world.add(report, to: entity)
}
```

Registration is idempotent by name, so a reloaded module gets the same id back. An engine
component is found by its registered name — `world.find(component: "cy::scene::LocalTransform")` —
and since ABI 1.1 every existing entry works on it.

### Reading and writing fields: two paths

| Path | Swift | ABI entries | Use it for |
|---|---|---|---|
| Typed | `world.float(_:_:field:)`, `setFloat`, `vec3`, `setVec3` | `component_get_f32`, `component_set_f32`, `component_get_vec3`, `component_set_vec3` | a field touched every tick |
| Reflective | `world.value(_:_:field:)`, `setValue(_:_:_:field:)` over `Value` | `component_get_var`, `component_set_var` | tools, inspectors, anything generic |

A field is addressed by index, the order of `componentFields`. Resolve the index by name once, as
`Contract.swift`'s `Component.field(_:)` extension does in the sample, rather than hard-coding it —
`SpinCube`'s literal `field: 2` is the reflected layout of `LocalTransform` and is correct only for
as long as that layout is.

`Value` (`Values.swift`) is the Swift face of `CyVar`: `.none`, `.bool`, `.i64`, `.f32`, `.f64`,
`.vec2`, `.vec3`, `.vec4`, `.quat`, `.string`, `.bytes`, `.entity`. Strings and bytes are made
through `var_make_string` / `var_make_bytes` and released after the call, so no engine allocation
outlives it.

### Where a node is

A node has two places, and they are the same only for one with no parent:

| Place | Read | Write | Use it for |
|---|---|---|---|
| Under its parent | the fields of `cy::scene::LocalTransform` | the same fields | moving and turning the node |
| In the world | `try SceneTree.pose(of: entity)` | — | a character's `start`, an agent's goal, a ray, a sound, how far away something is |

The place in the world is the engine's `cy::scene::WorldTransform`, worked out once a tick after the
behaviours have run. So it is right from `onReady` on, and a `LocalTransform` written in this tick
shows in it in the next one. Pass the position alone to a character — `Pose(position:)` — because the
rotation given to `start` turns the capsule itself.

### Systems: scheduled by the engine

A system is a function whose query **is** its access declaration:

```swift
@System(stage: .simulation)
func trainUnits(_ query: Query<Write<Veterancy>>, _ chunks: ChunkSource) {
    chunks.forEachChunk(matching: type(of: query).access) { chunk in
        guard let veterancy = chunk.array(Veterancy.self) else { return }
        for index in 0..<chunk.count { veterancy[index].ticks += 1 }
    }
}

@GameModule
enum RtsGame: GameModule {
    static let components: [any Component.Type] = [Veterancy.self]
    static let behaviours: [any BehaviourClass.Type] = [Commander.self]
    static let systems: [any SystemRegistration.Type] = [__CySystem_trainUnits.self]
}
```

`@System` expands to a `__CySystem_<name>` enum conforming to `SystemRegistration`, with a
`descriptor` and a `register()`. The macro refuses a query that reads and writes the same
component, a first parameter that is not a `Query<...>`, and any parameter other than the query and
a `ChunkSource` — so `Res<...>` is diagnosed rather than accepted.

**The engine schedules it (ABI 1.5).** `GameModule`'s default `initialize(at: .scene)` registers
`components`, then `behaviours`, then `systems`. Registering a system in a bound module calls
`register_system`: each term of the query becomes a `CySystemAccess` (the component resolved by name
in the world, which is why components come first; an unregistered component or a `Res<...>` term
throws before the engine is asked), the stage is the attribute's. The host installs registered
systems into its `ecs::Schedule` with `cy::abi::ScriptSystems::install(schedule)`, where they sit
beside native systems and are **ordered by the same conflict rules** — a Swift `Write<Velocity>`
and a native read of `Velocity` in one stage are ordered; two readers are not. The host runs each
stage with `ScriptSystems::run(schedule, stage, jobs)`, which sets the phase for the stage (`F` for
`.preSimulation` … `.postSimulation`, `U` for `.frame` … `.ui`, `N` for `.render`).

When the stage runs, the body gets an `EngineChunkSource`: one `world_chunks` call per component the
query reads or writes, joined by archetype, so a `ChunkView` carries every column of one chunk and
the inner loop indexes `ChunkView.array(_:)` — a borrowed `UnsafeMutableBufferPointer<T>` — with no
`CyVar` and no per-entity call. Archetypes holding a `Without<...>` component are skipped. While a
body runs the world is iterating, so a structural call (create, destroy, add or remove a component)
throws `.unavailable`; every view is invalidated when the body returns, and a view used after
that, or after a structural change moved chunk storage (the world's `world_epoch` differs from the
one the view was made at, the counter `borrow_valid` compares), answers nil from `array(_:)` and
logs an error naming the system (`EscapeGuard`). It never hands out the stale pointer. A body may run on a job worker beside non-conflicting systems: it must not touch behaviour
state.

A hot reload keeps every scheduled system where it is and runs the new image's code. A reload that
changes a system's stage or access is refused — the schedule cannot re-order a system under a
running game — and the previous generation keeps running. `Systems.run(stage:over:)` and
`Systems.conflictingPairs(in:)` remain for the package's own tests.

### Which to use

`swift-scripting` states the guidance: behaviours suit hand-authored gameplay objects, systems suit
bulk data, and both may be used in one project. In this tree today:

* **Behaviours** for anything with identity and a lifecycle: a commander, a spawner, a camera
  controller, a door. Attach them to nodes to get the tree callbacks and `@Node`.
* **Typed accessors** are the hot path within a behaviour: one type check and the field's bytes.
* **Systems** for the same thing done to every unit: veterancy, upkeep, cooldowns. One call per
  chunk rather than one per unit, ordered against native systems by their declarations.

---

## 5. The game services (ABI 1.3)

Up to 1.2 a Swift game reached input, physics, cameras and audio only through components a C++ host
carried across for it; `samples/04-character/game/Contract.swift` is that style, eight components
and a host that reads or writes every one each tick. ABI 1.3 appended the verbs themselves.
`CyberdyneKit` wraps them with one facade per service, over the shared `Pose`, `Ray` and tuple
conversions in `GameTypes.swift`.

### The rules every entry follows

`cy_abi.h` states them once, above `CyPhase`. Each entry lists the phases it answers in:

| Letter | `Phase` | When |
|---|---|---|
| `N` | `.none` | module initialisation, `onCreate`, a frame boundary, a tool |
| `F` | `.fixedUpdate` | `onFixedUpdate` |
| `U` | `.frameUpdate` | `onUpdate` |

A call in any other phase is `CY_RESULT_PERMISSION_DENIED` **in every build**, which the facades
throw as `CyberdyneError.status(.permissionDenied, message:)` naming the entry. With no engine bound
(a unit test, a module that failed its version check) they throw `.unavailable`; so do the entries
whose backend the host did not bind. Other codes (`design.md`, D6): `.notFound` for an unknown name
or a stale handle, `.outOfRange` for a bad input user, `.alreadyExists` for pushing a context twice,
`.bufferTooSmall` handled inside the facades. "Nothing hit" and "no path" are not errors.

Anything callable in `F` answers from simulation state with a stated total order on every list, so a
replay gets the same answer. Device state (the pointer, the modifier keys) and presentation reads
(the camera) are not callable in `F`. Presentation *writes* (camera target and pose, audio) are
callable in `F` and do nothing while a tick is being resimulated. Service handles are integers that
survive a module reload, and do not survive the world or level that issued them.

| Service | Swift | `N` | `F` | `U` |
|---|---|:-:|:-:|:-:|
| Time | `Time.now`, `Time.phase` | yes | yes | yes |
| Input actions | `Input.find(action:)`, `Input.action(_:user:)`, `InputAction.state(user:)` | yes | yes | yes |
| Input contexts | `Input.context(_:)`, `Input.push(_:priority:user:)`, `Input.pop(_:user:)` | yes | yes | yes |
| Pointer, modifiers | `Input.pointer(user:)`, `Input.modifiers(user:)` | yes | | yes |
| Camera reads | `Camera.active()`, `view()`, `ray(through:)`, `ray(under:)`, `project(_:)` | yes | | yes |
| Camera writes | `setTarget(_:)`, `overridePose(_:)`, `clearPoseOverride()` | yes | yes | yes |
| Physics queries | `Physics.raycast`, `raycastAll`, `shapeCast`, `overlap` | yes | yes | yes |
| Immediate path | `Navigation.findPath(from:to:options:)` | yes | yes | yes |
| Queued path | `Navigation.requestPath`, `PathQuery.poll()`, `cancel()` | | yes | |
| Agent setup | `NavAgent.configure(_:)` | yes | yes | |
| Agent orders | `NavAgent.move(to:)`, `stop()` | | yes | |
| Agent state | `NavAgent.state` | yes | yes | yes |
| Audio | `Audio.cue`, `Audio.bus`, `Audio.play`, `Voice.stop`, `AudioBus.setVolume` | yes | yes | yes |
| Prefab resolve | `Spawn.prefab(_:)` (loads only in `N`), `Spawn.copy(of:)` | yes | yes | yes |
| Spawn, destroy | `Prefab.instantiate`, `Spawn.destroy`, `World.spawn`, `World.destroy` | yes | yes | |

The per-entry notes (what each adapter does, what each test proves) are in
[`src/abi/README.md`](../../src/abi/README.md#what-abi-13-adds-and-why).

### Time

```swift
let tick = try Time.now.tick                   // any phase
if try Time.phase == .fixedUpdate { … }
```

`GameTime` carries `phase`, `tick` (in `F` the tick being simulated, otherwise the last committed
one), `fixedDelta`, `frameDelta`, `interpolation`, `isResimulating`, `isPaused` and `isClosing` (the last frame of a window that is
being closed: write what is to be kept). In a fixed step
the engine writes `frameDelta` and `interpolation` as zero, so a fixed step cannot come to depend on
the frame rate by accident. Use `fixedDelta` there.

### Input

Actions are what the input server resolved for the tick, never a live device, so they are readable
in `F` and replay identically:

```swift
if try Input.action("unit.spawn").justPressed { … }
let pan = try Input.action("camera.pan").axis2         // a two-axis action
```

`ActionState` has `pressed`, `justPressed`, `justReleased`, `triggered`, `synthetic`, `value`
(`Vec3`), `scalar`, `axis2`, `pressCount` and `releaseCount` — a press and a release inside one tick
read 1 and 1. `Input.action(_:)` looks the name up on every call; a behaviour that reads an action
every tick resolves it once with `Input.find(action:)` and keeps the `InputAction`, which survives a
reload.

The pointer and modifiers are device state, refused in a fixed step (`N` and `U` only):

```swift
let pointer = try Input.pointer()
if pointer.pressed.contains(.left) && pointer.isInWindow && !pointer.isOverUI { … }
if try Input.modifiers().contains(.shift) { … }
```

`Pointer` has `buttons` (held), `pressed` and `released` (since the previous frame update),
`position` (window pixels, origin top-left, +y down), `delta`, `wheel`, and `isPresent`,
`isInWindow`, `isOverUI`. `PointerButtons` are `.left`, `.right`, `.middle`, `.extra1`, `.extra2`;
`Modifiers` are `.shift`, `.ctrl`, `.alt`, `.super` — and the engine has no Super key, so `.super`
is never set.

In a world made in the editor all of this works in Play and in the package. `position` is then measured in the
picture the camera draws, not in the window round it, so `Camera.ray(under:)` and `Camera.project` agree with it.

**A game played with the pointer frees the cursor.** Play and the package take the mouse for looking round,
unless a context that is pushed asks for a free cursor. In `game/input/actions.cyinput`:

```
context command priority 0 cursor free
```

`cursor held` is the other, and what a context that says nothing means. One that asks for a free cursor is
enough: a menu pushed over a game that holds the mouse has a pointer until it is popped.

Mapping contexts are resolved by registered name: `let context = try Input.context(name)`, then
`try Input.push(context, priority: 10)` and `try Input.pop(context)`. A push takes effect at the next tick, never mid-tick.

### Camera

```swift
guard let camera = try Camera.active() else { return }   // nil when there is no primary view
let ray = try camera.ray(under: pointer)                  // near plane to far plane
let marks = try camera.project(selection.map(\.position)) // [ScreenPoint], one engine call
try camera.setTarget(CameraTarget(focus: .position(base), yaw: 0.8, pitch: -0.9, distance: 40))
```

Reads are refused in a fixed step (`N` and `U` only). `CameraView` gives the pose, `isOrthographic`,
`verticalFieldOfView`, `orthographicHeight`, `nearPlane`, `farPlane` and `viewport` (x, y, width, height in pixels).
`ScreenPoint` has `position`, `depth`, `isOnScreen` and `isBehind`. `CameraTarget.Focus` is
`.position(Vec3)` or `.entity(CyEntity)` (followed as it moves), with `blendSeconds` zero for a cut.
`overridePose(_:)` pins an explicit pose until `clearPoseOverride()`.

Setting a target moves the focus of whatever rig the host built. Yaw, pitch and distance are
recorded for the host's rig to read (`CameraAdapter::framing()`): the camera server has orbit
intents and no absolute orbit, so a target's angles do not move the camera on their own.

### Physics queries

```swift
extension Physics.Filter { static let units = Physics.Filter(mask: 1 << 3) }

if let hit = try Physics.raycast(ray, filter: .units) { select(hit.entity) }
let inBlast = try Physics.overlap(.sphere(radius: 6), at: Pose(position: impact))
```

`raycast` returns the nearest `Hit?`; `raycastAll` every hit, nearest first, equal distances in
entity order; `shapeCast(_:from:direction:maxDistance:filter:)` sweeps a `.sphere`, `.capsule` or
`.box`; `overlap` returns entities in entity order, each once. `Hit` carries `entity`, `point`,
`normal`, `distance`, `fraction`, `isTrigger`, `startedPenetrating`. `Filter` has `layer`, `mask`,
`options` (`.includeTriggers`, `.hitBackFaces`, `.skipStatic`, `.skipKinematic`, `.skipDynamic`) and
`ignoring`; `.all` hits everything solid, and `filter.ignoring(entity)` skips the caller's own body.
Queries throw `.unavailable` while the physics step runs. The first use of a new `Shape` creates
it, so do that on the game thread. The C++ side and the ordering rules are in
[the physics guide](physics.md#5-queries).

### Forces, impulses and velocities (ABI 1.5)

```swift
let crate = RigidBody(crateEntity)
try crate.applyImpulse(Vec3(x: 0, y: 0, z: 100))            // now; `at:` a point, or the centre
try crate.applyForce(Vec3(x: 40, y: 0, z: 0))                // accumulated for the next step
try crate.applyTorque(Vec3(x: 0, y: 5, z: 0))
try crate.setVelocity(linear: Vec3(x: 0, y: 0, z: 0))        // the angular half is kept
let speed = try crate.velocity.linear
```

`RigidBody(entity)` addresses the body the entity owns, through the host's entity-to-body map. The
writes are simulation: `onFixedUpdate` or initialisation, refused in `onUpdate`; `velocity` is
readable everywhere. An entity with no body throws `.notFound`; a static body, or a kinematic one
under a force or an impulse, throws `.invalidArgument` — the server would ignore the push. Every
call throws `.unavailable` during the physics step. Within a fixed step writes apply in call order.

### Character controllers (ABI 1.5)

```swift
hero = Entity(bits: world.createEntity())
try CharacterController.create(on: hero, .init(radius: 0.4, layer: 2, start: Pose(position: p)))
// A character for a node that is already in the scene stands where the node stands:
let start = Pose(position: try SceneTree.pose(of: entity).position)
try CharacterController.create(on: entity, .init(radius: 0.4, start: start))

override func onFixedUpdate(_ delta: Double) throws {
    let character = CharacterController(hero)
    try character.move(velocity: Vec3(x: 2, y: 0, z: 0), jump: wantsJump ? 4 : nil)
    if try character.state.isGrounded { … }
}
```

The engine's `cy::physics::CharacterController`: a capsule moved by collide-and-slide with slopes,
stairs, a ceiling, pushing and moving platforms, identical over every physics backend. A nil field of
the `Description` is the engine's default (0.3 m by 1.8 m, 45° slopes, 0.35 m steps). `move` is one
fixed step — fixed update only, using the engine's fixed delta, so stair behaviour cannot depend on
the frame rate — and the `state` (`ground`, `groundEntity`, `position`, `velocity`, `groundNormal`,
`platformVelocity`, `touchingCeiling`, `touchingWall`, `steppedUp`) reads back at once. The
character's kinematic body carries the entity, so `Physics.raycast` names it, and ignore lists can
skip it. `create` and `destroy` are `onFixedUpdate` or initialisation.

`start` is a place in the **world**, and so is `state.position`. The translation of a node's
`LocalTransform` is its place under its parent, and starts a character in the wrong place when the node
is below another; see [where a node is](#where-a-node-is).

### Animation (ABI 1.7)

```swift
// onCreate or onFixedUpdate: the rig is one the host loaded and registered by name.
let worker = try Animator.attach(to: unit, rig: "worker", rootMotion: .ignore)

override func onFixedUpdate(_ delta: Double) throws {
    try worker.play(moving ? "walk" : "idle", crossfade: 0.2)   // any state, whatever the program
    try worker.set("speed", to: 1.4)                             // a float parameter
    try worker.set("armed", to: true)                            // a condition
    try worker.fire("wave")                                      // read by exactly the next tick
    if try worker.state.isPlaying("walk") { … }
}

override func onUpdate(_ delta: Double) throws {
    for event in try Animation.events(for: unit) where event.name == "footstep" { … }
}
```

The animator is the engine's `cy::animation::AnimationSystem` instance on the entity
([the animation guide](animation.md#from-swift-the-abi-16-animation-api)): the rig's skeleton, clips
and compiled state machine, advanced in the fixed step and evaluated once a frame by the engine. A
game only asks.

| Call | Phases | What it does |
|---|---|---|
| `Animator.attach(to:rig:tier:emitsEvents:rootMotion:playRate:)` | N F | gives the entity an animator over a rig the host registered (`AnimationAdapter::add_rig`); it can be played in the same callback |
| `play(_:crossfade:)`, `stop(blend:)` | N F | crossfade to any state of the program, or back to its entry state; zero is a cut; a requested blend runs to completion |
| `set(_:to: Float)`, `set(_:to: Bool)`, `fire(_:)` | N F | raise a program parameter; a fired trigger reads 1 for exactly one tick |
| `float(_:)`, `state`, `rootMotion` | N F U | read a parameter, the state machine (`state`, `target`, `blendWeight`, `requested`), the last tick's root motion and the running total |
| `takeRootMotion()` | F | what an `.accumulate` animator has accumulated since the last take |
| `setRootMotion(_:)` | N F | `.ignore`, `.transform` (composed onto the node), `.accumulate`, `.extract`, or `.character`: fed to the entity's character controller every tick |
| `Animation.events()`, `Animation.events(for:)` | N U | the events of the ticks since the previous frame, each delivered in exactly one frame |
| `jointPose(_:)` | N U | a joint's world placement from the evaluated pose |
| `Animator.locomotion(velocity:facing:)`, `setLocomotion(speed:direction:)` | (pure), N F | a locomotion blend space's two axes from a velocity — speed over the ground, direction in degrees from forward, positive to the right — and both set at once from a behaviour (ABI 1.14) |
| `aim(_:at:)` | N F | point the program's `pose.aim` at a world position; the engine takes it into the character's space |
| `footPlacement(_:)` | N U | what the program's foot placement stood on: the hips' drop, and per foot the ground, its normal, the offset and whether the leg reached |

Names cross the boundary as `AnimationName`: `CY_NAME_HASH`, the 64-bit FNV-1a hash of the text,
because no engine pointer escapes a game entry. It compares against a string literal directly
(`event.name == "footstep"`, `state.state == "idle"`).

### Navigation

```swift
let agent = NavAgent(unit)
try agent.configure(.init(radius: 0.5, height: 1.8, maxSpeed: 6))   // at spawn, N or F
try agent.move(to: rallyPoint)                                     // F only
if try agent.state.justArrived { idle(unit) }                      // exactly one tick
```

`configure` makes the entity a crowd agent (the first call adds a `NavAgent` component and is
structural). `move(to:)` and `stop()` are recorded and applied in the tick's navigation update in
entity order, so the order scripts issue them in cannot matter. `NavAgent.State` has `status`
(`NavPathStatus`: `.idle`, `.computing`, `.following`, `.arrived`, `.failed`), `position`,
`velocity`, `target`, `remainingDistance`, and `justArrived` / `justFailed`, which are true in exactly
one fixed step. "Has it arrived" is an event, not a distance.

In a world made in the editor the mesh is the one baked there
([navigation](navigation.md#what-is-baked-and-what-walks-on-it)), and world 0, the default, is its first
navigation world. The agent moves what its entity is: a character through its controller, a body by its
horizontal velocity, anything else by its transform at the height it stood above the mesh. For that last
kind `state.position` is on the mesh, at its feet. An agent that
is not on its way moves nothing, so a character's behaviour goes on calling `move(velocity:)` with zero
while it stands, or it does not fall. [`Guard.swift`](../../samples/17-authored-world/playable/game/Guard.swift)
does both. It cuts a corner by up to its
`arrivalDistance`, so keep that below its radius beside walls it is not stopped by.

**A group is one order.** To send many agents to one place, send them together (ABI 1.23):

```swift
try NavAgent.move(selected.map { NavAgent($0) }, to: point, spacing: 1.3)   // F only
```

They follow one flow field and search for no path, two hundred as cheaply as two, and each is given a place of
its own round the point, `spacing` metres from the next. Each arrives by itself, so read `state` for each. An
order that names something that is not an agent is refused, and then nobody moves.

**A crowd that stands** is on no mesh and in no field, so nobody plans a way round it. Whoever is stopped by one
waits a second and passes through, unless somebody stands where it was sent. For one that must not wait, a worker
with a load, set `priority: NavAgent.Parameters.unyielding`: it steers round nobody, and the others round it.

**Sides.** Agents armed for combat (below) have a side. Those of different sides never pass through each other,
however long they wait and whatever their priority; those of one side do as above.

Two ways to get a path without an agent. `Navigation.findPath(from:to:options:)` answers now, in
any phase, at the cost of the whole search in the calling tick; `Path` has `points`, `found`,
`isPartial`, `budgetExceeded`, `cost`, `length`. `Navigation.requestPath(from:to:options:)` queues
it (fixed step only) and `PathQuery.poll()` answers `.pending` until it lands, then
`.ready(Path)`; `.cancelled` after `cancel()`. It lands in the next step, or a few later when many were
asked for before it: the same step on every run, however busy the machine is. An agent waits its turn in
the same way, standing still ([navigation](navigation.md)). Poll until it is ready; do not count steps.

### Combat (ABI 1.25 and 1.26)

```swift
try Combatant(entity).arm(.init(
    side: 0, health: 60, armour: 2, damage: 10, cooldown: 1, range: 0.8, sight: 10))
try Combatant.order(chosen.map(Combatant.init), .attackMove(to: point))     // F only
let state = try Combatant(entity).state                                     // any phase
try Combatant.showHealth(ofSide: 0, colour: 0x3C96FF)                       // bars over the hurt
```

`projectile:` in the arms makes what one shoots fly, and `setHealth` mends. `FogOfWar.show(team:)` has the picture be
what a team sees. The engine finds targets, chases, strikes and counts health; the game gives the numbers and the
orders, and removes who has fallen. [RTS combat](rts-combat.md#11-combat-in-a-game-made-in-the-editor) has the rules.

### Starting over, and ending (ABI 1.27)

```swift
if try Input.action("again").justPressed { try Play.restart() }   // any phase
try Play.quit()                                                   // throws .unavailable in the editor
```

`Play.restart()` has the host stop the world and start it as it was authored. The step and the frame it is asked in go
on to their end, and the next step is the new world's first: every behaviour is made again, `Time.now` begins at zero,
and the same input gives the same match. **Statics are yours**: the module stays loaded, so empty them in `onDestroy`,
where no engine service answers any more. What is to outlast the world, such as the difficulty a player chose, may be
kept in one on purpose. `Play.quit()` closes a packaged game; the editor's Play is ended with Stop.

### Saving a world that is played, and going on from it (ABI 1.28)

```swift
let state = try Play.state()                 // onUpdate: the engine's part, as bytes
try UserData.write("slot-1", bytes: state + mine)
try Play.goOn(from: state)                   // in the first fixed step of the same world
```

`Play.state()` has the nodes, what was spawned, exports, navigation, combat and the fog. **Members of your behaviours are
yours to write.** Load by starting over: keep the file in a static, `Play.restart()`, and in the first fixed step of
the new world call `goOn`. Everybody is there when it returns; in the next step each `onReady` has run and you put your members back;
the step after that is the one after the save. Do nothing else in those two. `goOn` throws `.versionMismatch`, `.notFound`
for another world and `.invalidArgument` for a damaged state, and has changed nothing then. A world with characters or bodies that the
solver moves cannot be kept. `samples/12-rts/project/game/Session.swift` does all of it.

`UserData` works in a packaged world, and is unavailable in the editor's Play. `UserData.read(_:first:)` reads the head of a
file, for a list of saves. Save as well when `Time.now.isClosing`: the player has closed the window. The state of a large world
takes some milliseconds, and so do your sums and the write: do them in three frames, as `Menu.swift` there does.

What was spawned is spawned again on a load, in the same order. So `Play.state()` throws `.unavailable`, and says why, in a
play in which

- a behaviour that was spawned or enabled during play spawned or destroyed somebody in its `onReady`, which the load would do twice: do it in
  `onCreate` or in the first step. Those that were in the world from its first step may;
- `makeEntity`, `destroy(_:)` or a change of parent went to the `World` itself and not through `Spawn`;
- more than some 20,000 things were spawned and destroyed (65,536 entries). Shots and effects that a game makes by the thousand are
  better `Combat`'s arrows and the particles'.

### Audio

```swift
try Audio.play("explosion", at: impact)                          // positional, fire and forget
let hum = try Audio.play(Audio.cue("tank.engine"), attachedTo: tank,
                         options: PlayOptions(loop: true, fadeIn: 0.3))
try hum?.stop(fadeOut: 0.5)
try Audio.bus("Music").setVolume(0.2, fade: 2)
```

Audio is presentation, allowed in every phase. `play` returns `Voice?`: nil when the mixer had no
voice to give, and always nil while a tick is resimulated (then `play`, `stop` and `setVolume`
succeed and do nothing, so a rolled-back explosion is not heard twice). `PlayOptions` has `volume`,
`pitch`, `loop`, `bus` and `fadeIn`. A fixed step must not branch on `Voice.isPlaying`: it is not
simulation state. Resolve a cue you play often once with `Audio.cue(_:)`.

In a world made in the editor, a cue's name is its file's: `game/audio/cues/step.cycue` is `"step"`. What the
call leaves out (bus, volume, pitch, looping) is as the cue was authored. Stopping Play stops every
sound the behaviours started, pausing holds them, and a packaged world plays them the same way.

### Spawning prefabs

```swift
let worker = try Spawn.prefab("units/worker")                     // resolve in onCreate
let squad = try worker.instantiate(at: [Pose(position: a), Pose(position: b)])
let recruit = try worker.instantiate(at: Pose(position: barracks), parent: squad[0])
try World.destroy(recruit)                                        // the subtree, children first
```

Spawning is simulation: `instantiate` and `destroy` are allowed at initialisation and in a fixed
step and refused in `onUpdate`, because a spawn made from a frame would exist in one run and not in
its replay. `Spawn.prefab(_:)` may load the asset only at initialisation; in `F` or `U` an asset that
is not resident is `.unavailable`, so resolve every prefab in `onCreate` and keep the `Prefab`. A
batch is all or nothing. The same calls in the same fixed step give the same entities on every run.
`World.spawn(prefab:at:scale:parent:)` resolves and instantiates in one call — convenient in
`onCreate`, a lookup per call anywhere else. A prefab is a `SceneDescription` today; spawning a
cooked `EntityTemplate` through the ABI is a follow-up recorded in the change's tasks.

**In a world made in the editor, a node of that world is the prefab** (ABI 1.24):

```swift
let soldiers = try Spawn.copy(of: soldier)                        // resolve in onReady
let recruit = try soldiers.instantiate(at: Pose(position: gate))  // N F
try Spawn.destroy(recruit)
```

A copy has what the node was **authored** with, everything below it included: behaviours and their exports, model,
rig, body, agent, obstacle. What has happened to the node since does not matter, even that it was destroyed. The
copy's `onReady` runs at the start of the next step. It is gone when Play stops, and never saved.

To have something to copy that is not in the game itself, hide and disable it in the editor: set `visible` and
`enabled` of its `NodeFlags` to false. It is then not drawn, runs no behaviour, has no body and is in nobody's way.
Its copies start the same way, so show them:

```swift
let house = try houses.instantiate(at: Pose(position: site))
try SceneTree.setEnabled(house, true)      // F: what is below follows its parent
try SceneTree.setVisible(house, true)
```

Showing and hiding costs little, so what a unit carries can be a child that is shown while it is carried. A copied
model should have an imported material. A material graph takes a slot for each node that has one, and there are 128.

### Selection highlights

Marking a unit selected or hovered is not an ABI entry; it is one engine component,
`cy::rendering::selection::SelectionHighlight`, which `Selection.swift` finds by name and adds from
its eight bytes (`kind`, then `colour` as RGBA8):

```swift
try world.highlight(unit, .selected(red: 40, green: 140, blue: 255))
try world.highlight(hoveredUnit, .hovered(red: 255, green: 244, blue: 214))
try world.clearHighlight(unit)
```

In a world made in the editor this works in Play and in the package, and marks every mesh below the entity,
posed characters included. What hides a marked unit shows the unit's hidden part hatched.

`highlight` throws `.notFound` when nothing registered the component in that world — a world that no
selection pass outlines. The C++ half is `src/rendering/selection/` and
[`samples/13-rts-selection`](../../samples/13-rts-selection/README.md); `unit.abi_selection` drives
this exact path through the C ABI, and `SelectionTests.swift` pins the layout.

### The interface (ABI 1.6)

A game builds its HUD in CyberUI's store through fourteen `ui_*` entries, wrapped by
`CyberdyneKit/UI.swift` and `UIBuilder.swift`. Describe the tree once, mount it for the behaviour,
and update it by handle:

```swift
final class Commander: Behaviour {
    private var hud = UITree()

    override func onCreate() throws {
        hud = try mountUI {
            Panel("resource-bar") {
                Label("0", colour: 0xFFFF_D34D, name: "gold").id("gold")
                Button("Build", name: "build-button") { [unowned self] _ in self.buildRequested = true }
            }
            .layout(.anchored(min: Vec2(x: 0, y: 0), max: Vec2(x: 1, y: 0),
                              offsetMax: Vec2(x: 0, y: 17)).flex(.row, gap: 4, align: .centre))
            .style(UIStyle(background: 0xC80E_141C))
        }
    }

    override func onUpdate(_ delta: Double) throws {
        try hud["gold"].setText("\(gold)", colour: 0xFFFF_D34D)    // a repaint, no relayout
        let pointer = try Input.pointer()
        if pointer.pressed.contains(.left), try UI.hitTest(pointer.position) == nil {
            // the click was the world's, not the HUD's
        }
    }

    override func onUIEvent(_ event: UIEvent) throws { /* every event on this entity's elements */ }
}
```

| Kind | Node | Takes |
|---|---|---|
| panel | `Panel(name) { children }` | layout, style (background, border, radius, clipping) |
| label | `Label(text, colour:, scale:)` | text in the embedder's interface text (the built-in font in `samples/13-rts-api`), measured from its content |
| image | `Image(page:, uv:)` | an atlas page the embedder uploaded, tinted by the style's background |
| progress bar | `ProgressBar(value)` | a track (`background`) and a fill (`accent`) over `value` of it |
| button | `Button(title) { event in … }` | text, focus, and clicks routed to the mounting behaviour |

Modifiers: `.id(_:)`, `.layout(_:)`, `.style(_:)`, `.visibility(_:)`/`.shown(_:)`, `.opacity(_:)`.
`UILayout`'s defaults are the engine's (a stretching flex row of content-sized elements); `.anchored`
places an element in an absolute parent by corner fractions and offsets, `.flex` makes it a row or
column container, `.sized` fixes a preferred size. Colours are premultiplied `0xAARRGGBB`; lengths
are window pixels under the embedder's fixed-pixel scale.

**Phases.** Every interface entry is allowed at initialisation and in `onUpdate` and refused in
`onFixedUpdate`: the interface is presentation. A click arrives in the frame, before `onUpdate`; act
on it in the next fixed step, as with a key.

**Clicks.** A press and a release of the left button over one button is a click. The engine delivers
it to the behaviours of the entity the button was created for — `mountUI` creates every element for
the behaviour's own entity — through `CyBehaviourVTable.ui_event`: the button's action runs, then
`onUIEvent`. A focus change arrives as `.blur` then `.focus`.

**What a module may touch.** The root and the elements it created; the embedder's own elements in
the same store (the developer console) answer `.notFound`. With no interface bound — a dedicated
server, `--no-ui` — every call throws `.unavailable`, which `samples/13-rts-api` catches to play on
without a HUD.

`UITests.swift` drives all of it against `FakeEngine`; the engine half is
`integration.game_backend_ui`; `render.rts_api_hud` holds a Swift HUD to the C++ HUD it was written
from, primitive for primitive and byte for byte on a device.

### The widget toolkit (ABI 1.12)

Sixteen more `ui_*` entries put CyberUI's widget toolkit behind the same boundary, wrapped by
`CyberdyneKit/UIToolkit.swift` and `UIWidgetBuilder.swift`: real widgets (sliders, text fields,
drop-downs, virtualised lists, tabs, modal dialogs), `.cyui` documents and `.cyss` sheets,
animations, and navigation. The C++ side and the widget set are in
[the UI guide](ui.md#7-the-widget-toolkit).

```swift
final class SettingsMenu: Behaviour {
    var volume: Float = 0.5
    var subtitles = true
    var menu: WidgetTree?

    override func onCreate() throws {
        menu = try mountWidgets {
            WidgetNode.column(id: "menu") {
                WidgetNode.slider(in: 0...1, step: 0.05, id: "volume")
                    .bind(.value(self, \.volume))
                    .onChange { [unowned self] _ in self.applyVolume() }   // volume is already new
                WidgetNode.checkbox("Subtitles").bind(.checked(self, \.subtitles))
                WidgetNode.button("Back") { [unowned self] _ in self.close() }
            }
        }
    }

    override func onUpdate(_ delta: Double) throws {
        try menu?.refresh()            // what the game changed since, and nothing else
    }
}
```

| Facade | What it does |
|---|---|
| `Widget` | a handle: `text`/`setText`, `value`/`setValue`, `isChecked`/`setChecked`, `selected`/`select`, `setItems`, `setEnabled`, `setClasses`, `open`/`close`, `animate`, `find`, and 1.6's `focus`, `setShown`, `destroy` |
| `UI.createWidget(_:in:owner:)` | one widget from a `UIWidgetDesc` |
| `UI.loadDocument(_:)`, `UI.loadDocument(path:)`, `Behaviour.loadUI` | a document's widgets; by path, reloaded by the embedder on a save with every widget's state kept |
| `UI.loadStylesheet(_:)` | the game's sheet over the built-in theme |
| `UI.find(_:in:)`, `UIDocument[id]` | a widget by its `#id` |
| `UI.navigate(_:)` | a `UIAction` delivered; true when the interface took it |
| `UIAnimation` | `.fade`, `.slideX`, `.slideY`, `.pop`, `.background`, or any `UIAnimatedProperty` with a `UIEasing`; `stateFeedback` still plays under reduced motion |
| `WidgetNode`, `mountWidgets`, `WidgetTree` | the declarative layer: containers and leaves, `.id`, `.classes`, `.disabled`, `.onClick`, `.onChange`, `.onSubmit`, `.on(kind)`, `.bind`, `.appear` |
| `UIWidgetBinding` | `.value`, `.checked`, `.selected`, `.text` over a key path, held weakly; `.display` one way |
| `Behaviour.on(_:of:run:)` | a handler for one event kind of one widget, before `onUIEvent` |

**Events.** `.changed` carries a value in `UIEvent.value` (a toggle's 0 or 1) and a selection in
`UIEvent.index`; `.submitted` is a text field's Enter or Accept on a list row; `.opened` and
`.closed` a drop-down's list or a dialog. They reach the behaviours of the widget's owner — the
behaviour's own entity for `mountWidgets` and `loadUI` — through the same `ui_event` as a click. A
binding writes the player's value back before the node's own handler runs, and `refresh` does not
push it straight back.

**What a module may touch.** The widgets it made and the widgets of the documents it loaded; a
widget the embedder made answers `.notFound`. With no toolkit attached every 1.12 call throws
`.unavailable` while 1.6 still works.

`UIToolkitTests.swift` drives it against `FakeEngine`; the engine half — a real toolkit behind the
same entries — is `integration.game_backend_ui`.

### Deterministic math and the lockstep path (ABI 1.8)

`openspec/changes/add-deterministic-math` stage 8. Three files of CyberdyneKit:

| | What | How it matches the engine |
|---|---|---|
| `Fixed.swift` | `Fixed` (Q32.32 in an `Int64`), `Fixed16`, `Angle` (a binary angle in a `UInt32`), `FixedVec2`, `FixedVec3`, `FixedQuat` | `+` and `-` are `&+` and `&-` (Swift's `+` traps; the engine wraps); `*` is `multipliedFullWidth(by:)`, plus 2^31, shifted right 32; `/` divides the magnitudes a limb at a time with `UInt64.dividingFullWidth` and applies the engine's division-by-zero rule. `FixedTests` checks every committed vector line of `add`, `sub`, `mul`, `div`, `narrow16` and `angle_scale`, and reproduces the C++ sweep digests in `tools/detmath/vectors/digests.txt` |
| `Detmath.swift` | `sqrt`, `sin`, `cos`, `tan`, `atan`, `atan2`, `asin`, `acos`, `exp2`, `log2`, `exp`, `log`, `pow`, and `evaluate` over spans | one `detmath_*` call each: the engine's polynomial, never a Swift copy |
| `Lockstep.swift` | `enlist`, `order`, `unit`, `status` | the host's lockstep session (`cy::game_backend::LockstepAdapter`) |

```swift
let index = try Lockstep.enlist(.init(group: 0, position: FixedVec2(x: Fixed(4), y: Fixed(6))))
let angle = Angle(raw: order &* 0x3333_3333)                   // integer arithmetic on a turn
let target = FixedVec2(x: centre + Detmath.cos(angle) * radius,
                       y: centre + Detmath.sin(angle) * radius)
try Lockstep.order(.move(group: 0, to: target))                 // for the session's next tick
if try Lockstep.unit(index).justArrived { … }
```

A component field of type `Fixed` is a `CY_VAR_FIXED` field, read and written as its raw integer
with `world.fixed(…)` and `world.setFixed(…)`. `samples/13-rts-api`'s commander orders a lockstep
company this way (`game/Company.swift`), and the digest its session ends in is the one every CI leg
computes from the same orders in C++ (`host/company.h`, `determinism.cross_leg`).

### Global illumination (ABI 1.9)

`Illumination.swift` drives the world's `IlluminationSystem` (see
[the GI guide](global-illumination.md), section 6f). Every entry is presentation: it is accepted
from a frame callback and refused from a fixed step, so a simulation never reads light.

| | What |
|---|---|
| `Illumination.settings` / `apply(_:)` | mode, quality, tier preference, hardware ray tracing on or off, frame budget in ms; a quality change is recorded on the live probes, no light is dropped |
| `GIVolume.place(_:)`, `update(_:)`, `remove()` | a box with priority, blend distance, weight and its own quality, probe density, update rate, diffuse and specular intensity, tier and far-field overrides |
| `setClass(_:of:)`, `illuminationClass(of:)` | an entity's illumination class (`.automatic` returns it to the derived class) |
| `setEmission(_:of:)`, `setEmission(_:ofMaterial:)` | an emitter rule: automatic, cache only, promoted, or off — a lamp switched off in place |
| `irradiance(at:normal:)` | the indirect diffuse at a point; without a normal, the six-axis mean a body receives |
| `status` | world tier, convergence, measured and allocated ms, volumes, objects, emitters, disabled emitters, promoted lights |

```swift
var settings = try Illumination.settings
settings.quality = .high
try Illumination.apply(settings)
try Illumination.setEmission(.off, ofMaterial: "lamp-glass")
let under = try Illumination.irradiance(at: guardPosition)   // what the guard stands in
```

`integration.swift_illumination` loads `bindings/swift/fixtures/illumination/LightProbe.swift`
against a real `IlluminationSystem`: the luminance under the lamp falls from 2.149 to 1.032 when the
script puts the glass out, and every call from a fixed step is refused.

#### Turn on GI in your game

The calls above tune a GI; the host decides whether the frame is lit by it. Two hosts do it today:

* **The editor.** Give the world a "Global Illumination" node (the lighting panel's GI half, or
  `gi.settings.set`): the viewport's Lit view is lit by the engine's device GI, and in Play your
  behaviours' `Illumination` and `GIVolume` calls reach that same GI — what you tune from Swift is
  what you see in the viewport the next frame. Nothing else to do.
* **Your own host**, as `samples/13-rts-api`'s is: hand the level to an `IlluminationSystem`, bind
  `cy::game_backend::IlluminationAdapter` on the ABI host with the material names and entities your
  game addresses, run the system's update once a frame after `frame_update`, and attach
  `gi_gpu::GpuGiFrame` to the frame. The GI guide's section 6g is the walkthrough, with the code.

Then the game is Swift. `samples/13-rts-api/game/Lighting.swift` is the worked example: the
commander places a volume over its base in `onCreate`, and from `onUpdate` puts the beacon out by
its glass's material name and lights it again, reading the light on a guard's chest in between:

```swift
volume = try GIVolume.place(.init(bounds: Self.base, overrides: [.quality(.epic), .updateRate(2)],
                                  priority: 1, blendDistance: 2))
try Illumination.setEmission(.off, ofMaterial: "beacon")       // frame 151
let dark = try Illumination.irradiance(at: guardSpot, normal: facingBeacon).luminance
try Illumination.setEmission(.automatic, ofMaterial: "beacon") // frame 251
```

`integration.rts_api_sample` holds the numbers (the light on the guard's chest falls to about a
quarter with the beacon out and comes back), and `smoke.rts_api_gi` the picture: drawn with
`--render`, the frame round the beacon's foot darkens and brightens with the game's calls, and a
frame costs 6.3 ms at 480x270 with the GI 1.0 ms on the device. Two rules carry over from the API:
every call is refused from `onFixedUpdate`, and a lamp you want seen in the frame should light
through the cache rather than be promoted — the GI guide's section 6g says why.

### Menus: rebinding, display settings and player files (ABI 1.17)

A game's settings screen goes to the engine through four Kit types (`Menus.swift`):

| Type | What it wraps |
|---|---|
| `InputAction.rebind(scheme:slot:conflict:user:)`, `Rebinding.poll()`, `Rebinding.cancel()`, `InputAction.binding(scheme:slot:)` | the input system's rebinding flow: the ENGINE listens, takes the next control on that scheme and settles a conflict by the policy given (`.reject`, `.swap`, `.allow`, `.unbindPrevious`) |
| `InputProfile.save()`, `.load(_:)`, `.reset()` | the player's overrides as text, over the authored bindings |
| `Video.settings`, `Video.apply(_:)`, `Video.modes` | resolution, quality preset, upscaler mode, fullscreen and v-sync; the host's renderer acts on them |
| `UserData.write(_:text:)`, `.readText(_:)` | the player's files, one plain name each |

and `Widget.setTooltip(_:)`. A rebind is not a key the game reads:

```swift
try jump.rebind(scheme: .gamepad, conflict: .swap)
// ...each frame:
let state = try Rebinding.poll()
switch state.status {
case .listening: break
case .applied:   try UserData.write("bindings.cyinputprofile", text: try InputProfile.save())
case .conflict:  showConflict(state.conflict)   // only under .reject
default:         break                           // cancelled by Escape or Back
}
```

`samples/16-menus` is the worked example, with its settings, controls and inventory screens in
`game/`; [the UI guide](ui.md#14-menus-settings-rebinding-and-player-files) has the C++ side and
the pictures.

### Lights for a moment (ABI 1.11)

`Lights.swift` spawns lights that live a few frames — a muzzle flash, a spark, a fireball — or until
destroyed (see [the many-lights guide](many-lights.md)). A light is presentation: every call is
accepted from `onUpdate` and refused from `onFixedUpdate`.

| | What |
|---|---|
| `Light.spawn(.point(at:colour:candela:range:lifetime:fade:))` | a point light; `.spot`, `.rect`, `.disc`, `.sphere` and `.tube` likewise, area lights in nits and metres |
| `update(_:)`, `move(_:to:)` | a new description, or the same one somewhere else, keeping the light's age |
| `destroy()`, `isAlive` | end it now; whether it still lives |
| `Light.status` | live, capacity, spawned, expired, refused |

A full pool throws `.outOfRange`, a light that ended `.notFound`.

### The first-person camera and the weapon view (ABI 1.13)

`FirstPerson.swift` drives a camera's first-person behaviours and the weapon view drawn beside it
(see [the first-person weapon view guide](first-person-weapon-view.md)). The camera is presentation:
every call is accepted from `onUpdate` and refused from `onFixedUpdate`.

```swift
let eye = try FirstPersonCamera(camera: player, settings: FirstPersonSettings())
try eye.setWeaponView(WeaponView(layers: 1 << 5))   // the arms and the weapon's layer
// onUpdate:
try eye.feed(look: mouseDelta, speed: speed, aiming: aimHeld, airborne: !grounded)
if fired { try eye.kick(pitch: 3.0) }
let state = try eye.state()
```

| | What |
|---|---|
| `FirstPersonCamera(camera:settings:)`, `configure(_:)` | give a camera behaviours, or new settings keeping its look |
| `feed(look:speed:aiming:airborne:)` | the mouse's counts — no sensitivity on the binding: it is applied once, in the camera — the speed over the ground and the flags; several calls in one frame add their look |
| `kick(pitch:yaw:)`, `reset(yaw:pitch:)` | a shot's impulse into the recoil spring; a cut |
| `state()` | `FirstPersonState`: the control look, the recoil, the sights, both lenses, the bob, the weapon's pose in the eye, the view and weapon aims |
| `setWeaponView(_:)`, `weaponView()` | `WeaponView`: layers, lens, near and far planes, depth fraction, receives, casts and contact shadows |

A camera with no behaviours throws `.notFound`; a setting out of range `.invalidArgument`.

### Effects and decals (ABI 1.15)

`Effects.swift` plays what a shot leaves behind (see [the first-person demo
guide](first-person-demo.md)): a VFX system the host registered by name, fire-and-forget, and a
decal into the frame's budget. Both are presentation: playing and spawning are accepted from
`onUpdate` and refused from `onFixedUpdate`; resolving a name is accepted anywhere, so a fixed step
may keep the handle its frame plays.

```swift
let sparks = try Effect.named("impact.sparks")        // onCreate
let scorch = try DecalMaterial.named("impact.scorch")
// onUpdate, for a hit the last fixed step queued:
try sparks.play(at: hit.point, parameters: [n.x, n.y, n.z, 0, -hit.point.y, 0, 0, 0])
try Decal.spawn(.mark(scorch, at: hit.point, normal: hit.normal, radius: 0.14))
```

| | What |
|---|---|
| `Effect.named(_:)`, `play(at:scale:parameters:)` | an effect, played once where and how large you say; up to eight floats override its declared parameters, four a parameter, in declaration order |
| `DecalMaterial.named(_:)` | a decal material the host described |
| `Decal.spawn(_:)`, `Decal.Description.mark(_:at:normal:radius:)` | a decal: a box whose +Z is the surface's normal, projected along −Z; nil when the full budget evicted the new mark |
| `Decal.status` | live, capacity, spawned, evicted |

A name the host has not registered throws `.notFound`, a full simulation world `.outOfRange`.

### Fog of war (ABI 1.10)

`FogOfWar.swift` gives entities sight and asks what a team sees (see [the fog of war
guide](fog-of-war.md)). The grid is simulation: `setVision` is accepted from `onCreate`, `onReady`
and `onFixedUpdate` and refused from `onUpdate`; the questions are accepted anywhere. A reveal
radius is a `Fixed` and a position a `FixedVec2`, so nothing crosses as a float.

| | What |
|---|---|
| `FogOfWar.setVision(_:of:)` | an entity's team (1 to 32), reveal radius in metres, and whether it leaves a ghost |
| `vision(of:)`, `revealRadius(of:)` | the vision an entity was given |
| `cell(team:at:)`, `isVisible(team:at:)` | how a team knows the cell holding a point: `.unexplored`, `.explored`, `.visible` |
| `sight(team:of:)` | how a team sees an entity: `.hidden` (do not draw it), `.ghost` (where last seen), `.visible` |
| `status` | the grid's size, units placed, tick, visible cells, ghosts, digest |

`samples/13-rts-api/game/Fog.swift` gives the squad and the barracks blue's sight and an enemy camp
red's, shows a raider's minimap dot only while blue sees it and the watchtower's as a ghost, and is
refused once when it tries to give sight from a frame; `integration.rts_api_sample` checks every
number, and `smoke.rts_api_fog` draws it.

### Diagnostics

```swift
Log.info("Commander: \(squad.count) units ready")
Log.warning("…")
Log.error("…")
```

`Log` writes into the engine's diagnostic stream through the `log` entry, not stdout, so a line lands
in the same timeline as the engine's own. There are three levels because
`cy::DiagnosticSeverity` has three; `Severity` is generated from `CySeverity`. With no engine bound
the message goes to `Log.fallback`, which a test can replace to assert on what a behaviour said. An
engine failure reaches Swift as `CyberdyneError.status(Status, message:)` carrying the engine's own
`get_last_error` text; the other cases are `.invalidHandle` and `.notRepresentable(String)`.

---

## 6. Worked example: `samples/13-rts-api`

The end-to-end proof of ABI 1.3: a camera that the keys and the screen edges pan, a unit picked under
the pointer, sent to a clicked ground point, heard arriving, and a new unit built with a key. Every
decision is Swift calling the engine; the C++ host binds the adapters and builds the level, and does
not carry a single value between the game and a server. ABI 1.5 adds four more: the `Commander` and a
`Scout` are attached to level nodes, so the tree's pump drives their `onEnterTree`/`onReady` and
resolves their `@Node` paths; `trainUnits` is a `@System` the engine's scheduler runs every fixed
tick, ordered against a native reader of the same column; the scout walks a hero with a character
controller; and it kicks a crate with an impulse. ABI 1.6 adds the HUD: the commander mounts the
resource bar, selection panel and minimap of `samples/13-rts-selection` — written in Swift — and a
Build button, writes them from the game each frame, and builds a worker when the button is clicked.

```sh
just run-sample rts-api
just run-sample rts-api --no-systems      # the scheduler's control: trainUnits never runs
just run-sample rts-api --no-ui           # the interface's control: no HUD, the Build click is the world's
just test-named rts_api_sample    # integration.rts_api_sample
```

| File | What it holds |
|---|---|
| `game/Game.swift` | the `@GameModule` (section 2), and the `trainUnits` system |
| `game/Contract.swift` | content names, the collision layers, the report components, `Veterancy` |
| `game/Commander.swift` | the squad, the selection, the orders, the build key and button, the HUD's model, its tree callbacks |
| `game/Hud.swift` | the HUD (`RtsHud`), its model, and `HudShowcase` for `render.rts_api_hud` |
| `game/Scout.swift` | a character-controlled hero, and a kicked crate |
| `game/RtsCamera.swift` | panning |
| `host/` | servers, adapters, the scene bridge, the schedule, the level, bodies, the scripted player |

### The contract: names and layers

What the game and the host agree on is only names. `Contract.swift`:

```swift
enum Content {
    /// The worker unit's prefab. The host registers it as resident, so `Spawn.prefab` never loads.
    static let worker = "units/worker"
    /// The cue played when a unit reaches the point it was sent to.
    static let arrived = "unit.arrived"
    /// Keyboard camera panning: a two-axis action on WASD and the arrow keys.
    static let pan = "camera.pan"
    /// The build key.
    static let spawn = "unit.spawn"
}

enum Layers {
    static let ground = Physics.Filter(mask: 1 << 0)
    static let units = Physics.Filter(mask: 1 << 1)
}
```

The host puts the ground on collision layer 0 and every agent's kinematic capsule on layer 1, so a
click can ask for a unit or for the ground and get only that.

### Three callbacks, three phases

`Commander.swift`'s header is the whole design:

```swift
//   onCreate       (no phase)    resolve the prefab and the cue, spawn the starting squad
//   onUpdate       (frame)       read the pointer, pan the camera, pick a unit or a ground point
//   onFixedUpdate  (fixed step)  hand the recorded order to navigation, hear arrivals, build
```

**Creation.** Resolve once, where the engine may still load, and spawn the starting squad as one
batch:

```swift
override func onCreate() throws {
    guard let world else { throw CyberdyneError.invalidHandle }
    report = try Components.register(RtsReport.self, in: world)
    if !world.has(report, on: entity) {
        try world.add(report, to: entity)
    }
    reportFields = ReportFields()

    // Resolved once, here, where the engine may still load. A fixed step would get
    // `.unavailable` for an asset that is not resident rather than stall on it.
    worker = try Spawn.prefab(Content.worker)
    arrivedCue = try Audio.cue(Content.arrived)
    camera = RtsCamera(focus: mapCentre, speed: panSpeed, edgeBand: edgeBand)

    let starting = try worker.instantiate(at: [
        Pose(position: firstUnit), Pose(position: secondUnit),
    ])
    for unit in starting {
        try enlist(unit)
    }
    Log.info("Commander: \(squad.count) units ready")
}
```

`enlist` configures each unit as a navigation agent from `@Export`ed tunables (`unitRadius`,
`unitHeight`, `unitSpeed`, `arrivalDistance`), so a designer changes them without touching code.

**The frame.** Read the pointer and the camera, decide what a click means, and **record** it:

```swift
override func onUpdate(_ delta: Double) throws {
    guard let active = try Camera.active() else { return }
    let pointer = try Input.pointer()
    let keys = try Input.action(Content.pan).axis2
    let viewport = try active.view().viewport
    let direction = camera.direction(keys: keys, pointer: pointer, viewport: viewport)
    try camera.pan(active, direction: direction, delta: Float(delta))

    if pointer.pressed.contains(.left) {
        try select(under: pointer, through: active)
    }
    if pointer.pressed.contains(.right) && !selected.isNull {
        try order(under: pointer, through: active)
    }
}
```

Selection is a camera ray and a physics query against the unit layer only, so the ground under a
unit never wins:

```swift
private func select(under pointer: Pointer, through camera: Camera) throws {
    let ray = try camera.ray(under: pointer)
    let hit = try Physics.raycast(ray, filter: Layers.units)
    selected = hit.map(\.entity).flatMap { squad.contains($0) ? $0 : nil } ?? .null
}
```

An order asks for the ground only, so a unit in the way does not become the target, and it is kept
as a value for the next fixed step, because `NavAgent.move(to:)` is refused in a frame:

```swift
private func order(under pointer: Pointer, through camera: Camera) throws {
    let ray = try camera.ray(under: pointer)
    if let ground = try Physics.raycast(ray, filter: Layers.ground) {
        pendingOrder = ground.point
    }
}
```

**The fixed step.** Act on the recorded order, hear arrivals, build:

```swift
override func onFixedUpdate(_ delta: Double) throws {
    // A click that deselected after the order was recorded leaves nobody to send.
    if let target = pendingOrder, !selected.isNull {
        try NavAgent(selected).move(to: target)
        tally.orders += 1
    }
    pendingOrder = nil
    for unit in squad {
        try listen(to: unit)
    }
    if try Input.action(Content.spawn).justPressed {
        try enlist(worker.instantiate(at: Pose(position: barracks)))
        tally.spawns += 1
    }
    try publish()
}
```

`listen(to:)` plays the cue on the one tick navigation reports the arrival, so a cue plays once
however long the unit then stands there:

```swift
private func listen(to unit: Entity) throws {
    let state = try NavAgent(unit).state
    guard state.justArrived else { return }
    tally.arrivals += 1
    if try Audio.play(arrivedCue, at: state.position) != nil {
        tally.cues += 1
    }
}
```

The build key reads action state, which is resolved per tick and so is legal in a fixed step, and
spawns there because spawning is refused in a frame. `publish()` writes the tallies into `RtsReport`
with `setValue` and `setFloat`; the host reads that component only to print the report its test
checks.

**The camera.** `RtsCamera.pan` moves a ground point and hands it to the rig:

```swift
mutating func pan(_ camera: Camera, direction: Vec2, delta: Float) throws {
    let moving = direction.x != 0 || direction.y != 0
    guard moving || !placed else { return }
    focus.x += direction.x * speed * delta
    focus.z += direction.y * speed * delta
    try camera.setTarget(CameraTarget(focus: .position(focus)))
    placed = true
}
```

and `direction(keys:pointer:viewport:)` adds an edge pan only when the pointer `isPresent`,
`isInWindow` and not `isOverUI`.

### Extending it: a selection outline

The sample does not draw the selection. To add it, register the selection component in the host's
world (`register_selection_highlight`, as `samples/13-rts-selection/main.cpp` does, together with a
selection pass that draws it) and, in `select(under:through:)`, clear the previous unit and mark the
new one:

```swift
if !previous.isNull { try world?.clearHighlight(previous) }
if !selected.isNull { try world?.highlight(selected, .selected(red: 40, green: 140, blue: 255)) }
```

Without the component registered, `highlight` throws `.notFound`, and the bridge disables the
behaviour — which is why the sample as written does not call it.

### What the test proves

`integration.rts_api_sample` runs the host as a separate process and reads its report: the keyboard
pan moved the camera about +6 m and the edge pan about -6 m; the clicked entity is the one the game
selected; one order was issued and the unit arrived within its arrival distance while the other did
not move; one arrival, one accepted cue, one voice; the build key made a third worker; none of it
happens with `--no-behaviours`; two runs print the same report. ABI 1.5's half: `onEnterTree` and
`onReady` reached the commander exactly once and both `@Node` paths resolved; `trainUnits` ran on all
420 fixed ticks and the scheduler ordered it after the native reader; the hero walked about 4 m,
jumped and stands on the ground; the crate left at 5 m/s; `--no-systems` runs no system and changes
nothing else. It was proven red by breaking `physics_raycast` and `audio_play`, and the 1.5 half by
the mutations recorded in `openspec/changes/add-swift-m12-gaps/evidence/`. ABI 1.7's half: all
four units carry an animator over the host's cooked `worker` rig; the ordered unit walked while
its agent followed the path, cheered on arrival and was stood down to idle by the cheer's own
`cheer_done` event, while the bystander and the two built units never left idle; the pose moved; the game
read the footfalls and the one cheer finishing, each once; with `--no-behaviours` nothing is
animated. Proven red by a game that always plays idle and one that ignores the cheer's event
(`openspec/changes/add-swift-animation-api/evidence/falsification.md`). The README's known limits apply: the navigation funnel walks a
staircase off a cell row, and the click-to-order hand-off is in-process (single-player; a lockstep
RTS needs the `gameplay_submit_command` append `design.md` names).

---

## 7. The bindings, and adding an ABI entry

### One header, one description, three consumers

```mermaid
flowchart LR
    header["src/abi/include/cy/abi/cy_abi.h"]
    describe["tools/abi/abi_describe.py<br/>the one parser"]
    baseline["src/abi/abi_baseline.json<br/>committed"]
    gate["tools/abi/abi_gate.py<br/>just quality-abi"]
    swiftgen["tools/gen/swift/overlay_gen.py<br/>+ overlay/entries.py labels"]
    rustgen["tools/gen/rust/sdk_gen.py<br/>+ sdk/entries.py names and docs"]
    swiftout["bindings/swift/Sources/CyberdyneABI (header copy)<br/>CyberdyneCore/Generated<br/>Tests/CyberdyneCoreTests/Generated"]
    rustout["editor/crates/cy-editor-sdk/src/generated"]
    impl["src/abi/src/interface.cpp<br/>kInterface, positional"]
    layout["src/abi/tests/test_layout.cpp<br/>sizeof and offsetof"]

    header --> describe
    describe --> gate
    baseline --> gate
    describe --> swiftgen --> swiftout
    describe --> rustgen --> rustout
    header --> impl
    describe -.->|"numbers checked against the compiler"| layout
```

* `abi_describe.py` derives every struct's size and offsets from the declarations rather than by
  compiling, because a compiled description describes one toolchain on one machine and the baseline
  is diffed across the platform matrix. `test_layout.cpp` checks the model against the compiler.
* The gate compares the description with `abi_baseline.json`: an append with `CY_ABI_MINOR`
  incremented passes; a reorder, a removal, a changed signature, an inserted struct member, a
  changed enum value or a minor that did not move is refused, naming the entry and printing the
  approval stanza that would record the break in `src/abi/abi_approvals.toml` (empty, and meant to
  stay so).
* Both generators hold one hand-written table, `entries.py`, because the description strips
  parameter names and Swift needs argument labels (Rust needs names and a doc line). Each table is
  validated against the description, so **appending an entry stops generation until somebody names
  its parameters**. Which wrapper an entry lands on is derived: a first parameter of `CyWorld` makes
  it a method on `World` (`world_create_entity` becomes `world.createEntity()`), `CyEngine` on
  `Engine`, otherwise `Interface`.

The checks that keep them in step:

| Check | Runs | Holds |
|---|---|---|
| `just quality-abi` / `integration.abi_baseline` | no build needed | the header matches the baseline |
| `just quality-abi --selftest` / `integration.abi_gate` | no build needed | the gate still refuses a reorder, a removal and a break |
| `just generate-swift --check` / `integration.swift_overlay` | no Swift needed | the committed overlay and header copy are what regeneration produces |
| `integration.swift_overlay_gen` | no Swift needed | the generator refuses an ABI it does not fully cover |
| `python3 tools/gen/rust/sdk_gen.py --check`, run by `cargo test -p cy-editor-sdk` | Rust | the committed SDK bindings are current |
| `unit.abi` | C++ | the table's shape, the phase rule, `struct_size` both ways, the 1.3 layouts, each group against fake backends |

### Adding an entry, end to end

Suppose a game needs a new service verb. The steps, in order, with the file each lands in:

1. **Header.** Append the entry at the end of `CyInterface`, below the marker
   `Append new entries below this line. Never above it, never between.` and after
   `animation_joint_pose`, under a `/* --- 1.8: … --- */` comment. Give it its `[N F U]` phase list and
   whatever ownership rule is its own. Return `CyResult`; take `CyEngine` first so the generator
   puts it on `Engine`. A new struct begins with `uint32_t struct_size`, uses only fixed-width
   members, and gets a `CY_ABI_STATIC_ASSERT` on its size. Increment `CY_ABI_MINOR` to `8u`.
2. **Backend seam.** Add the method to the service's abstract backend in
   `src/abi/include/cy/abi/game/<service>.h` (or a new backend pointer on `GameServices` in
   `services.h`), and implement it in the adapter in `src/game_backend/`.
3. **Thunk.** Write it in `src/abi/src/game/<service>_thunks.cpp` and declare it in `thunks.h`,
   following the six steps `services.h` lists before a backend is reached: a null engine is
   `INVALID_ARGUMENT`; `require_phase(engine->game, <phase bits>, "<entry>")` refuses a phase the
   entry's list does not name, with the bits built from `kPhaseNone`, `kPhaseFixed` and
   `kPhaseFrame`; an unbound backend is `UNAVAILABLE`; sized structs go through `read_sized` /
   `write_sized`; presentation writes do nothing while resimulating; a structural call bumps the
   world's epoch. Report failures with `report(...)` and call `clear_last_error()` on success.
   `input_pointer` in `input_thunks.cpp` is a short example with a backend; `time_get` is one
   without.
4. **Table.** Add `&cy::abi::game::<entry>` at the **same position** at the end of `kInterface` in
   `src/abi/src/interface.cpp`. The initialiser is positional: an entry in the wrong place is a
   compile error only when the neighbouring signatures differ. Update the version in
   `cy_get_interface`'s refusal message, which spells `"this engine exports ABI 1.5 …"` literally,
   and the checks that pin it: `test_interface.cpp` looks for `"1.5"` in that message, and
   `test_game_services.cpp` asserts `abi_minor >= 5U` and that `character_state` is the table's last
   entry (`offsetof(CyInterface, character_state) + sizeof(void*) == sizeof(CyInterface)`).
5. **Baseline.** `just quality-abi` now reports the change as compatible but the committed
   description stale, and fails; `just quality-abi --update` rewrites `abi_baseline.json`, which is
   committed with the change.
6. **Generators.** Add a record to `tools/gen/swift/overlay/entries.py` (argument labels, and
   `result="throwing"` for an entry whose `CyResult` reports failure) and to
   `tools/gen/rust/sdk/entries.py` (names, `result="fallible"`, and a `doc` line). A new enum also
   needs a row in each generator's enum table in `emit.py`, beside `CyPhase`'s. Then `just generate-swift` and `just build-editor --generate`, and commit
   the output: `Generated/*.swift`, the header copy, the Swift layout suite
   (`Tests/CyberdyneCoreTests/Generated/LayoutTests.swift`), and
   `cy-editor-sdk/src/generated/`. `ABI.minor` and `ABI.interfaceTableSize` change with it.
7. **Kit facade.** Add the Swift verb in the service's file under `Sources/CyberdyneKit/`, over
   `GameServices.engine()` so it throws `.unavailable` with no engine, filling `struct_size` with
   `MemoryLayout<…>.size` on every struct it passes, as `Time.now` does.
8. **Tests.** A `unit.abi` case in `src/abi/tests/test_game_<service>.cpp` against a fake backend,
   including the refused phase; a table-shape case in `test_game_services.cpp` (the new entry
   follows `spawn_destroy`, is the last entry, and is set); for a new struct, its `sizeof` and
   `offsetof` rows in `src/abi/tests/test_layout.cpp`, written from the numbers the description
   computed, because that file is hand-written; an adapter case under `src/game_backend/tests/`
   against the real server; and a Swift case
   in `Tests/CyberdyneKitTests/` that installs the entry into `FakeEngine` (section 8) and asserts
   what the facade sent and what it made of the answer. Prove each red once.
9. **Docs.** The entry's row in `src/abi/README.md`, the Kit section of `bindings/swift/README.md`,
   and the change's `design.md` entry reference.

A module that uses the new entry sets `min_abi_minor = 4` in its manifest. It will refuse to load
on a 1.3 engine — `Interface.isCompatible` requires the engine's `table_size` to be at least the
overlay's `interfaceTableSize` — and an older module keeps working on the new engine, because
`cy_get_interface(1, 3)` returns the same table.

### What breaks if you do not

| Violation | What happens |
|---|---|
| inserting an entry mid-table, or reordering | every module compiled earlier calls the wrong function through the right slot; the gate refuses it |
| removing an entry, or changing a signature | the same, at that slot; refused |
| appending without bumping the minor | "is this engine at least 1.3?" answers wrongly; refused as `abi.minor.not-bumped` |
| inserting a struct member, or dropping `struct_size` | the engine reads a module's struct at the wrong offsets; refused |
| forgetting `entries.py` | `just generate-swift` stops, naming the entry |
| editing `Generated/` or the header copy by hand | `integration.swift_overlay` fails with the diff |
| a Swift struct mirror written by hand | it compiles and reads the wrong bytes the day the C struct grows; the generator deliberately writes none |
| a thunk that skips `require_phase` | a fixed step reads device state and a replay diverges; `unit.abi` phase cases exist to catch it |

A genuinely necessary break is a major version, a reviewed `abi_approvals.toml` entry, and every
module rebuilt.

---

## 8. Hot reload, determinism, testing, debugging, pitfalls, and what is not built

### Hot reload and state migration

The reload model and its measurements are in `src/abi/include/cy/abi/module.h`; the sequence is
`BehaviourRuntime::reload` in `src/abi/src/module.cpp`, which does every check that can refuse
before anything that cannot be undone:

```
open the new image → serialize every instance through its own vtable → open the next generation and
run the new entry point → check every live type and schema → (point of no return) destroy and shut
down → recreate and restore by name
```

A failure before the point of no return keeps the previous generation live and every instance
valid; `ReloadReport.failure` says which (`ImageDidNotOpen`, `EntryRefused`, `TypeNotRegistered`,
`SchemaTooNew`). A failure while recreating and restoring, after the old instances are gone, is
reported as `RestoreFailed` (or `SchemaTooNew` from a `deserialize`) with "reload restored
partially"; the new generation is then live. No image is ever unloaded — unloading a Swift image was measured
unsafe while the Swift runtime outlives it — at a cost of 58-85 kB of address space per reload.

What survives is **exported state**, serialized into the `CYST` blob `Serialization.swift`
describes and restored **by name**, each entry carrying its kind:

* adding an `@Export` is free: the new property keeps its default;
* removing one is free: the saved key is skipped;
* changing a property's type drops the saved value with a warning, rather than reinterpreting bits;
* **renaming** one is a silent loss unless you claim the old key in `onMigrate`;
* private state is not carried; rebuild it in `onAfterReload(restored:)`.

The reload fixture's second generation (`bindings/swift/fixtures/reload/v2/Counter.swift`) renames
`ammo` to `mana`, halved, adds `shield`, and bumps the schema:

```swift
@Behaviour(name: "SwiftCounter", schema: 2)
final class SwiftCounter: Behaviour {
    @Export var health: Int64 = 95
    @Export var mana: Int64 = 0
    @Export var shield: Int64 = 10
    @Export var label: String = "player"
    ...
    override func onMigrate(_ key: String, _ value: Value) throws -> Bool {
        guard key == "ammo", case .i64(let ammo) = value else { return false }
        mana = ammo / 2
        return true
    }

    override func onAfterReload(restored: Set<String>) throws {
        reloadedFrom = restored
        Log.info("SwiftCounter restored \(restored.sorted().joined(separator: ", "))")
    }
}
```

Bump `schema` whenever the exported shape changes. A blob from a newer schema than the code is
refused with `CY_RESULT_SCHEMA_TOO_NEW` — the reload fails and the old generation stays — which is
what `integration.swift_reload` checks with a third generation that goes back to schema 1. Keep
`@Behaviour(name:)` stable: a live instance whose type name is missing from the new image fails the
reload with `TypeNotRegistered`. Service handles (`InputAction`, `Prefab`, `AudioCue`, …) are engine
state and stay valid across a reload, so `onAfterReload` need not re-resolve them.

### Determinism rules for gameplay code

The engine enforces the phase rules; these are the ones it cannot:

* **Change the simulation only in `onFixedUpdate`.** Decide in `onUpdate`, record a value, act in
  the next fixed step (section 6).
* **Use `fixedDelta` or the `delta` argument in a fixed step**, never wall-clock time; `Time.now`
  already reports `frameDelta` and `interpolation` as zero there.
* **Do not branch a fixed step on presentation.** `Voice.isPlaying` and camera state are not
  simulation state.
* **Iterate in a stated order.** Every engine list is totally ordered; keep yours that way. A Swift
  `Dictionary` or `Set` iterates in a hash order that is seeded per process, so iterate an `Array`
  (as `Commander` does with `squad`) or sort first.
* **No randomness or time from Foundation in a fixed step.** Nothing in the ABI can check it.
* **Arrival and failure are events.** Use `justArrived` / `justFailed`, not a distance threshold.
* **Use `Fixed` for anything a fixed step writes to authoritative state in a `CrossPlatform` or
  `Lockstep` session.** A float is the same bits only on the same binary and architecture; `Fixed`
  (ABI 1.8) is the same bits everywhere, and `+`, `-`, `*` and `/` on it are the engine's own rules
  (see "Deterministic math and the lockstep path" below). Convert a float into `Fixed` only where
  the design allows it — at cook, in session configuration, or when the peer that issues a command
  creates it (`Fixed(cooking:)`) — and never in the middle of a step. A float write to a `Fixed`
  component field is refused with `.permissionDenied` in such a session.
* **A lockstep order goes through the command stream.** `Lockstep.order` records it for the
  session's next tick, from a fixed step or a frame; every peer executes the same log. Keep its
  payload `Fixed`: the stream refuses a float payload under `Lockstep`. See
  [`simulation-and-determinism`](../../openspec/specs/simulation-and-determinism/spec.md) for the
  profiles.

### Testing Swift with `FakeEngine`

`Tests/CyberdyneKitTests/FakeEngine.swift` is an interface table built in Swift: a suite installs the
entries it exercises as non-capturing closures and binds the table, so a facade runs with no engine
in the process. From `SpawnTests.swift`:

```swift
FakeEngine.install { table in
    table.spawn_resolve = { _, asset, prefab in
        guard let asset, String(cString: asset) == "units/tank" else {
            return FakeEngine.fail(CY_RESULT_NOT_FOUND, "spawn_resolve: no prefab")
        }
        prefab?.pointee = kTank
        return CY_RESULT_OK
    }
    ...
}
```

and a refusal is asserted as the error a game would see:

```swift
XCTAssertThrowsError(try World.spawn(prefab: "units/tank")) { error in
    XCTAssertEqual(
        error as? CyberdyneError,
        .status(
            .permissionDenied,
            message: "spawn_instantiate may not be called during frame update"))
}
```

`FakeEngine.uninstall()` in `tearDown` unbinds, so a later suite that expects no engine sees none.
The diagnostics entries are always installed, because a throwing call reads `get_last_error`.

To run the package's cases:

```sh
python3 bindings/swift/tools/cy_swift_module.py --test    # swift test over bindings/swift
just test-named swift    # swift_overlay, _gen, _no_runtime, _package, _reload, _module_depends
just quality-swift-format                                 # swift-format over bindings/swift/ and samples/04-character/game/
```

`just test-integration` and `just test-all` include the Swift suites when a toolchain is present.
A game's own logic is best tested the same way: keep decisions in plain Swift types (as
`RtsCamera.direction` is a pure function) and test the facade calls against `FakeEngine`. A whole
game is tested the way `integration.rts_api_sample` is — a host in a separate process, a report,
a negative control, and two runs compared.

### Debugging

`bindings/swift/README.md`, "Debugging", records a session run against this tree. In short: use the
toolchain's `lldb` through the same login shell
(`bash -lc '. ~/.local/share/swiftly/env.sh; lldb …'`), because the system `lldb` has no Swift
plugin; set breakpoints **by mangled symbol** (`nm libCyGame_g<N>.so` lists them) rather than by
file, because the module is `dlopen`ed after launch and a pending file breakpoint does not resolve;
and set `SWIFT_BACKTRACE=enable=no` in harnesses. The generation is in the symbol
(`$s9CyGame_g012SwiftCounterC13onFixedUpdateyySdF`), so a breakpoint names the generation it
belongs to. Most failures need no debugger: a thrown error is logged with the behaviour and the
callback, and the instance is disabled.

### Pitfalls

| Symptom | Cause | Fix |
|---|---|---|
| `swift: command not found` in a new terminal, or a build that cannot find Swift | swiftly wrote its environment line only to `~/.profile` | add it to `~/.bashrc` ([building guide](building.md#swift-m4--playable)); `just env-doctor` |
| `project.build` refuses: "the project has no game directory" on a `swift-gameplay` project | the template writes `gameplay/Gameplay.swift`, and `ProjectService` builds `<project>/game` (its `sources` default; `project.json` is not read for it) | put the sources in `game/` |
| A file in a subdirectory of `game/` is not compiled | `cy_swift_module.py` copies `sources.glob("*.swift")`, the top level only | keep module sources flat in `game/` |
| The loader reports the module "did not export its declared entry symbol" | no `@GameModule` in the game's own module | add one; it must not live in a dependency |
| `permissionDenied` from `Input.pointer()`, a camera read, `instantiate` or `NavAgent.move(to:)` | the call is in the wrong phase | pointer and camera in `onUpdate`; spawning and orders in `onFixedUpdate` or `onCreate` |
| `.notFound` from `Spawn.prefab` in a project | a project has no prefab assets | copy a node of its world: `Spawn.copy(of:)` |
| Actions never fire during editor Play | the editor has the keyboard and mouse until the Game view is clicked | click the Game view; the line at its foot says who has them |
| A gamepad does nothing during editor Play | the editor sends Play the keyboard and mouse only | play the packaged world with it |
| A gate or a crate does not move when its node is written | the solver owns a body's node and writes it every tick | set the body's velocity with `RigidBody` |
| An export reads its default in `onCreate` | overrides are applied after it | read exports from `onReady` on |
| `.unavailable` from `Spawn.prefab` in a fixed step | the prefab is not resident, and only `N` may load | resolve in `onCreate` and keep the `Prefab` |
| `.unavailable` from a physics query | it ran while the physics step was running | query from a behaviour callback, not from inside the step |
| `permissionDenied` from a `UIElement` write | the HUD was written from `onFixedUpdate` | write the interface in `onUpdate` or `onCreate` |
| A button's action never runs | it was mounted with `UI.mount` (owned by nobody), or the host does not deliver `ui_event`s | mount with `Behaviour.mountUI`; deliver with `BehaviourRuntime::ui_event` |
| A behaviour stops doing anything after one error | a callback threw; the bridge disabled it | read the `"<Name>.<callback> failed"` line in the engine's log |
| The process dies with no log line | a Swift trap in game code | replace force-unwraps and unchecked indexing with `guard … throw` |
| A renamed `@Export` comes back with its default after a reload | restore is by name | claim the old key in `onMigrate` and bump `schema` |
| A reload is refused and the old code keeps running | `SchemaTooNew`, `TypeNotRegistered` or an entry refused on version | read the `ReloadReport`; keep `@Behaviour(name:)` stable |
| A reload changes nothing | two generations with one file name or one Swift module name | always build through `cy_swift_module.py` |
| `swift build` dies with `Signal 11` and `_dispatch_event_loop_drain` in the backtrace | Swift 6.4's default build system, Swift Build, crashing in its planner | build through `cy_swift_module.py`, which names `--build-system native` and retries a crash |
| `unknown 'WorkspaceStateStorage' version` | a `.build` written by a newer Swift, read by an older one | build through `cy_swift_module.py`, which discards another toolchain's state; for a bare `swift build`, delete `.build` |
| An edited authored value is ignored on Play | not saved, or the `ScriptBehaviour` field's kind does not match the Swift type (an authored `float` is `f32`, which a `Double` refuses) | save the world; match `Float`/`Double`/`Int64` to the authored kind |
| `@Component` rejects a field | a class, `String`, `Int`, or another type outside the storable set | use `Bool`, `Int64`, `Float`, `Double`, `Vec2`–`Vec4`, `Quat` or `Entity` |
| A registered behaviour or component is "not found" by name | a name passed with `withCString` to an entry that keeps the pointer | Kit uses `RetainedCString` for this; do the same in any hand-written registration |

### What is not available yet

Recorded in `bindings/swift/README.md` ("What is thinner than `swift-scripting` asks for") and the
specs; listed here so a game does not plan around them:

* **`Res<...>` in a system.** No entry reads a resource, so a system's query may name components
  only; a resource term is refused at registration.
* **Tree callbacks on a bare entity.** Only a behaviour attached to a scene node gets
  `onEnterTree` … `onExitTree`; one created on a plain entity has no tree.
* **A gamepad in the editor's Play**, and `@System`s there and in a packaged world (section 2).
* **More of the interface than five kinds.** No `.cyss` sheet or interface asset a module loads (style
  is set per element), no keyboard or gamepad navigation driven from a module (focus is set, not
  navigated), no text input field, no image upload through the ABI (the embedder uploads atlas
  pages), no world-space document. A Build click arrives only through a host that delivers
  `ui_event`s — `samples/13-rts-api`'s host is the reference.
* **`async` in game code.** `@GameActor` is declared as a global actor, but no Kit API is isolated
  to it and it has no custom executor tying it to the simulation thread; no entry is asynchronous;
  and a task still running in a retired generation after a reload is unmeasured. Do not start
  `Task`s from behaviours.
* **Arbitrary lockstep commands.** ABI 1.8's lockstep path carries one command, the group order
  (move or stop) of a session the host runs; a module cannot declare a command type of its own.
  `FixedQuat` composition, which normalises through the engine's wide square root, is not exposed
  either — a Swift `FixedQuat` is storage.
* **Split-screen cameras** (`camera_active` is the primary view only), and **cooked
  `EntityTemplate` prefabs** through `spawn_*`.
* **Windows game modules.** The pinned toolchain (`swift_pin_version` in the justfile) is installed
  and enforced on every CI leg that builds Swift — Linux x86-64 and arm64, macOS and Windows — and the
  package's `swift test` runs on all four, but a game module is built on Linux and macOS only; the
  editor's `ScriptRuntime` looks only for `libCyGame_g<N>.so`.

---

## 9. Further reading

In this tree:

- [`openspec/specs/swift-scripting/spec.md`](../../openspec/specs/swift-scripting/spec.md) — the Swift contract
- [`openspec/specs/native-abi/spec.md`](../../openspec/specs/native-abi/spec.md) — the ABI contract, reload, the gate, the Rust SDK
- [`openspec/changes/add-swift-game-api/design.md`](../../openspec/changes/add-swift-game-api/design.md) — the 1.3 entry reference: phases, determinism, ownership, errors, threads, risks
- [`bindings/swift/README.md`](../../bindings/swift/README.md) — the package, hot reload, debugging, and what is thinner than the spec
- [`src/abi/README.md`](../../src/abi/README.md) — what each ABI minor added, per-entry notes, the gate, reload
- [`tools/gen/swift/README.md`](../../tools/gen/swift/README.md) and [`tools/gen/rust/README.md`](../../tools/gen/rust/README.md) — the generators
- [`tools/abi/README.md`](../../tools/abi/README.md) — the description and why it is derived
- [`samples/13-rts-api/README.md`](../../samples/13-rts-api/README.md) — the Swift-only RTS
- [`samples/04-character/README.md`](../../samples/04-character/README.md) — the older, host-carried component style
- [`samples/05b-editor-window/README.md`](../../samples/05b-editor-window/README.md) — the Swift cube during Play
- [`editor/README.md`](../../editor/README.md) — the Swift Workspace, build and reload commands
- [The physics guide](physics.md) — the server behind `Physics.raycast`

Swift itself:

- The Swift book: <https://docs.swift.org/swift-book/>
- Swift macros: <https://docs.swift.org/swift-book/documentation/the-swift-programming-language/macros/>
- swiftly: <https://www.swift.org/install/>
