# `samples/plants/` — the sample games' trees and bushes

[`content/vegetation`](../../content/vegetation/README.md) cooked into a file a game loads, and drawn in its
forward frame through [`cy::rendering-foliage-surface`](../../src/rendering/foliage_surface/README.md). The
third-person demo and the RTS map share it. Not a sample itself.

| File | What it holds |
|---|---|
| `cook_plants.cpp` | `cy_plant_cook`: packs species, with their mips, into a `.cyplants` file |
| `plant_set.h` | the file read back |
| `plant_draw.h` | `PlantDraw`: materials, geometry, wind and pipelines; `choose_draws`: a plant's levels, on screen and in the sun's map; `scale_to_fill`: a plant the size of the mesh it stands in for |
| `breeze.h` | the wind at a frame |

`cy_cook_plants(<target> <output> <species>...)` adds a cook to a build. Which map species is drawn as which
plant is the table in `plant_draw.cpp`; one it does not name, the boulder, stays the map kit's mesh.

The game owns its frame, material table, vertex streams and instances, and asks for a plant's draws when an
instance is visible. `PlantDraw::supported` is false where there is no SPIR-V: the RTS draws its kit's trees
there.

Tests: `integration.rts_map_plants` and `integration.third_person_plants`.
