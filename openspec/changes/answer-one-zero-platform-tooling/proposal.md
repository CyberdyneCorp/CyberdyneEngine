# Answer the 1.0 platform and dependency requirements: what a game carries, and its desktop

## Why

Twenty-eight requirements in `thirdparty-dependencies`, `core-platform-abstraction`,
`diagnostics-profiling-and-crash`, `build-system-and-platforms`, `testing-and-quality` and
`developer-workflow-and-just` were answered by `exempt:m11e`, which 1.0 cannot carry. This change
takes eight that decide what a shipped game holds and how it meets a player's machine.

Reading them against the tree found defects, not only missing tests:

- A packaged game carried no licence text for the libraries inside it.
- The world game linked xatlas, Recast, the glTF importer and the texture encoder, and compressed its
  ground textures again at every load.
- Backspace, the arrows and copy and paste did nothing in a text field of a played game, and the
  platform's clipboard was reachable from nowhere.
- An interface was laid out again only when an element changed: a resized window, or one moved to a
  screen of another scale, kept the old layout.
- Touch, pen, pinch, key repeats, modifiers and layout characters were dropped at the platform.
- Two dependencies were in the manifest with no change that evaluated them (see design.md).

## What changes

- **Notices**: `cy_ships(<executable>)` works out what a game links and compiles in the licences of
  exactly that. `cy::attribution::notices()` reads them, `<game> --licences` prints them, and
  `just package` ships them as `licences.txt`.
- **Footprint**: the configure refuses a game that reaches a tool-time dependency, naming the route,
  and the build refuses a linked binary that holds such code. `tools/import`, `src/navigation`, the
  plants, the RTS map and the authored world's ground are split into what a game reads and what a
  cook writes. The world cook keeps compressed ground by content, so packaging again does not
  compress it again.
- **Policy**: `tools/deps/policy.py` checks licences, areas and the evaluating change of every entry.
- **Input**: raw streams for keys, contacts and pinches beside the control events, and touch controls
  an action can bind.
- **System integration**: clipboard text and images, file and message dialogs, cursors, input-method
  placement, keep-awake and status items on `DisplayServer`, implemented over SDL3.
- **`cy::ui-platform`**: `FileChooser` (the desktop's dialog, or the toolkit's own),
  `SystemClipboard`, and the window's scale into the layout.
- **Played games**: text fields are edited, and copy and paste with the desktop.

## Not in this change

Left open, with what each needs, in `tools/roadmap/requirements-coverage.toml`: the health model,
graphics-device diagnostics, a CI container, a patching mechanism, and the other fifteen.

## Impact

No C ABI change: a Swift module cannot read the notices itself, and its host shows them. A game's
CMake calls `cy_ships`. A program that bakes navigation calls `navigation::use_recast()` and links
`cy::navigation-recast`. A game that reads cooked content links `cy::import-content`, not
`cy::import`. The world package's ground images are `.cylayer` records, so a world must be cooked
again.
