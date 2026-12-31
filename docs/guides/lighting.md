# Lighting: lamps' shadows, authoring and lightmap baking

A walkthrough for a contributor or an agent: how a world's static lighting is authored in the
editor, how the editor turns it into the level's bake description, and how `cy_build lightmap`
bakes the lightmap and the irradiance volumes from it.

**Governed by**: [`rendering-global-illumination`](../../openspec/specs/rendering-global-illumination/spec.md)
("Lightmap baking", light mobility, the shadow mask) and
[`editor-architecture`](../../openspec/specs/editor-architecture/spec.md) (the lighting and
lightmap baking editor). The module READMEs linked below are the reference; this guide is the route
through them.

| Where | What |
|---|---|
| [`src/rendering/lightmap_bake/`](../../src/rendering/lightmap_bake/README.md) | The bake: atlas, path tracer, denoise, seams, mips, progress and cancel, irradiance volume capture, the cooked lightmap and probe payloads |
| [`tools/build/`](../../tools/build/README.md) | The `lightmap` producer and `cy_build lightmap`: the `cylightmap 1` description, the level key, the probe output |
| [`editor/`](../../editor/README.md) ("Lighting & lightmaps") | The lighting editor, its commands and the description writer |
| [`src/rendering/lightmaps/`](../../src/rendering/lightmaps/README.md) | The frame's use of a cooked lightmap and the density view |

## Lamps that cast shadows

![A square with thirty lanterns: without shadows, left, and with them, right](../design/images/lamp-shadows.png)

Create > Point Light makes a lamp 10 cm across that casts. To have an older one cast, give it a size, in the Inspector
("Light size") or with `scene.set-light-size entity=<id> size=0.1`; `casts_shadow` turns it off again. Spots cast with
`casts_shadow` alone, eight at once, and point lamps thirty-two at once.

What it costs, at 1920 x 1080 on an RTX 5060, in a room of columns and crates:

| Shadowed lamps, all in the picture | 0 | 1 | 4 | 8 | 32 |
|---|---|---|---|---|---|
| Opaque pass, ms, soft edges included | 0.63 | 0.86 | 0.90 | 0.97 | 1.84 |
| Memory, MB | 0 | 34 | 34 | 67 | 101 |

A lamp in a room where nothing moves draws no map. A lamp that moves draws its six again each frame: 0.012 ms with a few
objects round it. Finding out what moved and which maps to draw takes 0.03 ms of processor time for 2000 objects, and
0.13 ms while eight of them move. So lamps that stand still are cheap; keep the range of a lamp that moves, or that stands
in a wood, small.

## What a crowd's shadows cost

Nothing has to be set for this. In a world made in the editor each shadow map is drawn with what somebody sees the shadow of, and
no more:

- What is near the camera is drawn into the fine maps about it and not into the map of the whole world.
- What is smaller than a texel of a map, or than a pixel from the camera, throws no shadow into it.
- A mesh of 256 triangles or more is drawn into a coarse map with fewer of them. They are chosen when the mesh is loaded, from
  its own vertices, so there is nothing to make or to bake. Where the edge of a shadow may be off by a texel of its map, it is.
- An opaque caster has no fragment stage. One whose material cuts holes has.

The sun's maps, 1920 x 1080, on an RTX card, the RTS map with a battle on it:

| Units | 40 | 240 | 600 |
|---|---|---|---|
| Casters drawn before | 2711 | 3563 | 5266 |
| Casters drawn | 2316 | 2699 | 3431 |
| ms before | 0.32 | 0.64 | 1.18 |
| ms | 0.28 | 0.40 | 0.61 |

A mesh whose material cuts holes keeps all its triangles, so leave the cut-out off what an army wears.

## Soft shadow edges

![A low sun behind a post, a railing and a table: narrow edges everywhere, left, and edges that widen with their distance, right](../design/images/soft-shadows.png)

A light with a size throws shadows that are sharp where they begin and softer the farther they fall. The size is the
"Light size" of the Inspector, or `scene.set-light-size entity=<id> size=<n>`: metres across for a lamp and a spot, degrees
across the sky for a sun. Create > Directional Light makes a sun of 0.5, the real one's; 1 to 3 is a hazy day.
In a script `scene.create-light` takes the `size`, and without it the light has none.

