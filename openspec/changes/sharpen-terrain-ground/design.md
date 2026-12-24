# Design

## Three textures a layer

One RGBA8 pair held colour with height, and normal with roughness and occlusion. BC7 as the engine encodes
it (mode 6) fits one line through a block's four channels, which suits channels that move together. Height
does not move with colour, nor roughness with a normal. So: colour alone, x and y of the normal in BC5, which
gives each its own line, and the three slow quantities together in BC7 at half the edge.

At 1024 a layer takes 3.15 MB, against 2.8 MB for the old 512 pair. The same textures as RGBA8 take 12.6 MB.

## 1024 and not 2048

A texel at 1024 is 2.4 to 3.9 mm. A camera 0.75 m above the ground sees a texel of the 512 textures spread
over several pixels, and measures about twice the detail at 1024 (`evidence/cost.txt`). The fourteen
new images are 25.0 MB at 1024, at seven bits a channel; at 2048 they would be about four times that, far past
what the repository should take for this.

## The sampler

The frame binds its own sampler where the texture table's would be. Changing that sampler for everybody would
move the goldens of scenes with no ground, so it is an option of `PipelineSetup` that defaults to what it was.
`ground_anisotropy` turns it on at High only. Eight samples cost no more than four in the 200-unit stress.

The editor's tier can change while its pipelines stand, so the editor asks for High's.

## Cells

A point lies in one of three cells of a triangle lattice, whose edge is 0.75 of the layer's repeat. Each
cell's hash gives an offset and a turn. Cells mix over a band a quarter of their size wide, by weight and by
2^(sharpness x height), so a stone is not half faded. About three fifths of the ground reads one cell.

The turn is applied to the coordinates and the gradients, and backwards to the slope, or the relief of each
cell would be lit from its own side. The turn's sine and cosine come from the tangent of half the angle: a
device's `sin` is only nearly the processor's, and the reference must agree to 0.0001.

A layer that declares a pattern (furrows, paving) is not turned or offset.

## The same bytes everywhere

Online play compares the packages' digests. The cook's layer textures use no `pow`, `sin` or fused
multiply-add: `map/map_math.h` has the sRGB curve and the sine it needs, and the two libraries are compiled
with contraction off. Two tests hold digests of the results.

The two cooks compared byte for byte are of a small map with every kind of statement and layer: larger images
had made two cooks of the real one cost more than the test's CPU budget. The real map is cooked once more, with
its layers' looks taken out, and its terrain, meshes, plants, placements and content textures compared with the
package another process cooked. Every case now fits in half its budget in an unoptimised build
(`evidence/test-cost.txt`). Part of that is the cook's own: a smoothing stroke keeps its weights between passes,
which made the map's terrain, and a smoothing stroke in the editor, cheaper with the same heights.

The map's other parts still use the C library's functions, as they did: its meshes, and the baked albedo's
slope and rows.

## Without the formats

`samples_layer_blocks` asks the device about all three formats. The map loader decodes one level down, to
RGBA8 at half the edge, which is the blocks' memory. The editor leaves out the largest level of an image
over 512 texels. Both paths can be forced, and a test draws them.

## The viewport's brightness

The panel shows a ground's colour itself. The viewport lights it: a sun and a fill at a fixed exposure. For
four grounds from dark to bright, each channel's light over colour stays within a fifth, while an extra
encode or decode would spread it several times over. It is the exposure, so nothing was changed.
