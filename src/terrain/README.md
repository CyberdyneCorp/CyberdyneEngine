# `src/terrain/` — CyberTerrain

The ground surface as a **streamed hierarchical dataset** rather than a giant mesh or a giant
heightmap. M10 section 2 (tasks 2.1 and 2.2), and `terrain` reaching **Working**.

Terrain is a **producer into `environment-fields`** and a consumer of it. It writes exactly one
standard field — `soil` — through `environment::FieldRegistry::claim()`, and it reads moisture,
wetness, snow depth, water distance, depth and flow like every other consumer. It does not own them,
and `test_producer.cpp` holds the refusal a second producer of `soil` gets.

## What is here

| file | what it carries |
|---|---|
| `include/cy/terrain/tile.h` | `TileLayout` and the replaceable coordinate scheme, `TileId`, `TerrainTile`, the sparse `TerrainStore`, the cook-time macro derivation, and the report of why a position is at the detail it is |
| `include/cy/terrain/surface.h` | The query interface: `SurfaceSource`, the required `HeightfieldSource`, the `MeshSource`, and `TerrainQuery`'s column, casts, ray and batch |
| `include/cy/terrain/material.h` | The bounded texel and the overflow report, the four frequency bands, the rules that read environment fields, painting, and the runtime virtual-texture page producer |
| `include/cy/terrain/deform.h` | The three deformation classes, the two delta channels, the overlay round trip and the bounded replication message |
| `include/cy/terrain/meshing.h` | `mesh_tile()`: the grid, the level stitch, the holes, the fallback path and the cache key |
| `include/cy/terrain/detail.h` | The tiles to draw for a camera: the hierarchy over a lattice, each coarse tile's measured error, the choice by pixels, and the sixteen index lists that join two levels |
| `include/cy/terrain/collision.h` | The collision heightfield physics takes, and the navigation surface derived from it with declared cost mappings |
| `include/cy/terrain/stack.h` | The non-destructive modifier stack, its derivation key, its declared halo and the cook that flattens it; the editor's brush modifier (raise, lower, smooth, flatten, paint, hole); an imported heightmap as a modifier |
| `include/cy/terrain/heightmap.h` | `read_heightmap()`: a cooked height grid as a borrowed view a stack can stand on, refused unless it is square and a whole number of tiles |
| `include/cy/terrain/road.h` | The smooth curve through a road's points, with its height along it: what a `RoadProfile::Roadbed` modifier follows |
| `include/cy/terrain/region.h` | An author's square region evaluated from the stack, stitched, meshed and collided: what the editor's terrain tools show |
| `include/cy/terrain/system.h` | The `soil` producer claim, the declared consumption, the cooked field-tile loader, and the one call that propagates a deformation's invalidation |
| `include/cy/terrain/cook.h` | `cy::terrain-cook`: a tile through `rendering::vg::build_geometry()`, and the surface material through the material compiler |

Source height grids enter through `tools/import/include/cy/import/heightfield.h`. That tool-time
boundary owns raw sample formats and refuses ambiguous dimensions, signedness, units or range; this
runtime module receives one versioned normalized-u16 terrain asset with explicit metre and tile
metadata.

## The seven decisions a reader should know before changing anything

**1. The query primitive is a COLUMN, not a height.** `terrain` requires the interface to answer
"including one with multiple surfaces above a point", and a `height_at()` returning one float cannot.
So `TerrainQuery::column()` writes every surface highest-first and `sample()` is spelled in terms of
it. A heightfield answers with one entry, a mesh cliff with two, an SDF cave will answer with as many
as it has. Nothing in this module is named `heightmap`, and the required representation is a
`SurfaceSource` like any other.

**2. Heights are quantised against the LAYOUT, not against the tile.** A per-tile height range is the
obvious encoding and it makes the shared edge between two tiles two different numbers. One range,
declared on the layout, makes a boundary bit-exact by construction — and it is what makes
`derive_coarse()` an exact decimation, so a level transition has no seam either.

**3. There are TWO delta channels and different callers read them.** `height_delta()` is the gameplay
surface — queries, collision and navigation. `visual_delta()` is rendering only. A single array with a
flag beside it satisfies the invalidation half of "a footprint is cheap" and fails the query half: a
gameplay query that read the array a footprint wrote would return ground half a centimetre lower where
somebody walked. `HeightDeltaSource`, the interface the query path sees, exposes only the first.

**4. Deltas live at level 0 and every level reads them.** A coarse tile's sample stands at the same
place in the world as one of the fine lattice's, so a macro query resolves its delta by walking down.
Writing the stamp into every level would cost four thirds of the memory, would make a replicated
message carry a coarse tile spanning the whole map, and would leave two answers to keep in step.

**5. Watertightness has two cases and only one of them needs a rule.** Adjacent tiles at one level
share their boundary because a tile owns 64 quads and 65 sample lines and both derive the position
from one absolute lattice index — no stitching at all. Between LEVELS the fine tile yields onto the
coarse tile's segment, and the coarse tile is never touched: a tile whose mesh depended on its
neighbours' neighbours would not be cacheable.

**6. A structural deformation is REFUSED, naming the representation it needs.** This engine has no
signed distance field; `terrain`'s own table marks it Planned. `TerrainDeltaStore::apply()` returns
`NotImplemented` and changes nothing, rather than carving a height delta and reporting a tunnel.

**7. The renderer is a separate target.** `cy::terrain` names no device, no pipeline and no material
compiler; `cy::terrain-cook` is the two calls that name the renderer —
`rendering::vg::build_geometry()` and an ordinary `rendering::material::MaterialGraph`. That split is
what makes "there SHALL NOT be a terrain-specific renderer" checkable: there is nowhere else in the
module for one to be.

## Designed for the rows that write into this one

