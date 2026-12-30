# Navigation authoring

A walkthrough of the editor's navigation baking tool (issue #28): what the editor does and what
the engine does, how to bake a navmesh and check it from the Navigation panel or over MCP, and
which tests prove each acceptance criterion.

**Governed by**: [`navigation`](../../openspec/specs/navigation/spec.md) and the change
[`implement-issue-28-navigation-authoring`](../../openspec/changes/implement-issue-28-navigation-authoring/proposal.md),
which also changes `editor-architecture` and `editor-viewport-and-gizmos`. The module READMEs linked
below are the detailed reference.

## Editor feature map

| Feature | Status | Where |
|---|---|---|
| Navigation | Implemented | the Navigation panel (`editor-navigation-baking`), eighteen `navigation.*` commands, the engine's `NavigationService` and the runtime overlay |

Before issue #28 the editor had no navigation tool. `Domain::NavigationBaking` now opens as a form
editor, and the navigation data drawable in the viewport is the engine's per-world overlay rather
than a debug view mode.

## Who does what

The editor is a client. It never bakes, hashes geometry, unprojects or casts rays.

| Where | What |
|---|---|
| [`src/navigation/`](../../src/navigation/README.md) | `bake_tiles`, `rebake_tiles`, tile digests, `source_fingerprint`, the `.cynavmesh` codec |
| [`src/editor_backend/`](../../src/editor_backend/README.md) | `NavigationService` (the `navigation.*` operations) and `CompositeEditorService`, which routes them beside the material and VFX operations |
| [`tools/build/`](../../tools/build/README.md) | The `navmesh` cook producer, which verifies a saved bake and puts it in the cook identity |
| [`samples/05b-editor-window/runtime/`](../../samples/05b-editor-window/README.md) | The host seam over the authored world (`nav_runtime.*`) and the overlay drawn into the frame (`nav_overlay.*`) |
| [`editor/`](../../editor/README.md) | The `navigation.*` commands, the `NavmeshService` client and the Navigation panel |

Navigation state is scene-document data. A `NavigationWorld` component carries the agent profile,
the build settings, the overlay flags and the accepted bake's identity. `NavMeshSurface`,
`NavObstacle`, `NavArea` and `NavLink` are ordinary components. Every edit, including a finished
bake, is one undoable transaction.

## Baking a navmesh in the editor

1. Start the engine and the editor on the sample project:
   `just run-editor-live --project samples/05b-editor-window/project --world worlds/city.cyworld`.
2. Open the **Navigation** tab (it sits beside Terrain in the scene-editing workspace) and press
   **Create navigation world**.
3. Under **Components**, press **Add Nav Mesh Surface** and set its bounds in the Inspector so
   they cover the ground. The terrain and the meshes inside the surface are what is baked.
4. Adjust **Agent and build settings** (radius, height, max slope, step height, cell size, tile
   size, voxeliser) and press **Apply settings**. One apply is one undo entry.
5. Press **Bake**. The progress bar counts tiles as the engine reports them. When the bake
   completes, the panel shows the tile, polygon and link counts, and the viewport draws the
   walkable polygons.
6. Move a mesh and press **Check for changes**. The badge reads *Stale* until you bake again.
   So does a terrain stroke or a painted or erased tree under a surface, and undoing it makes the bake
   current again.
7. Under **Test path**, press **Pick start** and **Pick end** and click the viewport each time.
   The engine resolves each click onto the navmesh and draws the path. Add an obstacle over the
   path to see it route around, or block it.

Undo a bake with **Edit → Undo**. The world goes back to the previous bake identity, and the runtime
reloads that bake's saved `.cynavmesh` sidecar. Undoing the first bake leaves the world unbaked in
the engine too: the runtime sends `navigation.clear`, and path, flow-field and pick queries answer
`navigation.world.unbaked` until you redo or bake again.

### What is baked, and what walks on it

