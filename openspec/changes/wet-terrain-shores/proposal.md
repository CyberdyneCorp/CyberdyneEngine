# Wet the ground beside water

## Why

Terrain met water in a hard line: dry ground up to the lake's edge, and the lake's flat colour past it.

## What Changes

- Layered ground near water is darker, smoother and more reflective. The wet band follows the water's
  height and its upper edge is irregular.
- Where the water is drawn as an opaque surface, as the RTS lake is, the ground just under it turns into
  the water's colour with depth, so there is no line where the two meet.
- The Medium and High ground tiers have it. Low and the baked fallback do not.
- The RTS map uses it for its lake, and the editor's viewport for an authored ocean.

## Impact

- Specs: `terrain`.
- Code: `src/rendering/shaders/cy/layered_surface.slang` and its processor half,
  `src/rendering/layered_ground`, `samples/13-rts-api`, `samples/05b-editor-window`.
- The packed layer table grows from 16 header words to 22 and is version 3. It is built at load and never
  stored, so no content is cooked again.
- No height, layer map or walkable cell changes.
