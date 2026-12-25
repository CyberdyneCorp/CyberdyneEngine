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
| `worlds/yard.cyworld` | The world, as the editor saved it |
| `author.cyscript` | The editor commands that make it; `just author-playable-world` runs them |
| `game/Walker.swift` | The player: a character, moved by `move`, `sprint` and `jump`, and a camera behind it |
| `game/GateButton.swift` | Counts what strikes the plate, and raises the gate by its velocity |
| `game/Beacon.swift` | Turns, and hurries when the player is near |
| `game/audio/` | The mixer, four cues and their clips: steps, the plate struck, the hoist while the gate moves, and wind. Synthesised by [`make_yard_sounds.py`](../../../tools/content/make_yard_sounds.py); see [`PROVENANCE.md`](game/audio/PROVENANCE.md) |
| `game/Lair.swift` | A trigger volume: the player who comes in carries the relic |
| `game/Guard.swift` | Stands until the relic is moved, then finds its way to the player over the baked mesh |
| `navigation.cyscript` | What the editor's bake recorded, as commands; written by `just author-playable-world` |
| `navigation/*.cynavmesh` | The baked mesh |
| `export/yard.cyground` | What the packager is given, kept so that the tests need no editor to have it |

WASD or the left stick to walk, the mouse, arrows or right stick to look, Space to jump, Shift to sprint.
The shapes are grey because a material made in the editor is a graph, and a packaged world has no shader
compiler to build one with.
