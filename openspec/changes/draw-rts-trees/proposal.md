# The RTS map's trees are plants, not cones

## Why

The RTS map's pines, oaks and bushes were cones and blobs in flat colours. The third-person demo already draws the
same cooked species as plants derived from CC0 models. Beside photographed ground and scanned rocks the map's
trees were the last thing that looked built.

## What Changes

- `samples/plants` gains the drawing code and the breeze of the third-person demo, beside the cook and the look it
  already shares with the editor (`paint-foliage-in-viewport`).
- The RTS map's renderer draws pines, oaks and bushes as fir, broadleaf and shrub. `--no-plants` draws the kit's.
- Each plant takes the height of the tree it replaces and the ground its bounds covered.
- A renderer can name the coarsest level a plant is shown at. The RTS looks down, so it never shows the cards.
- A device that takes no SPIR-V draws the kit's trees and says so (`FoliageSurface::supported`).
- The RTS's report and frame log time the shadow and depth passes as well as the opaque one.
- The packaged RTS carries its plants.

## Impact

- Specs: `foliage` (two added requirements).
- Code: `samples/plants`, `samples/13-rts-api`, `samples/14-third-person`, `tools/ship/package.py`, and one query in
  `src/rendering/foliage_surface`.
- No content is added to the repository. The packaged RTS grows by 46 MB: the plants' textures are uncompressed.
- The cooked map, and every placement, rule and result of the game, is unchanged.
