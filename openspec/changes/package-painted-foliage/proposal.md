# Package painted foliage

## Why

Plants painted in the editor are drawn only by the editor. No packaged game reads a world authored
there: the RTS and the third-person demo load maps of their own, the first-person demo builds its arena
in code, and nothing outside the editor evaluates `TerrainAuthoring`. A packaged game therefore has
neither the plants nor the ground they stand on.

## What Changes

- The editor exports a world's terrain and foliage as the requests it already sends the engine, from a
  registered command that needs no window.
- A cook evaluates them with the engine's own terrain and foliage and writes one `.cypak`: the evaluated
  ground, the placed plants and grass, and the species and ground layers they use. Equal input gives
  equal bytes.
- A small game, `samples/17-authored-world`, verifies its installation, loads that package and draws it
  with the frame the editor's viewport draws with. `just package world` packages it.
- The viewport's frame no longer needs the editor's services or the shader compiler to be linked, so a
  shipped executable can use it.
- A package that is missing, truncated, altered, of another version or inconsistent is refused by name.
- The packaged editor carries `content/vegetation/plants.txt` and `content/terrain/textures/materials.txt`,
  without which it lists no species and refuses every shipped ground material.
- The editor's viewport and the games played through `samples/play` keep their compiled pipelines between
  sessions, so only the first one pauses to compile them.
- A generated weather map repeats without a seam. Clouds ended in a straight wall along the world's axes.
- A line of an editor script gives each argument the kind its command declares, and quotes values with
  spaces, so the sample world is made by a script.

## Capabilities

### Modified Capabilities

- `foliage`: painted foliage is stored placed, and read back as it was.
- `terrain`: an authored region is stored evaluated, and read back as it was.
- `atmosphere-sky-and-clouds`: a generated weather map is periodic.
- `build-and-packaging`: an editor-authored world is cooked and packaged.

## Impact

- `src/foliage`, `src/terrain`, `samples/05b-editor-window/runtime`, `samples/17-authored-world` (new),
  `tools/ship`, `tools/release`, and the editor crate `cy-editor-services`.
- Not included: gameplay in the authored world, collision with plants, and worlds that use graph
  materials, which the cook refuses by name.