A bake is made from the terrain as it is sculpted, with its holes, and from every `MeshRenderer` a surface
overlaps, except on an entity with a `RigidBody` or a `KinematicBody`, and except a model that has a skeleton:
a crate, a gate or a soldier moves, and would leave its hole behind. What is below one of those in the tree, a hat or
a load, goes with it. A character drawn by a mesh **without** a
skeleton is baked where it stands, because nothing in the world says it will walk away; its agent finds the mesh
beside it, but many in rows would shut each other in. A statue that has a skeleton stops nobody: give it a
`NavObstacle`.

Nor is what may go away: an entity that is disabled, or that has a `NavObstacle` which blocks, itself or on
something above it. The obstacle is marked on the mesh while the entity is there, and a hole baked under it would stay
when it had gone.

**What is only invisible is baked.** A model that a game shows later, or keeps to copy from, is a wall that nobody sees
where it waits. Disable it, or let it wait outside the surface's box: below the ground will do.

**Painted trees.** A bake keeps the agent's radius away from every trunk under a surface. Bushes, ferns and
grass stop nobody and are not in it. Trees painted outside every surface change nothing. Until a world's
plants have grown, a second or so after it is opened, **Bake** is refused with that reason; its saved bake is
shown when they have. A forest of 1,816 fir trees on 64 m of terrain takes 0.17 s to bake, and the same ground
without them 0.09 s.

Play mode and a packaged game load that bake, with the obstacles, links and area costs of its world, and
Swift's `NavAgent` and `Navigation` use it ([swift](swift.md#navigation)). Play runs on what was last
baked, stale or not, and refuses a mesh that is missing or damaged. A world never baked plays, and says
that nothing will find a path. Packaging refuses all of these and a stale one, by the navigation world's
number.

**While playing, obstacles come and go.** A `NavObstacle` is on the mesh while its entity is alive and enabled,
follows the entity when it moves, and is off again when the entity is destroyed or disabled. Agents on their way are
sent round one that appears across it. An obstacle takes the ground within its box and no other: the mesh is cut along
its sides, and is as it was baked again when the obstacle goes. An agent is steered by its middle, so make the
`shape.half_extents` larger than what it stands for by the agent's radius and a little, 0.6 m or more for a person. The
editor's view of the mesh does not cut it: it shows each polygon whose centre an obstacle covers as taken, whole.

A tick of 100 walking agents, each a character with a behaviour, takes 0.45 to 0.5 ms (dev profile, a busy
desktop; `openspec/changes/play-triggers-and-navigation/evidence/cost.txt`). Asking for a path costs much
more than following one, about a third of a millisecond here, so a tick only searches for a few and the
rest wait their turn, oldest first. The worst tick of 100 agents sent off together took 2.3 ms.

