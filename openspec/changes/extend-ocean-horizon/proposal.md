## Why

The detailed ocean ends 1,536 m from a snapped origin. Elevated views expose its square boundary. Extending the patch alone would let the 9 km sky occlude distant water inside the 24 km camera range.

## What Changes

- Place emissive sky and stars behind opaque geometry in detailed main and reflected views.
- Filter unresolved waves, keep wave phase continuous through recentering and extend the surface with one shared-edge annulus.

## Capabilities

### Modified Capabilities

- `water` gains an optional rendering horizon for the world sample.

## Impact

Only the generated presentation mesh and its depth ordering change. The game model, queries, weather inputs, file format and default rendering stay unchanged.
