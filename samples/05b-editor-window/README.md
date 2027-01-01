# `samples/05b-editor-window` — the artefact a person drives

> **The editor opens, and somebody uses it.** M5.5 task 4.1; **M7 tasks 5b.1 to 5b.7**.
>
> ```
> just run-editor-window                 # run it
> just run-editor-window --hold          # ... and leave the window open at the end
> just run-editor-window --shot docs/design/images/editor-viewport-engine-frame.png
> ```
>
> CTest entry: `smoke.editor_window`. Needs a display; **skips loudly** where there is none.
>
> On macOS, use the native Metal runtime and IOSurface editor transport documented in the
> [building guide](../../docs/guides/building.md#macos-building-and-running-the-metal-editor).

![The editor's viewport showing the engine's rendered world, with a transform gizmo on the selected
object](../../docs/design/images/editor-viewport-engine-frame.png)

**That picture is M7's exit criterion.** The 3D world in the viewport is the ENGINE's — rendered by
`cy::sample::first_light::Renderer` through the render graph on a Vulkan device, in another process,
and imported by the editor as a dma-buf without a copy. The transform gizmo on the selected box is
the engine's too: its handles come from `cy::render::build_gizmo_layout`, the engine draws exactly
those handles into the frame and publishes exactly those handles to the editor, and the editor
hit-tests what it was sent. Until M7 the viewport showed a magenta test pattern from a fixture in
the editor's own Cargo workspace.

## A still view holds still

Temporal anti-aliasing moves the camera by part of a pixel each frame and averages the frames. A frame
that drops that average shows the movement, so a viewport that dropped it on every frame shook.
`runtime/frame_history.h` decides, once a frame and after everything is known, whether a frame starts
afresh. It does after an edit to a light, a material, a tint, the terrain or the painted plants, when an
object comes or goes or starts or stops being animated, when global illumination is turned on or off,
when the view goes through another camera, and when the camera turns by more than half a degree or goes
more than 4 metres in one frame. It does not when objects or the camera move otherwise, or when a
character plays: motion vectors follow those. A quicker turn moves the picture by enough to hide the
anti-aliasing's movement, and with the average kept it left ghosts of near objects on the grass behind
them.

The volumetric fog keeps an average of its own through most of that. It is of places in the world and looks for changes of
the light itself, so only another camera, a step of more than 4 metres or an explicit cut ends it.

Water is drawn without the average: waves run through each other, and foam and ripples blur in it.

Anything new the frame is shaded with has to be signed (`AuthoredFrame::sign_shading`) before
`capture`. The views of the global illumination are drawn afresh on every frame.

## Previewing an authored Ocean

Create an Ocean in the Hierarchy or open the [pier scene](runtime/tests/ocean.cyworld).
The native viewport builds the moving CyberWater surface from the enabled actor.
Changing clarity, scattering, sea level or wind updates the surface and resets temporal
history. Disabling or removing the Ocean skips the water stage.

The single-sample viewport snapshots colour and depth after opaque geometry and sky,
then draws water in HDR before transparency and tone mapping. Planar reflections use
clipped rigid geometry with ambient-lit base colours and a sky approximation. The editor
uses authored wind and instantaneous breaking. Game weather, persistent foam, cloud
shadows and aerial volumes are outside this preview.

See the [matched Metal captures](../../openspec/changes/preview-authored-ocean/evidence/README.md)
and the `smoke.editor_ocean` device test.

## Authoring an empty scene with an FBX or a glTF

Open or create a `.cyworld` in the editor. Drop an FBX, a `.gltf` or a `.glb` from Finder or the file
manager into the editor window. The external import stages the model and its companion textures in the
project, cooks the mesh, its materials and their textures, and adds its mesh instance to the open world. Select the instance in the hierarchy or viewport,
use the Move, Rotate, and Scale gizmo modes, then save the world. The runtime reads the same world
transactions and shows the cooked geometry with its full node transform on the next frame.
For a new empty world, the editor sends the current unsaved world when import first adds component
declarations. The runtime can therefore resolve the new mesh and material fields immediately;
subsequent transforms continue through the ordinary transaction stream.

An import of a model that is already on screen is taken up within a second: `take_up_imports` looks at the
cooked files of what is resident, and reads the materials, textures and geometry an import has replaced. A
skinned mesh keeps its old geometry until the world is opened again.
The runtime counts the nodes such a snapshot adds and removes with the ones transactions create and
delete, so its `world` report line still says how many entities the editor made; `smoke.authoring`
reads that line, and `editor_window_one_world` holds the count.

The authored viewport uses `FrameAssembly` and `FrameRecorder` on Metal or Vulkan. It reads `.cyprim`
sources and imported cooked mesh identities, uses mesh section material assignments, and derives
picking and camera framing from the transformed mesh bounds. An empty world starts with no fixture
boxes. Missing cooked assets are reported by identity. Embedded and external FBX base-colour images
are cooked as texture sub-assets and resolved through the material's stable asset identity. Metal
binds the cooked texture in the frame's sampled texture table. The editor preview adds neutral fill
light so the material remains legible in a scene without authored lighting.

| Blender reference | Engine Metal capture |
| --- | --- |
| ![The source FBX in Blender](../../docs/design/images/editor-fbx-blender-reference.png) | ![The imported FBX rendered by the engine with its cooked base-colour texture](../../docs/design/images/editor-imported-fbx-textured-metal.png) |

Both images use the same tree FBX from issue #13. The engine image is a device capture of a scene
containing only that object; Blender uses separate studio lighting and a slightly closer camera.
The bark pattern and mesh silhouette agree. FBX image UVs are converted to the renderer's top-origin
coordinates, and Metal transfers BC7 textures using compressed-block row strides.

The [live editor capture](../../docs/design/images/editor-live-textured-fbx-metal.png) shows the
same imported tree selected in an authored world, with its mesh and material identities visible in
the Inspector and the engine's Metal viewport showing the cooked texture.

The [MCP import capture](../../docs/design/images/editor-mcp-import-reopened-metal.png) shows the
tree after MCP placement and Move, Rotate, and Scale, followed by saving and reopening the world.
The [live MCP capture before saving](../../docs/design/images/editor-mcp-live-fbx-before-save-metal.png)
shows the textured tree and its edited transform while the on-disk world was still the empty
`cyworld 1` file. That scripted session placed the FBX twice, once automatically after external
import and once through an explicit MCP `asset.import` call.

The pixel regressions are `smoke.editor_authored_frame_metal` and `render.pipeline_metal` on
macOS, and `smoke.editor_authored_frame_vulkan` on Linux. Both authored-frame suites build from
`runtime/tests/test_authored_frame.cpp`. They cover empty-to-mesh rendering, transforms, lights,
shadows, and material graph previews. `render.pipeline_metal` covers substitution of a material
texture in the engine's forward frame.
The authored-frame suite checks the selected RHI backend before making pixel assertions. If Metal
or Vulkan is unavailable and the RHI falls back to `null`, it prints the selection reason and runs
only its compiler and command-recording checks; a green result on that host is not native pixel
verification.

Because nodes without a mesh draw nothing, `smoke.editor_window` opens
`project/worlds/city-blocks.cyworld`. It holds the same Pillar, Crate, and Marker as
`worlds/city.cyworld`, each drawn as a tinted `assets/primitives/Box.cyprim`. `city.cyworld` stays
transform-only, and its viewport is black. The serialization and editor tests pin its bytes and
identities. `integration.editor_window_selftest` fails if the smoke world contains a node the
viewport cannot draw (issue #18).

`smoke.editor_window_mcp` checks the same viewport through MCP instead of synthesised input.
`mcp_window.py` starts the editor with `--mcp` and reads `editor:window?panel=viewport`, so a
person can keep using the display while it runs. Its MCP client bounds each reply wait, including
an absent or incomplete JSON line; `test_mcp_window.py` checks these timeout cases without a
display. It requires four things:
- With no runtime, the viewport shows the editor's own sunken fill.
- An empty world shows the engine's exact black frame, not that fill.
- `city-blocks.cyworld` shows colour.
- `scene.translate` changes the panel, and `edit.undo` restores it.
Run with `--world worlds/city.cyworld`, it fails at the colour check, as it did before this fix.

`mcp_physics.py` drives the physics tools (#29) the same way: it selects and frames a hinged door
and fails unless the runtime reports frames carrying the engine-drawn joint gizmo, then plays,
pauses and turns on the physics layers, and fails unless they change the paused frame. With
`--shots docs/design/images` it writes `editor-physics-joint-gizmo.png` and
`editor-physics-layers.png`.
`smoke.editor_window` remains the test of real keyboard and pointer input to the editor.

`play_input_window.py` (`smoke.editor_window_play_input`) is the one that plays: it clicks the Game view of
`samples/17-authored-world/playable`, walks and turns with synthesised input, and fails if a key or the cursor
stays held after Escape, Pause, Stop or a killed engine. Where Xephyr is installed it types into a nested X
server, leaves the desktop's own keyboard alone, and runs with the monitor off. Without it, a dark screen skips
the test: the editor hardly paints there.

![The Game view after a walk and a turn of the mouse](../../docs/design/images/editor-play-input.png)

## Gameplay graphs during Play (#29)

A node with a `ScriptGraph` component runs the project `.cyscript` its `graph` field names during
Play. `runtime/graph_runtime.cpp` compiles each graph once when Play starts, after the audio has named
the project's cues, attaches every such node to its graph's shared program
(`cy::game_backend::GraphBehaviours`), and ticks the graph system after the Swift behaviours. A graph
that does not compile, or plays a cue the project lacks, refuses Play with the node and the reason;
the Play detail counts the graph instances. The editor raises events on a node's graphs
(`script.event.raise`) and reads back each instance and every cue (`script.state.get`).

`project/game/CommandedUnit.swift` is the Swift twin of the editor's unit-command graph: on its
order, move to the target, then play `unit.arrived` where it stopped. `smoke.editor_graph_equivalence`
(`runtime/tests/test_graph_equivalence.cpp`) runs both through this runtime's glue and requires the
same position on every tick and the same cue on the same tick. It is declared wherever a Swift
toolchain is, Linux included.

The Play debugger and hot reload (#84) run here too. In a Debug or Development build Play attaches
the graph debugger when it starts. When a graph stops at a breakpoint or a step, `GraphRuntime`
pauses the `PlaySession` and Play's audio, so the whole simulation tick waits; continuing or stepping
finishes the held tick and resumes the session, and resuming Play from the editor continues the
graph. `script.reload` recompiles a graph Play runs and swaps it in at the next tick, keeping each
entity's variables. `integration.editor_window_graph_debugger`
(`runtime/tests/test_graph_debugger_runtime.cpp`) holds both without a device or a Swift toolchain.

## Animation preview (#29)

The editor's Animation panel previews pose graphs on a character the engine evaluates and this
runtime draws. `main.cpp` builds `cy::editor::AnimationPreview` (a twelve-joint mannequin with `idle`,
`walk`, `run` and `wave`), binds it with `MaterialService::set_animation`, advances a playing preview
by each frame's time, and hands `AuthoredFrame::set_skinned_preview` the character's mesh and the
skinning matrices the engine computed. The frame skins it in one `SkinnedScene` dispatch and draws it
through the skinned pipelines with a shadow, standing at the world origin. Only a Vulkan frame has
skinned pipelines (issue #76 ran them nowhere else), so on Metal the runtime offers no preview and
`animation.preview.set` is refused by name. `smoke.editor_authored_frame_vulkan`, "authored native frame
draws the animation preview the engine posed", draws it, scrubs it and takes it away, and photographs
it when `CY_ANIMATION_VIEWPORT_SHOT` names a directory.

`python3 samples/05b-editor-window/animation_window.py` runs both ends at once over MCP on
`project/worlds/animation-preview.cyworld` (a ground and an empty node at the character's hips to frame
it by): it authors the locomotion graph with its footsteps, scrubs the walk and reads the viewport,
previews the state machine before and after lengthening a transition, plays and stops. It needs a
display and a Vulkan device, and exits 3 without them. `--shots <directory>` keeps the captures.

Driving it found a defect in this runtime. The editor service takes one request at a time per backend
(`MaterialService::submit` refuses a second while one is pending), and the editor keeps one request in
flight per kind — material, VFX, audio, scripts, animation — so two kinds routed to one backend in one
frame are two requests at once. The runtime ignored the refusal of the second, the request was never
answered, and that kind of request stalled for the rest of the session (here: the VFX catalogue, so the
animation preview's state was never polled again). `runtime/service_queue.h` keeps a refused request and
submits it, in arrival order, once the service has answered what it held; a request refused for any
other reason is answered as failed. `unit.editor_window_runtime`, "a request the service is too busy
for waits its turn instead of being dropped", is the regression case.

### A project's own character, and its events in Play (#112's gaps)

`runtime/animation_assets.h` (`ProjectAnimationAssets`) reads the project's cooked records,
`<project>/.cy/cooked/<id>.cyasset`, for the preview's character and for the bake: `main.cpp` hands it
to `AnimationPreview::set_source` and to the `AnimationRigBaker` it binds with
`MaterialService::set_animation_baker`. So `animation.character.set` previews a model the project
imported, drawn with its own skin, and `animation.bake` cooks a graph for it into
`.cy/cooked/animation/<graph name>/`. `smoke.editor_authored_frame_vulkan`, "authored native frame draws
an imported character the engine posed", draws an FBX-imported character read back that way.

`runtime/play_animation.h` (`PlayAnimation`) is Play's animation. `cy::game-backend-animation`'s
`AuthoredAnimation`, which a packaged world plays with too, loads every baked rig through the asset system
and `AnimationLibrary`, registers each with an `AnimationSystem` over the Play world under its graph's name,
and gives the Swift behaviours ABI 1.7's animation backend (`ScriptRuntime::bind_animation`). `AuthoredFrame`
draws each animated node as it is posed (`runtime/skinned_characters.h`). Each fixed tick runs the behaviours'
fixed step, one animation tick, then their `onUpdate` (`ScriptRuntime::frame`) with the events since the last. A
rig that does not load is skipped and named on stderr. `project/game/AnimatedHero.swift` attaches to the `hero`
rig and records the events it is given; `smoke.editor_animation_events` checks that the events placed
on the timeline arrive in its `onUpdate` on the ticks their times fall in, and
`integration.editor_window_play_animation` checks the same through the ABI backend without Swift.

## Material Graph cube

Open `project/worlds/material-graph.cyworld` to see a Plane, a Cube, a directional light,
and a Camera. The Cube's `MeshRenderer.material` references
`project/materials/copper_clay.cygraph`, which the engine authored from the four-node
`copper_clay.cymatcanvas` source: a `float3` `albedo` parameter feeds Diffuse, a scalar
one feeds Diffuse weight and Output opacity, and Diffuse feeds Output surface. Select **Graph Cube**, switch to **Material
Graph**, and click **Open graph** to see and edit those nodes and links. **Validate** and
**Compile** send the visible graph to the engine material service. **Save .cygraph** asks
the engine to validate and write the canonical graph; the editor then saves that graph
and its editable canvas source in `project/materials/`.

Editing a valid colour in the opened graph previews it on the Cube in the hosted viewport
without saving. A rejected or unsupported edit keeps the last valid viewport colour and shows a
material diagnostic. Object colour overrides that differ from the saved graph default remain in
control. **Save .cygraph** persists the graph and editable canvas; graph previews alone do not.
The hosted Metal compiled-material path evaluates a graph's `vertex_offset` on the selected mesh
and uses the same generated function for its shadow pass. The Metal image test compares a constant
offset against moving the same mesh on the CPU. The authored scene frame also accepts an optional
time value for deterministic vertex-animation previews; without it, the frame uses elapsed time.
Its temporal test compares two frames of a time-driven displacement (`4 * time`) with the same mesh
translated on the CPU across a 0.2-second step, checking both the final image and the prepass
motion texture, which must match to the texel. The offset is linear rather than a sine because a
GPU's `sin` is approximate while `4 * 0.2` is exact in single precision on every device. The
material animation delta retains that full step so its previous-position evaluation matches the
previous visible frame. Motion readback is enabled only
for that inspection; ordinary editor frames do not allocate or copy it. The pixel comparison
requires a native device.

The cube's **Material: copper_clay** Inspector section exposes `albedo` as an object
override. Changing it updates that cube in the authored viewport and saves with the
scene. **Sync graph properties** in the Inspector adds newly declared graph parameters
to objects using the graph. Save the scene separately after editing object values.
The authored scene renderer maps a Diffuse graph of one constant or `float3` parameter colour to its
standard material path. It compiles every other opaque graph and lights it as the standard material is
lit: specular and roughness, metal, emission, images, object overrides and tint. The graph is reloaded
on subsequent frames. A graph that moves its vertices also gets its own visible, depth, and shadow
vertex programs, so its shadow moves with it. Custom `float` through `float4` interpolants can pass from the vertex
graph to the surface graph. The scene mesh currently supplies position, normal, and UV0. A typed
`wind` field node samples a deterministic image published by the Engine WeatherSystem; the image
is bound once per frame and its origin is converted from the camera's world position before the
material reads it. Other environment fields, vertex colour, and UV1 still receive a named refusal.
The field image is republished when the viewport camera moves outside the preview region.
The editor preview uses a clear-weather wind around the viewed scene until a weather component is
authored in the world. To regenerate a canonical graph outside the editor, run `cy_material author
project/materials/copper_clay.cymatcanvas --graph project/materials/copper_clay.cygraph` from this
sample directory.

![A painted diffuse, an image, a copper and a glow, each a material graph](../../docs/design/images/editor-surface-graphs.png)

Objects whose graphs are the same text share one compile. On Linux an edited graph compiles beside the
frame, about a second and a half for one that moves no vertex, and the object keeps its last look until
then; the graphs of the world a session opens with are compiled before its first frame. On macOS a
compile holds the frame.

**A material that cannot be drawn costs its own object.** The object is drawn in magenta, the rest of the
world as authored, and the runtime's log names the object, the material and the reason. That is what a
broken graph, a missing image, and a cut-out, see-through or light-transmitting graph get. (An imported material can be all three.) A build
without Slang (`CY_SHADER_SLANG=OFF`) draws a graph of one constant colour and reports every other.
`smoke.editor_surface_materials` compares each kind of graph with the imported material that says the
same; `CY_SURFACE_SHOTS=<directory>` keeps its pictures.

The preview checks the compiled vertex source and its scene bindings before replacing the current
graph. An unsupported environment field is refused immediately, and the last valid preview remains
in the viewport.

The [live scene capture](../../docs/design/images/editor-material-graph-scene-metal.png)
shows the graph-colored Cube and its shadow on the Plane. The
[node capture](../../docs/design/images/editor-material-graph-nodes-metal.png) shows the
reopened four-node source and a successful engine compile.

## Vertex graph sine sway

Open `project/worlds/issue15-sway.cyworld` to see the **Sine Sway Cube** above a shadow receiver.
Its material is `project/materials/issue15_sway.cygraph`, authored by the Engine from the adjacent
`issue15_sway.cymatcanvas`. In the Material Graph panel, select the cube, open its graph, and choose
the **Vertex** stage. The Time node feeds Sin, which scales an upward offset into Vertex Output;
the Surface stage supplies the cube's diffuse colour. The authored scene reads Engine time for
the offset and uses the graph's vertex function for visible, depth, and shadow passes.

Launch the live editor with `just run-editor-live --project samples/05b-editor-window/project
--world worlds/issue15-sway.cyworld`. The committed graph and world also cook through
`cy_material cook samples/05b-editor-window/project <artefact-dir> --world
worlds/issue15-sway.cyworld`. The `committed sine sway material cooks and renders in its authored
scene` test compiles that exact graph and submits the saved scene on the null renderer. The native
pixel comparison with CPU displaced geometry remains a separate acceptance check. The hosted
material mesh has a second native check: it previews a timed sine offset at two Engine times and
compares each image with the same mesh moved on the CPU. With no world open, the Material Graph
panel's live Preview targets the first-light material mesh; with this world open, it targets the
authored scene.

On a host with a working Metal or Vulkan device, a desktop display, and Pillow installed in the
Python environment, capture the live scene through the editor's MCP resource with:

```sh
python3 samples/05b-editor-window/mcp_window.py \
  --world worlds/issue15-sway.cyworld \
  --capture docs/design/images/issue15-sine-sway-mcp-preview.png
```

The capture command waits for a coloured Engine viewport, then saves the whole editor window. A
neutral or black viewport fails without writing an image. The command launches the editor and
runtime and does not synthesize mouse or keyboard input. A runtime that exits before opening its
viewport sockets fails promptly and its process and log are closed. The native image tests still
compare geometry, shadow, and motion against CPU-displaced references.


## VFX graph draft

`project/effects/issue15_two_emitters.cyvfxdoc` is an editable VFX draft with separate CPU and GPU
emitters, Spawn and Initialise stage graph layouts, a typed system parameter, a bounded event
channel, particle attributes for position, lifetime, size, colour and emission, and a `texture`
data-interface binding on each emitter. The draft was
saved, read, undone, and redone through the editor's MCP commands. The engine reader and compiler
load this exact file in `unit.editor_backend`; they validate both execution paths and produce a
two-emitter cook. `integration.vfx` also plays the exact cooked document and checks CPU execution,
GPU-preferred fallback on a device-free world, and publication of both emitters' particles.
The `committed_two_emitter_sample_can_be_authored_through_mcp_commands` wire test also rebuilds
its declarations and both stage graphs from an empty project through MCP, then compares the saved
graph facts with this file. Constant nodes accept one to four finite components separated by
spaces, such as `0 0 0` for position and `1 0.45 0.12 0.9` for colour.
In the VFX Graph panel, **Load preview** cooks the open draft and starts an isolated engine
simulation. Play, Pause, Restart, Scrub, and Apply speed control that simulation. The panel reports
live and per-emitter particle counts, recent spawn/kill counts, pool usage and shortfall, event
traffic and overflow, CPU fallbacks, and up to 32 attributes from the first live particle. Editing
the exposed `speed` parameter updates the running effect without cooking again.
The graph panel now submits an engine compile when a stage node, connection, folded parameter, or
other compiler-relevant declaration changes. Moving nodes on the canvas and changing the value of
an exposed live parameter do not request another cook. **Compile VFX** remains available to retry
or inspect the current graph explicitly; **Load preview** loads the edited draft into the running
effect after a graph change.
The hosted runtime also publishes the simulation's sprite particles through the engine's
transparent frame pass. The authored Metal viewport test compares the same empty world before and
after loading and stepping this exact draft, and checks that the VFX renderer draws live particles.
It also compares the resulting 640×360 frame with the committed
[Metal reference](runtime/tests/references/issue15_two_emitters_metal.png). Regenerate that image
through `CY_RENDER_UPDATE_GOLDEN=1 ctest --test-dir build/dev -R '^smoke\.editor_authored_frame_metal$'`;
the regeneration run fails by design so the new image must be inspected and committed separately.
The same preview can be driven through MCP: call `vfx.preview.load` with the `.cyvfxdoc` source,
wait for `vfx.preview.status` to report `pending = false`, call `vfx.preview.control` with
`action = play`, then call `vfx.preview.step` with `seconds = 0.033333333` for each frame. The
`viewport:` resource returns the rendered image. `vfx.preview.parameter.set` accepts a `Vec4`
value and a lane count, and `vfx.preview.status` reports the engine's bounded counters and sampled
attributes. The image below was captured from the live editor's MCP `viewport:` resource after
15 steps of this draft in the spinning-cube world; the small orange sprite above the cube is the
engine VFX preview.

![Engine VFX preview captured through MCP](../../docs/design/images/issue15-vfx-mcp-preview.png)

The Vulkan `render.vfx` suite contains a visible-versus-empty image check for this sample; on a
machine without a Vulkan device it reports a skip.

`project/effects/issue15_scoped_speed.cyvfxdoc` is a second two-emitter sample with independent
`calm.speed` and `smoke.speed` defaults. A scene effect entity can reference it through
`scene.vfx-effect.create`; the generated Inspector exposes each declared override. During Play,
the sample `VfxSpeed` Swift behaviour sets and reads `calm.speed` on its own effect entity through
ABI 1.4. `smoke.speed` and another scene entity retain their defaults. The
`smoke.editor_script_runtime` test runs that Swift module against the Engine scene runtime.

For a visible scene while inspecting the VFX Graph tab, launch the editor with
`just run-editor-live --project samples/05b-editor-window/project --world worlds/spinning-cube.cyworld`.
The default `worlds/city.cyworld` is an authoring fixture with transforms but no mesh assets, so its
viewport appears black. The MCP `viewport:` resource captures the engine's rendered scene image;
it does not capture the graph panel. `--agent-scope operator` is needed for MCP writes under
`effects/`, because the narrower `author` scope permits writes only under `game/`.

## Navigation overlay and baked navmesh sidecar

Issue #28. The runtime serves the editor's `navigation.*` requests (bake, status, incremental
update, path and flow-field queries, navmesh picking, overlay flags) beside the material and VFX
requests. It binds one `CompositeEditorService` that routes `material.`, `vfx.` and `preview.` to
`MaterialService` and `navigation.` to `NavigationService`. Service events are drained every frame,
up to 32 per frame, so a bake's per-tile PROGRESS events reach the editor as they happen, and a
large bake is spread over several frames instead of stalling one. The engine does every bake,
rebake, query and pick. The runtime only supplies the authored world, through
`runtime/nav_runtime.{h,cpp}`:

- **Geometry.** World-space triangles come from `MeshRenderer` nodes. Both `.cyprim` and cooked
  meshes load, as they do for the frame. A mesh contributes to every navigation world that has an
  including `NavMeshSurface` overlapping the mesh's world bounds.
- **Components.** `NavigationWorld`, `NavMeshSurface`, `NavArea`, `NavObstacle` and `NavLink` are
  read by name from the document. `nav_runtime.h` lists their fields. Surface and area bounds and
  link endpoints are node-local. An obstacle's centre is the node's world translation plus
  `shape.offset`, so the transform gizmo moves it.
- **Sidecar.** A finished bake is saved as `<project>/navigation/<bake identity>.cynavmesh`, a
  16-digit hex name. The file is content-addressed and is never rewritten. The world document
  records the identity on `NavigationWorld.bake_identity`. When that field changes, for example on
  undo, the runtime asks the service to reload that sidecar, and the overlay redraws from it. When
  the field goes back to zero (the first bake undone) the runtime sends `navigation.clear`, so the
  undone mesh stops answering queries. Commit `project/navigation/*.cynavmesh` with the world: the
  document names the bake but the sidecar is the bake, and a clone without it reports the sidecar
  missing until the world is baked again.
- **Live edits.** A document change reaches the runtime as a transaction or a synced snapshot. When
  it touches a Nav* component, or a mesh inside a surface, the runtime sends `navigation.update` in
  process for the union of the old and new bounds. The service rebuilds the tiles under that
  region that the surfaces still cover, removes those they no longer cover, and re-applies
  obstacles and links without a rebuild; after a stale restore or a height-range change it rebakes
  the whole surface region instead, so the mesh always equals a fresh bake. A request the service
  refuses at submit is kept and retried on the next frame. The next frame shows the result.
- **Picking.** `navigation.point.pick` resolves a pixel against the view that the named frame was
  rendered with. The runtime keeps the last 64 frames. The pixel is in the rendered frame's pixels.

**The overlay** (`runtime/nav_overlay.{h,cpp}`) is drawn by the engine into the published frame
for every navigation world that has an accepted bake and a non-zero overlay flag. It is a
`NavDebugSink` that rasterises onto the frame's CPU canvas with the frame's own view:

- walkable polygons, filled with the colour of their *effective* area, so obstacle-marked polygons
  show;
- tile borders, off-mesh links and obstacle footprints;
- the editor's last test path and, when one was requested, flow-field arrows.

A polygon partly behind the camera (a tile-sized polygon seen from close to the ground) is clipped
at the near plane rather than dropped. `draw_frame_overlays` draws it through
`draw_editor_navigation` in `nav_runtime.h`, the call the image test on the test map drives.

The overlay is drawn under the markers and the gizmo. Like the gizmo, it is not depth tested: it is
drawn on top of the lit frame. It is a per-world toggle, not a debug view mode, and game-camera
frames never carry it.

`integration.editor_window_navigation` covers all of this without a device, using
`runtime/tests/data/nav_test_map.cyworld`. Its cases check that:

- the overlay's covered pixels match the projected walkable polygons;
- the frame's overlay call over the baked test map covers its polygons in their area colours
  (ground, mud and the pillar's carved footprint);
- a polygon partly behind the camera is clipped at the near plane;
- the per-world toggle works;
- the runtime bake equals `build_tile` tile by tile;
- moving a mesh makes the bake stale and moving it back clears it;
- an area edit rebuilds only its tile;
- navmesh picking reports a hit and a miss;
- an undone bake reloads its sidecar, and undoing the first bake leaves the engine unbaked;
- a NavObstacle added to the document blocks the path and removing it restores it;
- shrinking the surface leaves the mesh equal to a fresh bake;
- the per-frame drain forwards each PROGRESS event.

### Baking the navmesh in the editor

1. `just run-editor-live --project samples/05b-editor-window/project --world worlds/city.cyworld`.
2. In the **Navigation** tab, press **Create navigation world**, then **Add Nav Mesh Surface**, and
   set the surface's bounds in the Inspector to cover the ground.
3. Press **Bake**. The engine bakes tile by tile, saves `project/navigation/<identity>.cynavmesh`,
   and draws the walkable polygons into the viewport frame.
4. Move a mesh inside the surface: the runtime rebuilds only the tiles under it and the overlay
   follows. **Check for changes** reports the recorded bake as stale.
5. **Pick start** and **Pick end**, each followed by a viewport click, draw a test path.

The same steps run over MCP with the `navigation.*` tools; see
[`docs/guides/navigation.md`](../../docs/guides/navigation.md).

## Volumetric fog

Create > Volumetric Fog and Create > Fog Volume, or `scene.create-fog` and `scene.create-fog-volume` over MCP.
`runtime/authored_fog.h` lists the fields of both components.

- **`VolumetricFog`**, one to a world: how far one sees, the height it is densest below and how it thins above, its
  colour, how much it scatters forward, how far it is drawn, its quality, and a switch for every fog in the world.
- **`FogVolume`**, any number: a box, sphere, cylinder or cone. The gizmo moves and turns it, and its scale is its size
  in metres. The viewport outlines each. A frame takes the sixteen nearest in view.
- **Drifting mist.** `noise_strength` above zero, on either, gathers the fog into banks `noise_scale_metres` wide that the
  wind carries at `noise_speed` times its own speed. It is the world's [wind](#wind). The banks move by the time the frame is drawn at, as the grass
  does, so they stop with a paused packaged game and go on in the viewport while Play is paused. An older world's fog gets
  the three fields when Create > Volumetric Fog selects it.
- **One picture.** The viewport, Play and a packaged game read the components from the world on every frame. A world
  without them is the frame it was.
- **Point and spot lights glow in it.** The eight spots that matter most have shadows in the fog, as they have on
  surfaces, and so have the point lights that [cast shadows](#point-light-shadows); the others shine through walls there. A lamp as bright as a real one shows only in a
  world whose [exposure](#exposure) is set for it.
- **It takes the light that surfaces throw back**, in a world whose "Global Illumination" node lights its surfaces: red
  before a red wall, dark in a room without a lamp. A wall keeps light in to about the spacing of the grid that it is
  read from, 4096 points over the whole world, so a thin wall in a large world leaks. A world without the node, or
  in mode `none`, `baked` or `probe`, has the flat ambient light in its fog, as it has on its surfaces.
- **Not in the fog**: the authored ocean and particles.

`smoke.editor_volumetric_fog` and `smoke.editor_fog_bounce` draw it, and with `CY_EDITOR_FOG_CAPTURE=<path>` keeps the pictures.

## Lakes and pools

Create > Lake and Create > Pool, or `scene.create-lake` over MCP. Any number of them, each at its own height, drawn with the ocean's
water shading and rippled by the world's [wind](#wind). `runtime/authored_lakes.h` lists the fields, and the
[water guide](../../docs/guides/water.md) says how to use them. A world without one draws the same bytes as before.

`unit.editor_water_settings` and `smoke.editor_ocean` hold them.

## Rivers

The terrain panel's **Rivers** tool, Create > River, or `scene.create-river` over MCP. A river is a line of points with a level, a width, a
depth and a speed each. `runtime/authored_rivers.cpp` makes its course of them with `cy::water`'s `RiverNetwork`: it never runs uphill,
runs faster where it is narrow, shallow or steep, and joins the lakes and the ocean that it meets. `terrain.river.carve` cuts its bed.
The [water guide](../../docs/guides/water.md#rivers) says how to use them. A world without one draws the same bytes as before.

`unit.editor_water_settings` and `smoke.editor_ocean` hold them.

## Under water

A camera in a lake, a river or an ocean whose `underwater_view` is on sees the world from in it. `runtime/under_water.cpp` says which
water that is and how much of the picture begins there, without a device, and `runtime/under_water_pass.cpp` draws it after the waters:
the water over the whole picture, then the surface's mesh from below. Where the whole picture is under water the surface is not drawn from
above. The [water guide](../../docs/guides/water.md#under-water) says what it has and has not. A camera in no water has none of its passes.

`unit.editor_water_settings` and `smoke.editor_ocean` hold it.

## Wind

Create > Wind, or `scene.create-wind` over MCP. One to a world, and everything that a wind moves follows it.
`runtime/authored_wind.h` lists the fields: `direction_degrees`, where it blows to (0 along +x, 90 along +z), `speed_mps`
from 0 to 50, and `gustiness` from 0 to 1. A world without one has the light breeze it always had, 3 m/s, and draws the
same bytes.

- **Trees and grass** bend with it, gusts and all. At 0 they stand still.
- **Mist** is carried as far as the wind has blown, and **clouds** turn with it, faster the harder it blows: twice as fast for
  four times the wind.
- **The ocean** takes its waves from it, in place of the `Ocean`'s own `wind_speed_mps` and `wind_direction_degrees`, which count
  only in a world without a `Wind`. Gusts do not reach it, and a swell stays the `Ocean`'s.
- **Material graphs with a wind input** read a field that blows as the `Wind` does. Without one it is the 10 m/s it was.
- **Nothing jumps when it changes**, in the inspector or in a game. Plants and mist have the new wind in a few seconds; the sea that
  was goes down while the new one comes up, in four. A picture of a moment, as a capture draws it, has it at once.
- **A game changes it** by showing one `Wind` and hiding another, `SceneTree.setVisible` in Swift: the first that is shown is the
  world's.
- **Particles do not follow it.** An effect has no wind input here: what its graph calls the wind field is a name with no
  data behind it.

`unit.editor_wind_settings`, `smoke.editor_foliage` and `smoke.editor_ocean` hold it.

## Exposure

Create > Exposure, or `scene.create-exposure` over MCP, for a world that is not daylit. `runtime/authored_exposure.h` lists
the fields. Without one the picture is set for daylight, at EV 15.74, as it always was.

- **Manual**: `ev100` is what a light meter says at ISO 100. 15 is a sunny noon, 7 a lit room, 4 a street at night. One less
  is twice as bright.
- **Automatic**: metered from the picture, between `min_ev100` and `max_ev100`, and followed at so many stops a second or
  faster. `compensation_stops` above 0 shows it brighter than metered. It follows the world's clock and not the frames a
  machine manages, so a capture repeats; it lands at once where the view is of another place. The very first frame is
  drawn at `ev100`.
- **`sky_stops`, when it is not noon outside.** The sky's own light is a clear noon's, whatever the lights are. This makes the
  ambient light, the drawn sky, and what the fog and the sea take from them darker, by so many stops. Leave it at 0 in
  daylight, also for a lit room with noon in its window: a lower `ev100` is all that needs. Lower it for dusk and night, by about as
  much as `ev100` is below 15.74. The dusk world of [`samples/17-authored-world`](../17-authored-world/README.md) is at EV 3.7, twelve
  stops down, with `sky_stops` -12. With 0 its lamps would stand under a white sky.
- **The Editor view has a flat light of its own**, which would drown a street lamp. In a world with an exposure and a light
  it is off, and the view is the game's.
- **Not scaled by it**: particles, whose brightness is authored as it is. The GI's and lightmaps' debug views keep `ev100`.

[`samples/17-authored-world`](../17-authored-world/README.md)'s dusk world has one, with lamps of 600 to 9000 candela.
`smoke.editor_exposure` draws it, and `CY_EXPOSURE_SHOTS=<directory>` keeps the pictures.

## The sun's shadows

The first directional light with `casts_shadow` has one shadow map of the whole world and, where that is not fine enough, up to
four finer ones about the camera. How sharp a shadow is depends on how far from the camera it falls and not on how large the world
is: a texel is 7 mm within 8 metres, and twice that for each doubling of the distance, up to what one map of the world gives. It is
the same in the viewport, Play and a packaged game, for terrain, objects, characters, compiled materials, plants, grass and fog.

- **Shadows stand still** while the camera moves, turns and goes nearer or farther, and one map gives way to the next over a
  band. A zoom by the lens moves an edge by about a texel each time the field of view has narrowed by a twelfth or so.
- **What is out of the picture casts into it**, and what comes into the picture changes no shadow that was there.
- The finest map begins 8 metres from the camera where the camera is no higher than the world's highest object. From above
  that it begins farther off, so what is far away is sharper too. Below it, and past 64 metres, a shadow is as sharp as one map
  of the world gives.
- A world of up to some ten metres has one map, and 16 MiB for it. Larger ones take 63 MiB.
- **A map holds what is seen of it**: a caster is left out where all its shadow falls on places that read another map, or is under
  a texel or a pixel, and a mesh of many triangles is drawn with fewer where a texel hides the difference. A test draws
  everything in every map with `AuthoredFrame::cast_everything`, to have the same picture.
- A packaged game says on leaving how it was: `world sun  cascades=3 texel=0.0074 world_texel=0.0462 bytes=66060288 device_ms=0.128`.

`smoke.editor_sun_shadows` measures them, and with `CY_SUN_SHADOW_SHOTS=<directory>` keeps the pictures.

## Bloom

Create > Bloom, or `scene.create-bloom` over MCP, for lamps, flames and bright metal that glow. `runtime/authored_bloom.h` lists the
fields, and the [fog guide](../../docs/guides/volumetric-fog.md#the-glow-of-a-lamp) says how to set them. A world without one draws
the picture it always drew, byte for byte.

- **`threshold_stops` counts from the picture's white**, and follows the exposure, manual or automatic. An automatic exposure is
  metered without the glow.
- **The glow has a history of its own**, so a small lamp's does not pulse while the camera moves. It is dropped when the view is of
  another place, nothing of it stays when the lamp is gone, and a lamp that appears glows at once.
- **What does not glow**: selection outlines, interfaces, the grid and handles, and the GI's and lightmaps' debug views.
- The number fields have ranges: the inspector stops at them, and `scene.set-field` refuses a number outside.

`smoke.editor_bloom` draws it. `CY_BLOOM_SHOTS=<directory>` keeps the pictures, and `CY_BLOOM_COST=1` prints what it costs.

## World effects

Ambient occlusion and contact shadows: Create menu, or `scene.create-ambient-occlusion` and `scene.create-contact-shadows` over MCP.
The [guide](../../docs/guides/world-effects.md) says what they do and cost. The code is [`samples/effects`](../effects), one library
for the viewport, Play and packaged games; `AuthoredEffects` is what the frame calls.

- What the scene's shaders read of them takes a free slot of the frame's texture table, only while the world has them. A world whose
  materials fill the table does not get the effect.
- The number fields have ranges, as the bloom's.

Decals: Create menu, or `scene.create-decal` over MCP with `image`, `at` and `size`. The object's transform is the box it paints.
`asset.assign` puts an imported texture on one, as it does a material on a mesh.

- The viewport marks each and outlines the selected one's box; a click on the mark selects it. A decal whose image cannot be read is
  not drawn, and is named on the error output: `material: 'Stain' cannot be drawn with ...`.
- In Play, a behaviour's `decal_spawn` finds its material by the name of a `Decal` of the world (`src/game_backend/play`).

Colour grading: Create menu, or `scene.create-colour-grading`. Its `look` is a `.cygrade` or `.cube` file of the project, which the
viewport reads again when it is saved. One that cannot be read is named like a decal's image.

Upscaling: Create menu, or `scene.create-upscaling`. The scene is drawn at `scale` of each side and rebuilt; `runtime/authored_frame.h`
has both extents (`scene_width` and `scene_height`). The global illumination and the sea are made for the smaller one.

Depth of field and motion blur: `DepthOfField` and `MotionBlur` on the object of a `Camera`, from the Create menu's Camera Effect, or
`scene.add-depth-of-field` and `scene.add-motion-blur` with an optional `entity`. `AuthoredFrame::see_as` says whose picture it is: the
Game view's camera has them, the view the world is edited in has not.

`smoke.editor_effects` draws them, and with `CY_EFFECT_SHOTS=<directory>` keeps the pictures.

## Spot light shadows

A spot light with `casts_shadow` throws the shadow of what stands in its light: on the ground, the terrain, plants, grass,
objects, posed characters and compiled materials, with fog or without. It is the same in the viewport, Play and a packaged
game.

- **Eight in a picture.** The eight casting spots that matter most get a map of 512 texels each. Any other shines through
  what stands in its way, and is named on the error output once: `light: 'Lamp 4' casts no shadow: a frame has shadow maps
  for 8 spot lights`.
- **A map covers the whole cone**, so a narrow cone or a near lamp gives the finer shadow: the edge is about three texels
  wide, 3 cm under a lamp 5 m up with a half angle of 0.5.
- **Nothing is kept from one frame to the next**, except in a world that has shadowed point lights.
- A world with no casting spot draws no map and is the picture it was. With one, a world's materials have 122 texture
  slots; one that needs more is refused with `spot shadow slot conflicts with a material`.

`smoke.editor_spot_shadows` measures them, and with `CY_SPOT_SHADOW_SHOTS=<directory>` keeps the pictures.

## Point light shadows

A point light with `casts_shadow` and a size, `source_width` in metres, throws shadows all round it, from and on what a
spot's are, and in the fog.

- **A light added from the menus has a size**, 0.1 m, and casts; `scene.create-light` takes a `size`. One from before has none and shines through everything, as it did,
  until it is given one: "Light size" in the Inspector, or `scene.set-light-size`. An older world is the picture it was.
- **Thirty-two at once.** Each has six maps, 512 texels wide for the eight lamps that matter most and 256 for the others. With
  more, those that matter most have them, a lamp keeps its own until another matters 1.3 times as much, and the change
  fades over half a second. A lamp left without is named on the error output once.
- **Maps are kept.** A map is drawn again only when its lamp, or something in it, has changed. Plants in the wind have
  theirs drawn in turns, eight a frame. Terrain that is sculpted and files that are imported again count as changed. In a
  world with such lamps the spots' maps are kept too.
- **What is nearer the lamp than 10 cm casts nothing**: a lantern's own glass.
- Within 5 cm of a corner between two walls a lamp may be up to 0.4 darker than it is: half a texel of its map.

`smoke.editor_spot_shadows` measures them too (`test_editor_lamp_shadows.cpp`).

## Soft shadow edges

A light with a size, `source_width`, throws shadows that are sharp where they begin and softer the farther they fall
(`pipeline/soft_shadows.h`): a sun's size is in degrees across the sky, a spot's and a point light's in metres.

- **A sun or a spot without a size is drawn as it was.** The menus give a new sun 0.5 degrees, the real one's.
- **There is no noise in them** and nothing for a temporal filter to settle; an edge stands still under a moving camera.
- **How wide.** Up to 22 texels of the map each way: about half a metre in all for a sun, a sixteenth of a lamp's tile.
- **How it is found.** `ShadowBlocks` keeps the texel nearest the light of every 16 by 16, a pass after the maps; the
  filter asks it what is in the way, and reads the map only where something is.
- **A world without a light that has a size draws with programs that are without all of this**, at the cost it had. Each
  lighting pipeline has the two (`pipeline::kUnsizedLights`), so the first start with a new driver takes about a second longer.
- `ShadowBlocks` takes texture slots that nothing else has in the frame. In a world that leaves none, lamps throw no shadow,
  the sun's edges stay hard and the error output says so.
- The fog's beams have the edges they had.

`smoke.editor_spot_shadows` holds the edges against rays traced to every part of the light
(`test_editor_soft_shadows.cpp`).

## See-through models

An imported material that is blended or transmits light is drawn after everything solid, the farthest object first
(`runtime/authored_glass.cpp`; the pipelines are `src/rendering/model_surface`). What the importer carries is in
[importing models](../../docs/guides/importing-models.md#windows-bottles-and-leaves).

- **It is lit as the rest**: sun, lamps and their shadows, bounced light, fog, exposure and bloom, and it reflects the sky.
- **It can be picked and has its outline.** The bounced light goes through it, unless it is more than half opaque.
- **Nothing of it runs in a world without one.** `AuthoredFrame::glass_device_ms` is its pass's time.
- Vulkan only. Elsewhere such a material is solid.

`smoke.editor_spot_shadows` measures it (`test_editor_glass.cpp`), and `smoke.gltf_textures` compares the packaged game with
the viewport.

## Global illumination views and volumes

Issue #35. The runtime serves `illumination.report` and draws the GI's views through
`runtime/gi_runtime.{h,cpp}`. The engine's `IlluminationPreview` (`src/editor_backend`) lights the
open world with CyberGI; the runtime only reads the document into it:

- **Components.** `GiSettings` (one per world), `GiVolume` (the node's transform is the box: its
  translation the centre, its scale the size, so the transform gizmo places and sizes it),
  `GiObject` (a class override) and `GiEmission` (a per-material emitter rule).
  `authored_gi_world.h`, which a packaged game reads them with too, lists every field. A `MeshRenderer` is an object; with a `RigidBody` or `KinematicBody` it moves.
- **The Lit view, lit by the device GI.** A world whose `GiSettings` mode admits the dynamic GI is
  lit by the engine's `gi_gpu::GpuGiFrame` over the preview's system (`AuthoredFrame::
  set_global_illumination`; `main.cpp`'s `prepare_gi` advances the GI one frame from the camera
  first), the GI's sky the frame's own ambient. A world without the node is the frame it was.
- **Views.** The viewport's view mode travels on the gizmo intent (`GizmoIntent::debug_view`). Any
  of the nineteen `gi/debug_views.h` views is drawn by the device in the same frame
  (`AuthoredFrame::set_device_gi_view`, `gi_gpu::GpuGiDebugView`) at the frame's resolution with
  automatic exposure; on a device that cannot run the GI (anything but Vulkan, today) it is drawn on
  the processor at a quarter of the resolution and composited the same way. `Lit` leaves the frame
  byte-identical.
- **Staleness.** A document edit marks the GI stale; the next view or report rebuilds it when the
  geometry changed and applies it in place otherwise (settings, volumes, classes, emitter rules,
  the sky).
- **Play.** ABI 1.9 is bound over the same GI (`ScriptRuntime::bind_illumination`): a project's
  Swift behaviours tune the GI the viewport is lit by; Stop applies the document's again.

`editor_window_illumination` reads `tests/data/gi_test_room.cyworld` and checks each part;
`smoke.editor_authored_frame_vulkan`'s device GI case lights the room's Lit view on the device,
applies the document's quality in place, draws every view and times the frames.
`CY_GI_VIEWPORT_SHOT=<dir>` on the authored-frame smoke writes the six host views of
`docs/design/images/editor-gi-viewport.png` and the device frames of
`docs/design/images/editor-gi-live.png` (`tools/docs/compose_gi_live.py` lays them out).

## Objects below others

A node's stored `Transform` is its own, under its parent, while the world is edited, in Play and in a
package. Play writes each simulated node back that way. Anything here that needs a place in the world asks
`ser::world_transform_of`, or `ser::world_transforms` for every node, which compose the parents as the
engine's scene tree does.

## Swift cube during Play

Open `project/worlds/spinning-cube.cyworld` for a self-contained Plane, tinted cube, light, and
Camera. `project/game/SpinCube.swift` registers the `SpinCube` behaviour; the cube's
`ScriptBehaviour.class` field attaches it to that node. Run **Project → Build**, wait for the Swift
module build to finish, then press Play. The behaviour rotates the cube 45 degrees per second
around local Z on fixed ticks. Pause holds its angle; Stop restores the saved identity rotation.
Select the cube and click the arrow beside `ScriptBehaviour.class` in the Inspector to open
`SpinCube.swift` in the editor's Swift Workspace.
The cube's `degreesPerSecond` property appears below `ScriptBehaviour.class` in the Inspector.
Changing it writes an authored per-object value to the world; save the scene and press Play again
to apply that speed to the Swift behaviour. The sample starts at 45 degrees per second.
The [export Inspector capture](../../docs/design/images/editor-script-export-inspector.png)
shows the authored value beside its Swift declaration. For another behaviour, declare a matching
field on its authored `ScriptBehaviour` component with the same name and value kind as the Swift
`@Export` property; the hosted runtime applies authored scalar and text fields on Play.
The workspace colors Swift syntax and the sample's `Package.swift` gives SourceKit-LSP the
`CyberdyneKit` dependency for diagnostics. Save edited source, then choose **Build**. A successful
build automatically reloads the running Play session. **Reload Module** can also reapply the latest
successful build explicitly. The reload status reports success or a reason for refusal. Stop and
Play again also loads the newest successful build.
The Swift source list shows project scripts and hides SwiftPM's `.build` checkout and generated
package files. The code area grows with the Swift Workspace panel while keeping diagnostics below it.
The runtime refuses Play with a specific message if the scene names a script but no built module
exists, and the editor posts whatever reason Play was refused for as a notification. Play sounds the world through the runtime's audio server: the project's mixer, every
autoplaying `cy::audio::AudioSource`, and Swift's `Audio.play`. The Play detail names the sources and
the backend (`miniaudio`, or `null` where no output device opened). `--audio simulated` mixes on a
device's thread with no sound card, which is how the window tests run, and `--audio off`
on the null backend. See `editor/README.md`, "The audio tools".
Stop older sample runtimes when switching projects: each active host continues rendering even
without an attached editor and can delay the visible viewport on the same GPU.

The same cube sits beside the imported tree in the live issue #13 demo at
`/tmp/cy-editor-scene-view-demo/worlds/main.cyworld`. The source FBX and cooked assets remain in
that local project. Captures show the [authored cube beside the tree](../../docs/design/images/editor-spincube-tree-edit-metal.png)
and [the cube rotated by its Swift behaviour](../../docs/design/images/editor-spincube-tree-playing-metal.png).
`smoke.editor_script_runtime` runs the built Swift module against an authored cube and checks
rotation, Pause, and exact restoration on Stop.

## Why this artefact exists

M5 closed on a scripted session, and `implement-m5b-operable/proposal.md` says plainly why that was
not enough: *"A Python script driving command objects does not exercise docking or keyboard-first
operation through the entry points a user would use."* This is the artefact that does.

Two processes and a real X11 session:

| | |
|---|---|
| `cy_editor_window_runtime` | **the engine.** M3's scene and renderer on a real Vulkan device, publishing over the viewport transport (`src/backends/viewport/`) and answering the editor's gizmo intents and transactions over the editor bridge (`src/runtime/editor_bridge/`). Until M7 this was `cy-viewport-publisher`, a fixture in the editor's Cargo workspace that cleared an image to a colour and moved a white bar. |
| `cyberdyne-editor` | the editor, with a window, opened on `project/` and attached to that runtime with `--host`. |
| `window.py` | this driver, which operates that window through **XTEST**: synthesised key presses and pointer drags delivered to the X server rather than to the application. |

Nothing here is a test hook. The editor cannot tell this driver from a hand on a keyboard, which is
exactly the property M5's artefact could not have.

## What it does, act by act

| Act | What is driven | What is asserted |
|---|---|---|
| 1 · open | the window maps and the transport connects | the viewport's pixels are **saturated**, which the editor's own charcoal chrome never is — so those pixels came out of another process's GPU allocation. The outliner draws the three entities `project/worlds/city.cyworld` declares. The journal is empty. |
| 2 · author | `Ctrl+Shift+N` three times, then a click on an outliner row | three journal records, three more outliner rows, and a selection |
| 2b · pause | the runtime is stopped by `SIGSTOP` for 1.5 s, then resumed | the viewport says the runtime has stopped producing frames while it is stopped, and is **live again** once it resumes — the band over the image goes away |
| 3 · manipulate | the toolbar's **Move**, then a pointer drag **from the handle the engine published** | the engine answered with a layout; the X arrow it *drew* is within a handful of pixels of where the layout *says* it is; the drag commits exactly one transaction; the object **moves in the engine's world**, read out of the engine's own next answer; and the undo puts it back to within a pixel |
| 4 · undo | `Ctrl+Z`, `Ctrl+Shift+Z`, then `Ctrl+P`, typing, `Escape` | the outliner loses a row and gets it back; the journal stays at three records, which is what an append-only record of *commits* should do; the palette **covers the viewport** — a charcoal surface over another process's saturated frame, which is a colour question with an unambiguous answer — and `Escape` uncovers it |
| 5 · save | `Ctrl+S` | the journal goes from three records to zero — `file.save` discards it only after the write. Then a **second, headless editor** opens the same document over the same journal and is offered no recovery. |

## How a window is observed

Three observables, and none of them is "it did not crash".

1. **The journal.** `--journal <dir>` makes every committed transaction a length-prefixed record in
   `<document>.cyjournal`, appended and flushed on commit. This driver parses that file itself
   rather than asking the editor, because an observable the editor computed would only be the editor
   agreeing with itself.
2. **The outliner's rows.** Undo and redo do not touch the journal, correctly. So they are observed
   where a person observes them — by counting the bands the outliner draws. A count of drawn rows
   rather than a reading of text: it needs no font, no interface scale and no locale.
3. **The viewport's pixels.** `editor-visual-language` requires the chrome to be dark and neutral.
   The publisher's frame is not. "The viewport region is saturated" is therefore a claim no
   toolkit-drawn approximation could satisfy, and it is task 2.1 photographed rather than asserted.

## Every wait is a deadline

There is not one `sleep` in this driver that stands in for a result. A window answers a key press
when its next frame runs, and on a loaded machine that is not a fixed number of milliseconds. Two
agents on this milestone reported exactly that shape of flake in their own suites, so:

* `until(predicate, seconds)` is the only wait;
* focus is **waited for and re-asserted** against `_NET_ACTIVE_WINDOW` before anything is typed —
  a synthesised key press goes wherever the server thinks focus is, and assuming it is here is both
  a wrong result and a rude one;
* every load-bearing key press goes through `press_for`, which re-sends it **only while nothing
  has changed** — never on a timer. An X server drops nothing, but a window that is not yet
  focused or has not run a frame can miss a press, and a driver that pressed `Ctrl+Z` twice because
  the first press was merely *slow* would undo two things and report a wrong result rather than a
  flake. The three `Ctrl+Shift+N` presses are counted, and the final journal count is asserted to be
  exactly three, so a doubled press fails loudly instead of being absorbed;
* the outliner is polled from **its own rectangle** rather than from a full window capture, because
  a full 1600×950 read per poll is most of what such a loop costs — which is how a deadline that is
  generous in seconds becomes a deadline of four attempts on a machine that is also running a
  compiler.

Verified: four consecutive green runs with six CPU-saturating processes alongside.

**It takes the keyboard while it runs.** The driver activates the editor's window and types into it,
so on a desktop session it will pull focus for the twenty seconds it lasts. `smoke.editor_window` is
declared `RUN_SERIAL` for the same reason — two of these at once would type into each other.

## The act that did not close, and how it closed

At M5.5 and again at M6 this artefact reported, on every run:

> `GAP   the gizmo drag — the drag committed nothing`

and **returned 0**. Two separate defects, and the second is the worse one.

The drag itself failed because every piece of the path existed and no two of them were joined.
`cy_editor_viewport::layout` hit-tested a published layout, `cy_editor_protocol` carried
`GizmoIntent` and `GizmoGeometry`, `cy_editor_services::gizmo` encoded the intent and decoded the
answer — and nothing in `src/` produced a layout, so there was no handle at any coordinate. M6's
artefact then dragged from a hard-coded (47 %, 38 %) of the window, hoping one was there.

M7 closed it end to end:

* `src/servers/render/gizmo.{h,cpp}` produces the geometry — screen-constant, in the frame's own
  pixels, in the editor's encoding;
* `samples/05b-editor-window/runtime/` draws exactly those handles into the frame it publishes and
  answers the intent with exactly those handles, rescaled into the viewport's pixels;
* `cy_editor_services::RuntimeMirror` asks once a frame, refuses an answer for a frame nobody asked
  about, and forwards what the document commits and undoes so the engine's world keeps up;
* this driver reads the published layout out of `--layout <file>` and aims the drag at the **X
  arrow**, then checks that where it aimed and where the arrow is drawn are the same place.

And the second defect — a run that reported a gap and passed — is fixed where it belongs: in
`samples/harness/artefact.py`, whose `Report.exit_code` is **derived** from the recorded gaps. No
later artefact can repeat it without deleting that module. M7 tasks 5b.4 and 5b.5.

### And how it re-opened, found at M11.c

From 38e86ed the run reported `GAP the gizmo drag … committed nothing` again, and this time the
editor was not at fault. That change put the open-document strip under the toolbar and moved the
viewport's panel down 29 px, to (301, 120)–(1236, 661) in the 1600×950 window. `viewport_rect`
still held M7's proportions, so the drag was aimed 29 px above the X arrow and the editor correctly
treated the press as the start of a selection. Instrumenting the shell showed it directly: the
press arrived at viewport pixel (517, 267) and the published X arrow was at (516, 296).

The mapping check this README describes above should have caught it and could not: when
`handle_in_window` found no arrow colour near the mapped point it returned the mapped point, and
the drift check compared that point with itself. It now returns `None`, the act fails naming the
mapping, and `integration.editor_window_selftest` (`window.py --selftest`, no display needed) holds
both halves — a handle drawn where the mapping puts it is found, one drawn 29 px away is refused, and
`viewport_rect` puts the panel where the dock draws it.

Two more defects stood behind that one, and the corrected mapping exposed both:

* **The "selection by pointer" act was clicking a button.** It clicked a fixed 14.8 % down the
  window, which after 38e86ed is the outliner's "Create Empty Entity" button, and reported success
  without looking. The drag then moved the fourth entity that click created, and the undo check —
  which counts outliner rows against the count act 2 took — failed with "9 to 10 rows". `act_select`
  now aims at the first entity row it can see and requires the click to have selected it and
  changed nothing: same journal, same row count, and the row wearing the selection fill.
* **The runtime wedged on a busy disk.** It rewrote `--layout` on every published layout, and the
  rename over the previous file made ext4 flush the new one first — 0.14 to 0.55 s per rename on the
  render thread, measured under strace while other builds held the disk at 60 % full I/O pressure.
  The heartbeat stopped, the editor declared the runtime wedged, and no frame with a gizmo in it
  reached the window. `runtime/layout_file.{h,cpp}` now writes only when the geometry changed, and
  `integration.editor_window_layout_file` holds it.

### Why a wedged runtime stayed wedged, found at M11.c's eleventh close

That fix removed one cause of a heartbeat gap and left the editor unable to recover from any of
them. `smoke.editor_window` still failed two runs in twenty-five on a quiet host, in act 3, with
"nothing is drawn in the X arrow's colour"; the capture showed a viewport captioned "the runtime
is running but has stopped producing frames" over an image taken before the selection, while the
runtime's own report said it had gone on publishing at its usual rate to the end.

The Linux `ViewportLink::begin_frame` read `liveness()` first and, on `Wedged`, returned the
retained image without calling into the session. But `ViewportSession::poll` — reached only
through `acquire` — is the one thing that sees the heartbeat move and turns the link live again,
so after one gap of `HEARTBEAT_PATIENCE` (500 ms) the viewport never looked at the runtime again.
`begin_frame` now polls before it reads liveness, every frame. Act 2b is the regression: it stops
the runtime for longer than that patience, requires the viewport to say so, and requires it to be
live again after the runtime resumes. Without the fix it fails every run.

## The keyboard, and what M6 concluded about it

M6 recorded that *"XTEST does not deliver synthesised key events in this X session"*, reproduced it
with a small python-xlib program, and planned around it. **That conclusion was wrong.**

It is the screensaver. A locked or blanked session holds an active keyboard *and* pointer grab, so
every synthesised event goes to the locker instead of the application — while the windows underneath
keep rendering, so a screenshot still comes back and everything looks fine. Measured here:
`grab_keyboard` on the root window answers `AlreadyGrabbed` while `cinnamon-screensaver` is active
and `Success` a second after `--deactivate`, and key events start arriving at the editor in the same
second. The symptom is intermittent by nature — it depends on how long the machine has been idle —
which is exactly why it was diagnosed as a property of XTEST.

So `window.py` now does two things it did not: it calls `wake_the_display()` before it drives
anything, and it *checks* with `keyboard_arrives()` rather than assuming. Where keys genuinely do
not arrive, the acts that need them report **not evaluated** — not passed and not failed
(`delivery-roadmap`, and `harness.artefact.Report.not_evaluated`) — and the pointer drives the rest,
including the drag, the selection and the toolbar's Undo, Redo and Save.

## Task 4.4 — the built editor against the reference imagery, and which one is right

`editor-visual-language` requires that *"a reference that no longer reflects the intended language
SHALL be replaced rather than left to decay"*, and that where a reference and the specification
disagree the specification wins. Here is every difference between
[`editor-window-m5b.png`](../../docs/design/images/editor-window-m5b.png) and the two references,
with a verdict.

| | reference | built | which is right |
|---|---|---|---|
| **Header mark** | `CYBERDYNE · ARTIFICIAL INTELLIGENCE`, large, far left | the CyberEngine horizontal lockup, small | **the implementation.** The product is CyberEngine and Cyberdyne is the publisher (task 1.5b). The references brand the publisher as the product, which is one of the four things `docs/design/editor-visual-language.md` already records as wrong. **The references should be replaced.** |
| **Header centre** | `DesertFrontier - RTSGame` | `worlds/city.cyworld · Scene · No runtime`, then a `no-runtime` pill | **the implementation.** Whether a runtime is attached is load-bearing from M5.5 onward and belongs where the eye already goes. |
| **Console tabs** | Output Log · Message Log · **Blueprint Log** | Console · Profiler · Problems | **the implementation.** "Blueprint" is another engine's product vocabulary — task 1.8's first item — and `cy-editor-interface`'s vocabulary gate rejects it. **The references should be replaced.** |
| **Performance overlay** | top-left, FPS / Frame / Draw / GPU / Mem | **bottom-left**, `Frame 0.00 ms` and the transport's counters | **the reference**, on position: `docs/design/editor-visual-language.md`'s own region table says "The performance overlay sits top-left". The implementation puts it bottom-left. The *content* is the implementation's — announced / skipped / timed out / wrong generation is what there is to say about a frame at M5.5 — but the corner should move. |
| **Orientation widget** | top-right, three axes, no rings, no boxes | top-right, three axes, no rings, no boxes | **they agree.** |
| **Toolbar** | icons: select mode, play, build, transform, snapping, viewport options | text: Move · Rotate · Scale · Universal, then Undo · Redo · Save | **the reference**, and the implementation is *thinner* rather than wrong: play, snapping and the viewport options are registered commands reachable from the menus and the palette, and are not in the toolbar. |
| **Outliner** | per-row visibility toggles at the right edge | none | **the implementation.** `NodeState` has no visibility field, and a toggle that did nothing would be worse than none. The specification's own scenario ("a reference does not gate a milestone") covers this. |
| **Inspector** | Transform · Unit · AI · Abilities · Rendering, with X red / Y green / Z blue vector fields | "The selection carries no described components" | **the implementation.** The inspector is generated from reflection and writes no rows by hand; with an empty schema and no runtime, nothing is described and saying so is the requirement rather than a shortfall. |
| **Selection** | a thin gold outline on the object in the viewport | a gold row in the outliner; no outline in the viewport | **correct by architecture, and it needs an engine.** The outline is drawn by the renderer, not by the editor — `editor-viewport-and-gizmos` forbids a second renderer — and there is no engine world to outline. |
| **Content browser** | rendered thumbnails per asset | a flat tile per item | **the reference**; thumbnail rendering is not built. Thinner, not wrong. |
| **Left tool rail** (adventure reference) | a vertical rail of mode-level tools | none | **the reference**; not built. |
| **Window controls** | drawn into the header | the system's own decorations | **the implementation** on this platform; the specification does not require client-side decorations, and drawing our own on X11 would cost more than it says. |

Two consequences follow, and only one of them is in this change:

* **What is right here is recorded here.** Three rows above say the references are wrong and why —
  the publisher branded as the product, another engine's vocabulary in the console, and a header that
  says nothing about the runtime.
* **The references themselves are not replaced in this change, and `docs/design/editor-visual-language.md`
  is not edited to point at the two new images.** That document and those reference files are not
  this change's to edit. Whoever owns them should: add
  `docs/design/images/editor-window-m5b.png` and `agent-authoring-m5b.png` to the document as
  *"what was actually built at M5.5"*, fold the three verdicts above into the four-things-not-to-copy
  section, and move the performance overlay to the top-left corner in `cy-editor-shell`.

## Two defects observed while driving it

* **Notification toasts cover the panel beneath them**, and their widths are ragged. Corrected after
  M5.5's gate looked: an earlier draft of this section reported that toasts overlap *each other* and
  that the text of both is unreadable, and that is not what happens — `notify.rs` stacks them in a
  vertical `Ui` with `add_space`, and the artefact's own captures show them stacked and individually
  legible. What they do is sit over the Console panel with right-aligned edges of differing width.
  Smaller than the original claim, and left here in its corrected form rather than deleted, because a
  defect report that overstates sends the next reader hunting for something that was never there.
  Visible in `build/<dir>/editor-window/shots/06-palette.png`.
* **Fixed at M7: the frame's age was measured on the wrong clock.** Every viewport in M5.5's and
  M6's screenshots carried *"The runtime has not produced a frame for 1788285426327 ms; this image
  is stale"* over an image that was arriving sixty times a second. That number is the Unix epoch in
  milliseconds: `panels::viewport::monotonic_micros` read `SystemTime::now()` while a frame's
  `produced_micros` comes from the runtime's `CLOCK_MONOTONIC`. The advisory
  `editor-viewport-and-gizmos` requires — "the editor SHALL surface when it is viewing a stale or
  degraded stream" — was therefore on permanently, which is the same as being off.
  `a_frames_age_is_measured_on_the_clock_the_announcement_carries` is the regression.
* **Fixed at M5.5's successor: the window draws the runtime's frames and the viewport model never learns that any arrived.**
  Clicking in the viewport says *"No frame has arrived yet, so there is nothing on screen to have
  clicked"* while the overlay a few centimetres away reads `announced 1016 · skipped 0`. It is not a
  wrong message, it is a missing edge: `cy-editor-shell::viewport_link` composites the imported
  texture and calls `session.set_view_state(...)`, but nothing ever pushes a
  `PresentedFrame` into `cy_editor_viewport::Viewport`'s stream — the shell calls `Viewport::pump`
  nowhere. So `Viewport::pick` returns `None`, `interaction_view()` falls back to the editor's own
  requested state rather than the state the frame was rendered with, and the published gizmo layout
  has nothing to arrive on. Everything downstream of "what frame is on screen" is dark while the
  screen is full of frames. `ViewportSession` already implements `Transport`, so the fix is one
  `viewport.pump(&mut session, now)` per frame in `ViewportLink::begin_frame`.

Neither is in this artefact's files.

## What is in this directory

| | |
|---|---|
| `window.py` | the artefact |
| `animation_window.py` | the animation panel's preview (#29) against the real runtime, over MCP |
| `runtime/` | **the engine on the far end of the transport.** M3's scene and renderer, the viewport publisher, the editor bridge, the gizmo geometry, the CPU compositor that draws it into the frame, and — since M8.a — the editor's own world. Since issue #28 also the navigation seam (`nav_runtime.*`) and the navmesh overlay (`nav_overlay.*`); since issue #35 the GI views and volumes (`gi_runtime.*`), over the world's GI that a packaged game shares (`authored_gi_world.*`), and the authored-component readers they share with navigation (`authored_components.*`) |
| `one_world.py` | the M8.a probe: it speaks the editor's protocol to the runtime, creates an object, asks where the gizmo is and picks it there |
| `project/` | a project with a world in it — three entities in `worlds/city.cyworld`, written by the engine's own authoring schema. Copied into the work directory on every run, so a run never edits it |
| `CMakeLists.txt` | the CTest entry, and why the runtime is declared before the `CY_BUILD_TESTS` guard |

## One world — what M8.a changed here

The three bullets this section used to hold were the three things the runtime could not do, and all
three were the same thing: it held its own scene rather than the editor's world. It holds the world
now.

    cy_editor_window_runtime --project samples/05b-editor-window/project \
                             --world worlds/city.cyworld --host /tmp/c.sock

`runtime/world_view.h` opens **the same `.cyworld` the editor opens** through
`cy::scene::serialization::read_world`, and the file's nodes are written into the scene's object
slots every frame. So:

* **An identity names a node, not the next unused object.** `runtime/session.h`, whose own header
  called itself a stand-in, is gone. A node's identity is derived here the way `cy_editor_core::ids`
  derives it — an FNV-1a-128 of the document's asset path and the node's ordinal — so the object the
  editor selects is the object the gizmo lands on, and an identity from another document names
  nothing rather than something.
* **A create creates and a scale scales.** The editor's operation stream is applied by
  `cy::scene::serialization::apply_transaction`, and the field identifiers in it are the ones the
  world file's own `type` section declared. There is no gizmo-mode guess left.
* **A pick is answered.** `WorldView::publish` writes a `GpuInstance` and a `DrawItem` per drawn
  object out of the same placement the frame was drawn from, and `runtime/pick_wire.cpp` decodes the
  editor's `PickRequest` and encodes the answer `cy::render::pick_ray` produced.

`one_world.py` drives all three against a running runtime over the editor's own protocol, and is
the measurement rather than the assertion:

```
editor-window-runtime: world     4 node(s) presented, 0 overflowed the 64 slots; 1 transaction(s), 2 field(s) applied, 1 created, 0 deleted
editor-window-runtime: same-frame 1 change(s) measured, worst 0 frame(s) and 1338 us from commit to the frame that carried it
editor-window-runtime: picking   2 answered, 1 candidate(s) reported
  gizmo_centre: (320.0, 180.0)
  candidates: [('0d583fb848ef21ba', 11.03)]
```

`0d583fb848ef21ba` is the low half of `NodeId::in_document(DocumentId::of_asset(
"worlds/city.cyworld"), 4)` — the fourth node of that document, which is the one the driver created
and which the runtime had never heard of when it started.

## What the runtime is still a stand-in for

* **The frame reaches the shared image through host memory.** The engine renders on the RHI's device
  and the publisher owns its own, so the frame is read back and uploaded — 106 µs a frame at
  1280x720, measured. `src/backends/viewport/README.md` says what would remove it.
