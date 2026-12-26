# playable — a level with a player

A project for the editor, and the smallest whole game made in it: a road over a meadow, a pit, crates, a gate
and a player. Push the crate into the plate and the gate opens; go through it and carry off the relic, and a
guard comes round its wall and between the trees for you.

![The relic is carried and the guard has come round the wall and past a fir](../../../docs/design/images/packaged-playable-guard.png)

```
just run-editor-live --project samples/17-authored-world/playable --world worlds/yard.cyworld      open it
just package world linux --profile dev --project samples/17-authored-world/playable --world worlds/yard.cyworld
```

| File | What it is |
|---|---|
| `project.json` | Its name, version and icon, which the packaged game carries |
| `icon.png` | The icon, drawn by [`make_yard_icon.py`](../../../tools/content/make_yard_icon.py) and so under the repository's own licence |
| `worlds/yard.cyworld` | The world, as the editor saved it |
| `author.cyscript` | The editor commands that make it; `just author-playable-world` runs them |
| `game/Walker.swift` | The player: a character, moved by `move`, `sprint` and `jump`, and a camera behind it |
| `game/GateButton.swift` | Counts what strikes the plate, and raises the gate by its velocity |
| `game/Beacon.swift` | Turns, and hurries when the player is near |
| `game/audio/` | The mixer, four cues and their clips: steps, the plate struck, the hoist while the gate moves, and wind. Synthesised by [`make_yard_sounds.py`](../../../tools/content/make_yard_sounds.py); see [`PROVENANCE.md`](game/audio/PROVENANCE.md) |
| `game/Lair.swift` | A trigger volume: the player who comes in carries the relic |
| `game/Guard.swift` | Stands until the relic is moved, then jogs to the player over the baked mesh, playing the rig `guard` |
| `characters/`, `effects/` | The guard, its animation graph, and the embers of a fire by the gate |
| `navigation.cyscript` | What the editor's bake recorded, as commands; written by `just author-playable-world` |
| `navigation/*.cynavmesh` | The baked mesh |
| `export/yard.cyground` | What the packager is given, kept so that the tests need no editor to have it |

WASD or the left stick to walk, the mouse, arrows or right stick to look, Space to jump, Shift to sprint.

## Materials

Each is a graph made in the editor: `materials/<name>.cymatcanvas` is what the graph editor opens, and
`<name>.cygraph` what the viewport and the packager compile.

| Material | On | Shows |
|---|---|---|
| `masonry` | The two walls and the guard's | An image, with its tiling and tint overridden on `RightWall` and `GuardWall` |
| `steel` | The gate and the relic | A metal, overridden as gold on the relic |
| `paint` | The three crates, the ball and the player | One graph, a colour and roughness for each object |
| `signal` | The plate | One colour, which needs no shader |
| `beacon` | The beacon | Light that pulses with time |

## The guard and the fire

`characters/guard.glb` is the third-person demo's soldier with the motion library's idle and jog, both
CC0 (`content/third-person/hero/PROVENANCE.md`). `characters/guard.cyanimgraph` is what the Animation panel
opens: a state for each, which `Guard.swift` changes between. Its rig is baked in
`.cy/cooked/animation/guard/`. The model's origin is the middle of the capsule that `Guard.swift` walks it as. `effects/embers.cyvfxdoc` is what the VFX graph opens. The
object `Embers` plays it with a `density` of its own.

| File | Written by | SHA-256 |
|---|---|---|
| `characters/guard.glb` | `tools/content/make_yard_guard.py` | `b376779d67b68cd4aa8ce72f12d7adea99785667521fd3089206168cdd237e8d` |
| `effects/embers.cyvfxdoc` | `tools/content/make_yard_effect.py` | `a430b1818953caaa24b982e691f940fd18ff0c434322e07b6fbbbdb2ee46c2dd` |

## The image

`textures/masonry.png` is `content/terrain/textures/masonry_albedo.png` at 512 pixels, CC0 from Poly Haven.
What was imported and baked is in `.cy/cooked/`, so the level packages from a clone.