**A sun or a spot of an older world has no size and keeps its edges** until it is given one.

| ms, 1920 x 1080, RTX 5060 | no size | with a size |
|---|---|---|
| The abbey of `samples/17-authored-world`, a sun of 0.5 degrees | 0.41 | 0.57 |
| The RTS map, a sun of 0.5 degrees | 1.78 | 2.09 |
| Edges all over the picture, a sun of 3 degrees | 0.29 | 0.87 |

(The sun's maps and the opaque pass together.)

How they are made and what they do not do:
[Point light shadows](../../samples/05b-editor-window/README.md#point-light-shadows).

## 1. One pipeline

There is one bake and one way into it. The editor never bakes in process: it writes the level's
`.cylightmap` description from the open world and runs `cy_build lightmap` over it as a long
operation. The same description can be a node in the build graph (the `lightmap` producer), so a
shipped level and an editor bake are the same code over the same input.

```text
world document ──(lightmap_description::write)──▶ worlds/x.cylightmap
                                                       │
                   cy_build lightmap --description … --out .cy/cooked/lightmaps/x.lightmap
                                                       │
                          ┌────────────────────────────┴───────────────────────────┐
                x.lightmap (atlas, shadow mask, mips)                x.cyprobes (volumes)
```

## 2. Authoring

Every edit is an undoable transaction through a registered command, so the Lighting panel, the
Inspector rows and an MCP agent all do the same thing:

| Command | What it authors |
|---|---|
| `lighting.light.set-mobility` | `static` (direct light and bounce baked), `stationary` (bounce and a shadow-mask channel baked; the default), `movable` (nothing baked) |
| `lighting.object.set-resolution` | the object's lightmap resolution over the level's density, and `receives=false` for an object that only occludes |
| `lighting.volume.create`, `lighting.volume.set` | an irradiance volume: its transform is probe (0, 0, 0); spacing, probes per axis and capture rays |

## 3. Baking

`lighting.bake-lightmaps` with no `description` writes `worlds/x.cylightmap` beside the world and
bakes it with the form's level settings (encoding, texel density, page size, samples, bounces).
Lights, instances and volumes carry `id <engine identity>`, so the cooked lightmap's shadow-mask
channels and directly baked lights, and each captured volume, name the scene objects they came
from. The description is never edited by hand: the next bake replaces it.

- **Unchanged world, no bake.** The file is rewritten only when its bytes change, and
  `cy_build lightmap` keys the level with the build graph's derivation over the description and
  every file it reads; a matching key reports `cached=1` and writes nothing.
- **Cancel.** The panel's Cancel, the progress surface's, or `lighting.cancel-lightmap-bake` stops
  the tool at its next check. The trace checks at an interval bounded by samples as well as texels,
  so even a 2048-sample bake stops within a fraction of a second; the volume capture reads the
  cancel before every probe, so the largest volume does too. A cancelled bake leaves the previous
  outputs in place.
- **What it made.** The panel reads the probes back from `x.cyprobes` and draws them seen from
  above, each in its light; `viewport.view-mode.lightmap-density` and `viewport.view-mode.gi-probes`
  request the engine's debug views.

## 4. Testing

| Suite | Holds |
|---|---|
| `integration.render_lightmap_bake` | the progress interval, a 2048-sample bake stopping within a second of its cancel, volume capture (a movable light leaves the probes dark, a cancel inside a volume lands within a second), the probe payload round trip |
| `integration.build_content` | `tools/build/tests/data/editor_level/` — a level exactly as the editor writes it — reads back as the world it came from; mobility and resolution change the bake; the written probes equal a direct capture; the key; old descriptions |
| `integration.build_lightmap_cli` | the command line: progress, cancel, `cached=1` for an unchanged level, the editor's level with its probes, cooked materials |
| `cargo test -p cy-editor-services --test the_bake_is_of_the_authored_world` | the editor writes that fixture byte for byte; authoring changes the description; the real tool bakes what was authored |

The mutation proofs for all of it are in
`openspec/changes/add-editor-lighting-tools/evidence/falsification.txt`.

## 5. Not built yet

No frame draws the GI probe view, and the editor-hosted runtime draws no debug view and loads no
cooked lightmap. Spot cones bake as point lights (`gi::GiLight` has no cone); material graphs bake
with the default grey; the world does not author a sky for the bake yet.