- **PCG.** `ModifierStack` is shaped to be lowered into `procedural-content-generation` rather than to
  replace it, and it already obeys the four conditions M10's spike made binding (design.md §1.6):
  randomness is `determinism::RandomStream` keyed by stable identifiers, every modifier declares its
  reach and evaluation reads nothing outside it, an iterative modifier runs all its declared
  iterations rather than a budget, and evaluation is a pure function of the stack and the tile.
- **Foliage.** `ModifierStack::suppresses_foliage()` is the declared mapping a road's decoration layer
  answers, so suppression is a question foliage asks rather than a special case it carries.
- **Water.** Terrain reads `water-distance`, `water-depth` and `water-flow` as ordinary material rule
  inputs; it computes none of them.

## What is NOT here, and what M10's later rows owe

- **Every tile is resident.** `detail.h` chooses which level of a tile is drawn, not which is loaded.
- **No streaming binder.** `world::Channel::Terrain` exists and `cell_tile_footprint()` is the
  arithmetic a cooker and a streamer both need, but nothing yet pages terrain tiles through
  `residency::ResidencyServer` the way `environment::FieldStreaming` pages field tiles.
  `TerrainStore::note_wanted()` is the seam the streamer reports through, and `explain()` already
  distinguishes a budget refusal from a distance.
- **No signed distance field**, and therefore no runtime excavation — see decision 6.
- **No page producer on a device.** `cy::terrain-cook` authors the surface material as a graph and compiles it; binding
  the produced virtual-texture pages on a device belongs to the renderer-facing work that first
  samples them. The tiled path for a device without virtual texturing is
  [`cy/layered_surface.slang`](../rendering/layered_surface/README.md), which the RTS map's ground is drawn with.
- **No streamed cell-tile format on disk.** The import pipeline now has a versioned source
  heightfield payload, while `ModifierStack::flatten()` produces runtime tiles into a store.
  Serialising evaluated tiles into a cell's `Terrain` channel is still
  `save-and-persistence`'s encoding.

## Which tiles are drawn

`DetailMesh` builds the hierarchy over the full-detail tiles a renderer already holds. A coarse
tile is the same samples decimated, so how far it is from the full-detail surface is measured, not
assumed. `DetailSelection` picks, for one camera, the coarsest tiles within
`DetailPolicy::max_error_pixels` of it, one pixel by default. A level therefore changes while the
difference is too small to see, and there is no morph.

Neighbouring picks are one level apart at most, and the finer draws only the vertices the coarser
has along their shared edge. That needs sixteen index lists for the whole terrain and moves no
vertex. A tile with a hole has its own triangles and never meets a coarser one.

The pick covers the terrain, seen or not. Each view culls it for itself, so a hill behind the camera
casts the shadow of what would be drawn there. Collision, navigation, queries and the brush read
level 0 and never come here.

`integration.terrain_detail` welds the drawn triangles by the bits of their positions and counts the
edges left open, and measures in pixels how far the surface moves along a flight. The editor's
viewport and [`samples/10-world`](../../samples/10-world/README.md) draw this way; the RTS map, 128 m
across, does not.

## The editor's brushes

`ModifierKind::Brush` is how the editor's terrain tools (issue #29) enter the stack. A stroke is a
list of dabs, each with a position and a pressure, plus a radius, strength and falloff shared by the
stroke. A dab's weight is 1 inside `radius * (1 - falloff)`, eases smoothly to 0 at `radius`, and is
0 beyond it. So a brush writes nothing outside the union of its discs, and `test_brush.cpp` checks
that sample by sample against the stroke's own geometry. Raise and lower add or subtract
`kBrushReliefMetres * strength * weight`. Flatten blends toward `Modifier::height`, which the
editor backend reads from the ground under the stroke's first dab, as the modifiers beneath it
leave it. Smooth and erosion both run Jacobi passes, so each pass reaches one
sample. The halo is the sum of the passes of every such modifier that reaches the tile, at most 64
samples, so neighbouring tiles agree on their edge. Paint blends a layer into the bounded texel
(`paint_texel`). A hole cuts the quads whose minimum corner the footprint covers.

The editor also authors noise, erosion, craters, mounds and roads, and an imported heightmap.
`ModifierKind::Heightmap` replaces the surface beneath it, so it belongs at the bottom of a stack.
Noise without a `seed` is keyed by its place in the stack; the editor always gives one.

`evaluate_region()` is the whole authoring path. It flattens a region of tiles from the stack,
stitches their shared boundaries, and runs `mesh_tile()` and `build_collision()` on each tile. So
the triangles and hole samples it reports are the engine's own, and the joined mesh it returns is
what the hosted viewport draws. `cy::editor-backend`'s `terrain.evaluate` is its caller, and the RTS
map's cook another.

`update_region()` brings such a region up to date and evaluates only the tiles an edit changed.
`ModifierStack::evaluation_key()` hashes what one tile reads: the modifiers that reach the tile or its
halo, and of a brush only the dabs that do. A tile whose key is the same is kept. The result is the same
bytes as a whole evaluation, which `test_region_update.cpp` checks after every step of random edits. A
modifier kind that reads something new must add it to the key, or its tiles go stale.
Each `RegionTile` has the revision that made it, so a holder can copy only what is newer.

## Suites

    ctest --test-dir build/<label> -R "terrain" --output-on-failure

`terrain` is the unit suite. `terrain_authoring` (the modifier stack), `terrain_persistence` (the
overlay round trip and the replication message), `terrain_geometry` (meshing, watertightness,
collision and navigation) and `terrain_cook` (the two engine builders) are integration suites,
because each of them evaluates tens of thousands of lattice samples and the taxonomy in
`testing-and-quality` places a case that expensive in the next suite up.
