# Design

## The choice: evaluate the layers in the pixel stage, and sample only the pixel's own

Three ways to texture a layered terrain were considered.

| approach | for | against |
|---|---|---|
| **Layers evaluated per pixel** (chosen) | detail to the texture's own resolution; no cache, no page faults; works on every backend with the bindings the frame has | cost is paid each frame, and grows with the layers a pixel blends |
| Runtime virtual texture pages | evaluated once a page, then one fetch; what `terrain` ultimately asks for | needs `virtual-texturing`, deferred to M14 |
| A larger bake | no shader work | 1 cm a texel over 128 m is 164 million texels, 625 MiB before mips; still no relief on a cliff |

The virtual-texture path keeps everything here. The function a page producer evaluates is this one,
with the page's texel as the receiver.

## Where it goes in the frame

The hook already exists and no change to `src/rendering/assembly` is needed:

- `FramePipelines::create_vertex_variant(kind, vertex, layout, fragment)` takes a fragment that
  replaces the standard one, and `DrawPipelineFn` selects it for the terrain's draws, with set 3
  free for the layer table. The editor's scene materials are drawn this way.
- `cyShadeForward(Surface, CyForwardVertex)` in `cy/frame.slang` lights a surface the caller
  resolved, so shadows, global illumination, ambient occlusion and decals apply unchanged. The
  layered fragment evaluates the surface, sets `input.normal` and calls it.

