# The RTS test map

A map that looks like a game, cooked from a text source by the engine's own terrain and foliage code,
loaded through the asset system and drawn under the Swift RTS of `samples/13-rts-api`. This guide is
the route through it: how to change the map, how it becomes a package, how a host loads and draws
it, and what holds it.

![The Frontier under the RTS sample's session](../design/images/rts-map-game.png)

## 1. The pieces

| Piece | Where | What it does |
|---|---|---|
| The source | `content/rts/frontier.cymap` | the terrain's modifier stack, its layers, materials, foliage rules and placements. [`content/rts/README.md`](../../content/rts/README.md) is the statement reference |
| The cook | `samples/13-rts-api/map/map_cook.h`, `cy_rts_map_cook` | the source to a `.cypak`: `terrain::evaluate_region`, the albedo bake, `foliage::generate_region`, the kit, the package |
| The kit | `samples/13-rts-api/map/map_meshes.h` | buildings, resources, plants and the skinned worker, built from primitives |
| The format | `samples/13-rts-api/map/map_format.h` | the package's assets, their ids and their payloads; `content_digest` |
| The loader | `samples/13-rts-api/map/map_load.h` | the package mounted, every asset read by id through `AssetSystem`, kind and hash checked |
| The renderer | `samples/13-rts-api/host/map_render.h` | the session drawn on the map with the engine's frame |
| The ground | `src/rendering/layered_ground/` | the terrain's draw shaded from its layers by `cy/layered_surface.slang` |

## 2. Change the map

Edit `content/rts/frontier.cymap` and build: the package is a build output
(`build/<profile>/samples/13-rts-api/frontier.cypak`) and is cooked again whenever the source, the
cook or the three content images change.

* **The ground.** `mound`, `flatten`, `road` and `brush` statements are applied in order over the
  `generator`, exactly as the editor's terrain tools apply their modifiers; a later statement sees
  what the earlier ones made. Keep the level's square (`base`) flat at zero: the game's rules run on
  it, and `integration.rts_map` checks it.
* **The paint.** `brush paint ... layer <i>` writes a layer into the texels; `slope-layer` and
  `shore-layer` are applied by the bake on top of whatever was painted.
* **The forest.** `species`, `rule` and `exclude` are the engine's placement rules, unchanged. The
  cook prints what placement considered and why it refused (`candidates=`, `rejected_weight=`,
  `rejected_spacing=`, `rejected_exclusion=`, `on_roads=`): spacing is resolved order-free across
  every rule, so a dense rule beside a wide one thins both.
* **What meets the ground.** A `material` with `meets-ground`, as `rock` has, takes on the ground's look at its
  foot. Give it to what grows out of or lies in the ground. A wall that should end in a clean line does
  without.
* **The rocks.** `rocks <file>` names the scans the kit's rocks are made of
  ([`content/rocks`](../../content/rocks/README.md)), and the `rock` material draws them from the atlas
  that goes with them. A scan fills the bounds of the built shape it replaces, so a map takes them up
  without moving anything.
* **The buildings.** `place <mesh> <kind> <x> <z>` stands a kit mesh on the cooked ground. A new mesh
  is a function in `map_meshes.cpp` and a name in `kLibraryMeshes`.

Run `cy_rts_map_cook --source content/rts/frontier.cymap --content-root . --out /tmp/f.cypak`
to see the cook's line without a build.

## 3. Draw it

```
cy_sample_rts-api --render <dir> --map <frontier.cypak>                     the player's view, 1080p
cy_sample_rts-api --render <dir> --map <frontier.cypak> --view overview \
    --width 1280 --height 720 --video <frames> --video-every 2              the video's frames
just capture-rts-map                                                        every image and the video
```

The controls switch one feature off each: `--gi off`, `--no-fog`, `--no-hud`, `--no-ao`,
`--no-shadows`, and `--no-plants`, which draws the kit's own trees; `--no-validation` drops the graphics API's validation layer for a measurement.

`--ground high|medium|low|baked` is how the ground is shaded. `high`, the default, blends up to four
textured layers a pixel by height, with normal maps, slopes textured from the side and the repeat
broken up; `medium` keeps the repeat; `low` also drops the normal maps and the side projection;
`baked` draws the one image the cook made, which is also what a device that cannot draw the layers
falls back to. The `rts map render` line names the tier drawn (`ground=`) and the device time of the
opaque, shadow and depth passes (`opaque_device_ms=`, `shadow_device_ms=`, `depth_device_ms=`).

![The same frame with the ground from the baked image, left, and from its layers, right](../design/images/rts-map-ground.png)

At 1920x1080 on the RTX 5060, `high` costs 0.41 ms more than `baked` in the 200-unit stress.

A host of its own needs five things: the package loaded first (`load_map`), the map's buildings
handed to the GI as boxes before the GI is built (`map_gi_boxes`, `HostOptions::extra_gi_boxes`),
the fog of war's grid sized over the map's ground (`map::map_bounds`, `HostOptions::fog_bounds`,
`host/fog_grid.h`), a `MapRenderer` started over the host, and `frame()` after every host frame.
`MapRenderer::start` refuses a host whose fog grid does not cover the map. The map does not change
the game's rules: what it changes is which ground the GI holds and the fog's grid covers.
`cy_sample_rts-api --map <frontier.cypak>` without `--render` runs the session headless on it.

**The lake's shore.** On `high` and `medium` the ground is wet up to about 0.35 m above the lake, with an
uneven edge, and the shallows turn from sand into the lake's colour. The lake is opaque, so it is drawn
0.22 m lower and the ground in between takes on its look. Where units can walk is unchanged. It costs about
0.02 ms at 1920x1080 in the 200-unit stress. The band goes by height alone, so a dry hollow as low as the
lake is damp too.

![The lake before, left, and after, right](../design/images/rts-map-shore.png)

**Close to the ground.** The layers' colour and normal textures are 1024 texels a repeat, 2 to 5 mm
each. `high` reads them with eight samples along a slant; without those a walking camera sees a coarser
level than the texture has. Its cells of offset and turned texture hide the repeat.

![The ground at 0.75 m and at 1.7 m, before, left, and after, right](../design/images/terrain-sharper-ground.png)

**The rocks.** The gold rocks, quarry, outcrop and boulders are reduced CC0 scans with their relief kept
as normals:

![The quarry, the outcrop and the gold rocks before, left, and after, right](../design/images/rts-rock-models.png)

A rock's foot turns into the ground it stands on, at `medium` and `high`. The picture is from before the
scans:

![The outcrop and a boulder without it, left, and with it, right](../design/images/rts-map-rocks.png)

**The trees.** The pines, oaks and bushes are drawn as the fir, broadleaf and shrub of
[`content/vegetation`](../../content/vegetation/README.md), with cut-out leaves, light through them, a
breeze and three levels of detail:

![The map from the player's height and close to a wood, before, left, and after, right](../design/images/rts-realistic-trees.png)

Only the picture changes. The cooked map still holds the kit's trees and where they stand, and nothing in
the game reads a tree: none blocks a unit, is chopped or is on the minimap. Each plant is given the height
of the kit's tree and the ground its bounds covered, so a crown hides no more of a unit than it did. No
tier draws the farthest level, upright cards that read as a star from above, except as a shadow. `medium`
and `low` leave the finest level sooner, and `low` casts shadows from the cards alone. A device that takes
no SPIR-V, a Mac's, draws the kit's trees and says so. The trees' images are held as blocks, which add 16 MB
to the packaged game.

## 4. What holds it

| Suite | What it decides |
|---|---|
| `integration.rts_map` | two cooks of a small map with every kind of statement and layer (`tests/small_map/`) write byte-identical packages, and one loads back by id to the content cooked, digest for digest; a second cook of the map itself, in another process, matches the build's package; a layer's textures match a digest every machine must reach; the level flat, hills and a lake, painted layers and roads, buildings on the ground, a forest kept off the level and the roads, the skinned worker; damaged, mistyped, newer and truncated assets and malformed sources refused with their reasons; the scanned rocks in the bounds of the shapes they replace, and a damaged rock set refused |
| `integration.rts_map` (fog) | the fog grid a run on the map builds covers the cooked terrain and the level; a unit of another side far from blue's sight, or off the grid, is not drawn |
| `smoke.rts_api_map` | the session on the map: its gameplay report the headless run's on the same map (the lockstep digest included) and every fog decision the run's without a map; the fog grid the map's 128 m and the company's second group withheld; 420 frames drawn with skinned draws and no validation error, frame 420 against `tests/references/rts_map_420.png`, and a 1080p frame within 16.7 ms |
| `smoke.rts_api_map` (ground) | every tier drawn as asked with no validation error and the same gameplay report; the default tier's frame 420 against `tests/references/rts_map_420_layered.png` |
| `integration.rendering_layered_ground` | the tiers' features, the fallback's reasons, a frame still on the device keeping its own place on the ground, and which meshes meet it |
| `integration.render_assembly` | 'the sky's irradiance is reused while the atmosphere, the eye and the sun hold': the assembly cost the map's measurement found |

Each was proved red by a mutation: a loader that skips the hash, a cook that leaves plants on the
roads, a renderer that drops the skinned draws, an assembly that integrates the sky every frame.

## 5. Pitfalls

* **The low tier and the baked fallback have less.** `baked` draws the cook's one image, which does not
  read the photographed `art`; `low` has its colour without its normal maps.
* **A sampler on the texture table is not the frame's.** The frame binds its own at the same place, so
  anisotropy is asked for with `PipelineSetup::material_anisotropy`.
* **A cook's layer textures are the same bytes on every machine**, and online play compares the package's
  digest. Arithmetic added to them uses `map/map_math.h`, not the C library's `pow` and `sin`.
* **The forest is merged.** Plants are baked into one mesh a 32 m square, species and tint bucket;
  a renderer that wants wind, promotion or per-instance culling reads `FoliageData::plants` instead.
* **The water is opaque.** The standard material has no opacity term, so the lake is a dark, glossy
  surface rather than a transparent one.
* **The fog's grid must cover everything drawn.** Ground off every grid is never explored — the
  stage draws it black and the simulation answers `Unexplored` — so a grid smaller than the map
  blacks out the ground past it whatever blue has seen. Size the grid from the cooked map
  (`map::map_bounds`); `MapRenderer::start` refuses one that does not cover it. Only blue's own
  units are drawn regardless of the fog: the camp and the company's second group are drawn only
  where blue sees them.
* **Metal and D3D12** compile the frame's shaders and were not run on this map; the measurements are
  the RTX 5060's, on Vulkan.
