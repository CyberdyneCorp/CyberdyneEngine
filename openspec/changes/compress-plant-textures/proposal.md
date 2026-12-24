# The plants' images are block-compressed

## Why

The cooked plants are 46 MB, nearly all of it uncompressed images, and the RTS and the third-person demo each ship
them. The engine already encodes, decodes and samples block formats: the RTS map's ground is stored in them.

## What Changes

- `cy_plant_cook` writes a leaf's colour and a wood's as BC7, a leaf's normal as BC5 and its openness as BC4, mips
  included. The file goes from 45.9 to 15.6 MB, and the images on the device from 43.7 to 13.4 MB.
- The plants' shader reads openness from an image of its own, where it was the normal's third channel.
- A device that samples none of the three formats is given the images decoded, at full size.
- The coverage filter takes no power from the C library, so the cooked file does not depend on the machine.
- `cy::import` decodes BC4 chains, as it does BC7 and BC5.
- The RTS reports which it drew from, and `--uncompressed-plants` draws from the decoded images.

## Impact

- Specs: `foliage` (one added requirement).
- Code: `samples/plants`, the three programs that load it, `src/rendering/foliage_surface`, `tools/import`.
- The cooked plant file's version goes up; an older file is refused. `content/vegetation` is unchanged.
- The rocks' normals stay uncompressed: the shared frame shader reads their third channel, so storing them in two
  means changing every material's shader. Their colour and data are blocks already.