`cy/material.slang` and `cy/frame.slang` (Metal's argument buffer) each gained a gradient sample and
an unfiltered load of the texture table for it.

**A slot is dynamically uniform.** Slang's Metal target refuses `NonUniformResourceIndex`, so a
texture may not be chosen by the texel's layer. The sampling loop runs over the region's layers and
skips those the pixel has not: the slot depends on the loop counter alone.

## Decisions

**Four layers, continuously.** A bilinear read of the layer map can name sixteen layers. The four
strongest are kept and the fifth's weight is taken off each, so a layer leaves the set at weight
zero and no line is drawn where the set changes.

**Weights are filtered per layer, not per channel.** Neighbouring texels hold different layers in the
same channel, so hardware filtering of an index map is meaningless. The map is read with four point
fetches and blended by layer.

**Height decides by an exponential.** A layer's claim is `weight * 2^(sharpness * height)`. It is
continuous at weight zero, has no threshold to alias, is the linear blend at sharpness zero, and
tends to it in the distance as mips average the heights away.

**Two planes, not three.** Projection takes the normal's two largest axes with weights that reach
zero at 1/sqrt(3), where the second and third change places. Ground flatter than about 35 degrees
costs one plane. Near a cube corner, where all three axes are equal, the choice of planes can still
change visibly; terrain rarely has one.

**The tiling break shifts patches.** A slow noise divides the ground into patches, each reads the
texture at its own hashed offset, and they cross-fade. About three fifths of the ground is inside one patch and costs one tap; the rest costs two. A layer whose
pattern has a direction (furrows) opts out.

**Detail that repeats is texture; detail that does not is noise.** Macro and meso variation are two
value-noise octaves on the albedo at 61 m and 17 m. The region's own layer map is the material
distribution above that.

## Cost

**Budget: 1.0 ms at the high tier, met.** Device time of the opaque pass at 1920 x 1080 on the RTX
5060, layered over baked (`evidence/cost.txt`):

| view | baked | high | difference |
|---|---|---|---|
| 200-unit stress | 0.73 ms | 1.08 ms | +0.36 ms |
| the player's camera, fog off | 0.78 ms | 1.20 ms | +0.42 ms |
| overview, fog off | 0.78 ms | 1.22 ms | +0.45 ms |
| close to a wooded slope | 0.51 ms | 0.67 ms | +0.16 ms |

That is under the 0.5 to 0.9 ms expected from counting samples. The tiers are close: `low` saves
0.04 ms of `high`'s 0.36, so most of the cost is the layer map's reads and the blend, and a tier
that must be much cheaper has to read fewer layers rather than drop features. The runs were made one
process a path, interleaved, and not alternated within one run.

The budget is for this map: its content rarely blends four layers. The worst case above, four layers
on two planes in mid cross-fade over the whole screen, was not staged.

## Memory

RGBA8 with mips. A layer is two textures.

| | a layer | seven layers |
|---|---|---|
| 256 x 256 | 0.67 MiB | 4.7 MiB |
| 512 x 512 | 2.7 MiB | 18.7 MiB |
| 1024 x 1024 | 10.7 MiB | 74.7 MiB |

The map cooks seven layers at 512: 18.7 MiB. The layer map
is 2 MiB at 512 x 512 (0.25 m a texel over 128 m). **Budget: 24 MiB for the region.**
1024 textures need block compression (BC7 and BC5 take a quarter), which the cook does not do yet.

## Tiers

| tier | features | most filtered samples a pixel |
|---|---|---|
| high | normal maps, tiling break, side projection | 32 |
| medium | normal maps, side projection | 16 |
| low | none: planar layers and height blending | 8 |
| fallback | the baked albedo, as today | 1 |

The fallback is what a device that binds fewer than four descriptor sets gets, or a frame whose
texture table has no room for the layers; the renderer reports which path it took and why. The tier
is a picture setting and nothing the game decides reads it.

## Frames overlap

The host writes one frame while the device draws the one before. The table and the textures are
written once, before the first frame. The eye's place on the ground is the one thing written every
frame: it has a buffer and a descriptor set for each frame slot, written after `begin_frame` has
returned the slot. All of it is destroyed after the device is idle.

## The data

The cook's two outputs for the ground read one function, `GroundWeights`, so the layer map and the
bake agree about every road and shore. The bake's arithmetic is unchanged and its bytes are the same
(`evidence/baked-path.txt`).

A layer with a content image keeps the bake's colour and takes its relief from the image's normal and
data maps. A layer declared `noise` or `rows` has no image; the cook computes a periodic texture from
the same declaration, and it stands in until there is art. Its repeat is four lengths of the declared
detail: at two, the coarsest noise is four values and the ground shows a grid the tiling break cannot
hide. At four a faint repeat is still visible in open grass seen from above.

## The editor's viewport

`terrain.evaluate` already returns each quad's four layers and weights, stitched across tiles, in the
snapshot the viewport meshes. They are uploaded as they are: the layer map's edge is the region's quads
and its metres the region's extent, so the snapshot needed no new field and a tile boundary is not an
edge in the map. The map is replaced when the evaluation's generation changes, which is what makes
undo come back.

Layer 0 is unpainted ground, a neutral grey. Layer N is the document's Nth `TerrainMaterialLayer`
under the root by `(order, identity)`, as `TerrainStack::read` numbers them. What it looks like is
its material:

| `material` | Drawn with |
|---|---|
| a project `.png` | the image; a `*_albedo.png` also brings `*_normal.png` and `*_data.png` beside it |
| a `.cygraph` | the graph's diffuse colour, unsaved edits included, over the neutral relief |
| a cooked material | its base colour, and its base colour texture where it has one |
| empty, or not readable | the Terrain panel's tint for that layer, over the neutral relief |

The neutral relief is the repository's `gravel` set with its colour reduced to brightness, because a
flat colour hides the ground's shape and its scale. A repeat is 3 m. No texture was added.

The table is rebuilt when a layer, an image, the tier or the map changes, with the device idle, which
the viewport's synchronous frame allows. The viewport draws its default material instead, and reports
why, on a device that is not Vulkan, without room in the texture table, when the root is rotated or
scaled (the layer map lies along the world's axes), or when the root has a material of its own.

## Photographed ground

`content/terrain/textures` holds seven sets at 512 x 512, from Poly Haven under CC0 1.0: grass, dirt,
rock, sand, gravel, meadow and field. A `.cymap` names a set with `art`.

**The colour is the layer's, the variation the photograph's.** Each channel is divided by its mean and
multiplied by the colour the layer declares. The ground's mean is then the bake's by construction,
which the agreement between the two requires, and the photograph's hues survive; carrying only its
brightness, as an image layer does, would make grass shades of one green.

**The bake does not read the art.** The fallback and its golden image are unchanged.

**512, not 1024.** A layer costs 2.7 MB as RGBA8 with mips, what the computed layers cost already. 1024
would be four times that, and waits for block compression in the cook.

**A field keeps its furrows.** No photographed set had furrows at the map's scale, so the cook ploughs
the photographed soil: the slope is added to its normals and the crest to its height.

## Known gaps

- The editor's viewport draws one terrain's layers, the first in the document, and 15 painted layers.
  Ground painted with a later one shows as the base layer.
- An image a layer uses is read once: a file changed on disk shows after the runtime restarts.
- The bake darkens the lake bed by 0.6 and the layers do not. The water shades its own bed.
- Averaging normals into a mip does not raise the roughness, so distant relief can sparkle.
- Texture filtering on a device is the device's: the comparison with the processor covers this
  module's arithmetic and not the sampler.
