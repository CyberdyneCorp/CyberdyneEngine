# A packaged game carries its project's name, version and icon

## Why

Whatever project `just package world` packages, the result was called `CyberdyneWorld`: its archive, its
program, its window and the folder a player's settings go in. Two games made with the engine shared one settings
file. None had an icon.

## What changes

- **`project.json` declares them**: `name`, `version` and `icon`, in either shape the file has. `name` was
  already there and is in every project the editor makes.
- **The package takes them**: the archive, the program, the window's title and icon, the folder for settings,
  saves and cache, and a new `share/` with a menu entry and the icon as Linux desktops keep them.
- **What cannot work is refused, with the reason**, before anything is written: a name that cannot be a file
  name on some desktop, a version that is not one, an icon that is not a square PNG of 64, 128, 256 or 512
  pixels in the project, or does not decode.
- **What is not declared has a default**: the names used until now, the engine's version, and no icon.
- **The editor's Settings** show and edit all three. They write the manifest at once and change only that
  member.

## Impact

- Specs: `build-and-packaging`, `project-and-plugins`, `editor-architecture`.
- `ship.manifest` has one optional line, `application`. A game built before this refuses a manifest that has it,
  as it does any line it does not know; the two are always shipped together.
- A world packaged from a named project keeps its settings in a folder of that name, so settings changed in an
  earlier package of it start again from the defaults.
- Linux only, as packaged worlds are.
