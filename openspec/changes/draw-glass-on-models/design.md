## Two kinds, as glTF has them

`BLEND` is coverage: with an alpha of 0.3 there is surface on 0.3 of the pixel, and its reflections are 0.3 as bright. That
is right for a leaf, a net or a decal and makes poor glass. `KHR_materials_transmission` is glass: the surface is all
there, reflects in full, and what it does not reflect goes through it in its colour. Both can be said at once, and alpha is
then how much glass there is.

## Glass is two draws

A tint for each channel and a light on top need two sources in one blend, which not every device has and no backend here
offers. So glass multiplies what is behind it by its tint and then adds its own light. It is exact, for one pane behind
another too. A two-sided surface draws its back faces and then its front ones, each so.

The frame's recorder merges neighbouring draws of one mesh and one material. Of transparent ones it merges none: the first
pane must have both its draws before the second has its first.

## The order

The farthest first, by the distance of the object's bounds. Within an object the order is the back faces, the front faces,
and the triangles as they were cooked: a glass bowl is right, and a bottle inside it is an object of its own or may be
wrong. Two large panes that cross are drawn one over the other.

The transparent layer's sort key had the pipeline, the material and the mesh above the distance, against its own comment
and the spec. It is now the distance in 29 bits, the pipeline and the material.

## What the glass reflects

The sun and the lamps, as every surface. Then the sky: its colour overhead, at the horizon and below, spread by the
roughness; the frame's ambient light where no sky is drawn. Not the scene: the frame has no reflection that a transparent
surface could read. Where the global illumination says that little sky reaches the pixels around, the reflection is weaker
by as much.

## Light and fog

- The frame's images of bounced light and occlusion hold what is behind the glass. The glass takes the mean of nine
  places around, which is near enough for a surface that is mostly its reflection.
- The fog behind a pane is in the picture already. Only the part before it is added, as far as the pane is not
  transparent, so a pane that is not there changes nothing in any fog.
- Rough glass would spread what is behind it, which takes a blurred copy of the picture. It is milky instead: a part of the
  light is held back and given off evenly.

## Not refraction

`transparent_refraction` copies the finished picture before the transparent pass: at 1920 x 1080 a copy a frame in every
world with a window, for one bend, and panes would vanish behind each other. A window bends nothing one would see.

## Limits

- Vulkan only, as everything of `model_surface`. Elsewhere a see-through material is solid, as it was.
- Glass writes no motion. Behind it the picture is smoothed over time as what is behind moves.
- A blended surface's shadow is that of its half-opaque part, in one depth: it does not lighten.
- Phong and Lambert materials of an FBX have no opacity that the reader finds, and stay solid.
- Editor-made material graphs stay opaque: they are compiled into programs a package stores, for the opaque pass alone.

## Costs

1920 x 1080, RTX 5060, Development build, device time. See `evidence/measurements.txt`.

| | ms |
|---|---|
| no see-through material in the world | 0: no pass, no buffer written |
| a glasshouse of 48 panes and 7 more, from outside | 0.27 |
| one pane over the whole picture | 0.47 |
| four | 1.68 |
| eight | 3.15 |
