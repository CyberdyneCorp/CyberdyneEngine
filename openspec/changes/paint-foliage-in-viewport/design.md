# Design

## What a stroke stores

A stroke is a node under the terrain root with a `FoliageStroke` component: the plant's key (`fir`,
`grass`, or `*` for every plant when erasing), paint or erase, radius, falloff, density, the slope and
height limits, its order, whether it is enabled, and its samples as the terrain brush stores them:
positions as a share of the terrain's edge, with a pressure. The terrain root records one seed.

**Strokes, not instances.** Storing each plant would make a stroke's undo thousands of records, and a
plant's height would be stale at the next sculpt. A stroke is a few hundred bytes, reads as an edit in
the outliner, and is evaluated again against whatever the ground has become. A stored density map was the
other choice; it needs a resolution, loses a stroke's identity, and makes undo a copy of the map.

A new stroke's order is one more than the greatest present, not the number of strokes, so deleting one
never leaves two with the same order. The seed is recorded with the first stroke, in its transaction.

## How strokes become plants

Each species has a lattice of candidates at its spacing, one a cell, moved within the cell by a random
stream of the seed, the species and the cell. A candidate also draws the density at which it appears.
Strokes are folded in order at the candidate's position:

- coverage is the greatest over the stroke's samples of falloff times pressure, so passing over the same
  place twice in one stroke changes nothing;
- paint: `d = max(d, density * coverage)`, where the ground is inside the stroke's limits;
- erase: `d = d * (1 - density * coverage)`.

The candidate grows when its draw is below `d`. So painting is stable: raising density adds plants and
moves none, painting twice is painting once, and erasing thins toward the brush's edge. A species' plants
do not depend on another's strokes.

Two species' lattices know nothing of each other, so a fern may stand against a fir's trunk. That is how
undergrowth looks; two trees can also stand too close. Resolving that across species is a follow-up.

Grass uses the same fold as the cover `cover_ground` reads, over a cell of one metre.

Results are `FoliageCluster`s and `GrassPatch`es, the module's compact forms, in clusters of 16 m. Every
plant carries `InstanceFlags::kPainted`.

## The ground

`RegionGround` reads a `RegionSnapshot`: the height on the triangle the region's mesh has there, the
slope, and whether the quad is a hole. A height read any other way would float or sink on a steep quad.

## What one edit costs

A cluster is a function of the samples that reach it, their strokes, the seed, the species table and the
terrain tiles beneath it. Its key hashes those, and a cluster whose key is unchanged is kept, as
`terrain::update_region` keeps a tile. An undo, a reorder and a sculpt all come down to which keys changed,
so no caller has to say what it edited.

## Protocol

`foliage.evaluate` carries the terrain's identity, the seed, the species table and the whole ordered
stack, the stroke in progress marked as `terrain.evaluate` marks its own. The reply is a generation and,
for each species, how many grew and how many were refused by slope, by height, and by missing ground.

The species table travels with the request rather than being read by the backend, as a terrain layer's
material does: the engine module stays free of the list of shipped content. The list is
`content/vegetation/plants.txt`, read by the panel and by the viewport.
A document records a species' key and not its numbers, so changing a line of the list moves or resizes what
was painted of it.

The session places the strokes again when `terrain.evaluate` changes the ground, so plants follow a
sculpt in the same frame. The editor asks again after a terrain reply, so its counts follow too.

## Drawing

The runtime draws clusters through `FoliageSurface` with the demo's levels, cross-fade and wind. Plants
are not entities: they are not selected, picked or published, and are kept out of the instance table that
is. The nearest plants are drawn when there are more than the frame holds, and the overflow is reported.

The plants' file is cooked by `cy_plant_cook` as the demo's is. It is loaded at the first painted plant,
so a project without foliage pays nothing.

## Follow-ups, not in this change

- A packaged game does not load painted plants: only the editor's viewport evaluates the strokes.
- Selecting, moving or deleting one plant.
- A project's own species. The list is the engine's.
- Placement rules, exclusion zones and biome inputs in the editor.
- Spacing between species, and roads suppressing foliage (`ModifierStack::suppresses_foliage`).
- Collision with plants.
- Metal and Direct3D: the forward foliage path is built for Vulkan only.
