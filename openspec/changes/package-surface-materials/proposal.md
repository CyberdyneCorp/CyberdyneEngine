# Proposal

## Why

The Linux viewport now draws any opaque material graph, and a packaged game still draws none: the cook
refuses every world that uses one. The example level is grey for that reason, and so is any level an author
makes with their own materials.

## What changes

- **Packaging compiles the world's graphs**, once for each distinct graph, and stores the shaders beside
  them with what binds them: parameters and their defaults, images, and whether the wind moves it.
- **The game loads them and holds no compiler.** Overrides and images of each object apply as they do in the
  viewport.
- **A release borrows the compiler.** A release build has none, so its packaging runs a development build's
  cook. With none at hand, packaging fails before it writes anything and says what to build.
- **Refused by name.** What the viewport cannot draw is refused when packaging. Shaders that are missing,
  damaged, or of another version or graph are refused at launch. Both name the object and the material.
- **The example level has materials**: masonry, steel, painted crates, a signal and a beacon that pulses.

## Impact

- Specs: `build-and-packaging`.
- A packaged world gains one file per compiled graph under `project/.cy/cooked/surfaces`.
- Packages made before have no graphs, and still load.
- Vulkan only, as packaged worlds are.