**An army is sent as one order**, `NavAgent.move(_:to:spacing:)`: one flow field for all of it and no path
searched ([swift](swift.md#navigation)). Its cost is the field's, paid once in the tick of the order, and it grows
with the map and not with the army.

So **a path can take more than one tick to arrive.** Asked for alone, it is there in the next. The 100 above
set off about five a tick, the last after 20 ticks, a third of a second. Until its path arrives an agent is
`.computing` and **stands still**, also when it was already walking somewhere else. One that follows
something that moves should therefore ask again when its target has moved, not every tick; asking again
while it waits keeps its turn. What decides the tick is the number of requests and the polygons searched,
never the time they take, so every run is the same.

### Sidecars belong in version control

The document records only the bake's identity; the navmesh itself is the content-addressed
`navigation/<identity>.cynavmesh` next to the project. Commit those files with the world. A clone
without them reopens with the badge reading *Sidecar missing: bake again to rebuild the navmesh*
(`navigation.bake.status` reports `sidecar_missing=true` and `engine_baked=false`), and the engine
holds no mesh for the world until someone bakes again.

A bake made on one machine is current on every other, whatever its processor or operating system. It is
known by what you made (strokes, shapes, placements, settings) and not by positions computed from it. So
commit the `.import` record beside an imported mesh too: the mesh is known by it. Undoing a stroke makes a
bake current again; painting trees and then erasing them does not, because that is one stroke more.

### What the agent's radius keeps clear of

Holes, and both sides of any step higher than the agent climbs: a wall, a crate, a
ledge. The mesh is made of cells, so the distance is rounded up to whole ones; a smaller cell lets agents nearer
to things and costs more polygons. A gap narrower than the agent and its rounding is closed.

### Choosing a voxeliser

A program bakes with Recast when it links `cy::navigation-recast` and has called
`navigation::use_recast()`; a game that only reads baked meshes does neither.

Both back ends bake multi-tile worlds whose paths cross tile seams. **Recast** voxelises each tile
with a border of `agent radius + 3` cells, so its erosion sees the ground past the tile edge and
the polygons meet the neighbour tile's. **Engine** is the engine's own voxeliser. The two give
different polygons for the same inputs; a bake records which one it used, and changing it makes
the bake stale.

### Costs are painted with volumes

Area cost is authored with `NavArea` volumes: triangles whose centroid lies inside a volume take its
area, and the volume's cost multiplies path cost across them. Painting cost directly onto
polygons with a brush is not supported. Place and resize volumes instead.

## The same session over MCP

The MCP tools are the registered commands, so an agent runs the same steps:

```text
navigation.world.create
navigation.settings.set   values="agent_radius=0.25; tile_size=8; backend=engine"
navigation.surface.add    values="bounds.min=-16, -1, -16; bounds.max=16, 4, 16"
navigation.obstacle.add   values="shape.offset=4, 0, 4; shape.radius=1"
navigation.obstacle.add   values="shape.half_extents=4.6, 3, 3.8"
navigation.overlay.set    overlays="polygons, obstacles"
navigation.bake
navigation.bake.status    refresh=true
navigation.path.query     start=[0,0,0] end=[12,0,12]
edit.undo
```

An obstacle is a cylinder, or a box when its `shape.radius` is 0. The commands set the radius to 0 when they are given
`shape.half_extents`; in the Inspector, do both.

`navigation.bake`, `navigation.path.query`, `navigation.flowfield.query` and
`navigation.point.pick` return a request id. Their answers appear in `navigation.bake.status`.

## Acceptance evidence

`python3 tools/issue28_acceptance.py` runs one set of probes per acceptance criterion. It passes
only when every probe passes:

- native cases run with `--no-skip` and must reach an assertion floor;
- a Cargo filter must run at least one test;
- a red mutation must be recorded for the criterion.

The mutations and the assertions they break are listed in the change's
[verification ledger](../../openspec/changes/implement-issue-28-navigation-authoring/verification.md).
The runner builds the probed test binaries in `build/dev` before it runs them, so a probe never
reports on a stale binary (`--no-build` skips that). `just quality-issue28-ledger` runs the runner's
own unit tests and the documentation check, and needs no build. CI enforces the rest: the `test`
job (linux-x86_64) runs `just quality-issue28-native` (the runner with `--native-only`) after
`just test-all`, whether or not that suite passed,
and the `editor` job's `cargo test` runs the Cargo probes' tests.

| Criterion | Probes |
|---|---|
| A bake equals `build_tile`, tile by tile | `integration.editor_backend_navigation`, `integration.editor_window_navigation` |
| The overlay covers the walkable polygons | `integration.editor_window_navigation` (CPU canvas, no device) |
| An obstacle blocks a path and removing it restores it | `integration.editor_backend_navigation`, the MCP wire test |
| Undo, redo and MCP parity | `cy-editor-mcp`, `cy-editor-services` and `cy-editor-shell` tests |
| A stale bake is detected | `integration.editor_backend_navigation`, `integration.editor_window_navigation` |
| OpenSpec and docs | `openspec validate --strict`, `issue28_acceptance.py --check-docs` |

## What is not built yet

- Navigation data is not a debug view mode. The overlay is a per-world toggle drawn on top of the
  lit frame, without a depth test.
- The Inspector edits the Nav* components undoably but has no MCP equivalent of its own. Agents use
  the `navigation.*.set` commands.
- Cost painting with a brush. Costs come from `NavArea` volumes only.
- The asset cook does not declare a `navmesh` node for a world with a `NavigationWorld` on its own: a
  project's build graph names the node by hand. Packaging a world made in the editor carries its mesh
  without one.
