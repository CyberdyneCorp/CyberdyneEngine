# samples/12-rts — a strategy game made in the editor

![Two hundred soldiers on their way through the pass](../../docs/design/images/rts-army-through-the-pass.png)

`project/` is a project of the editor and all there is of the game: a map of 96 m with a ridge across it, a base in
each of two corners, and two hundred soldiers. It has no program of its own. Open it and press Play, or package it.

This is the first step of milestone M12's game. **You select soldiers and send them somewhere.** There is no
economy, no building, no fighting, no fog and no opponent: the red base is a place with nobody in it. Those are
the next steps.

```
just package world linux --project samples/12-rts/project --world worlds/ridge.cyworld     the game, packaged
just author-rts                                                                            make project/ again
just test-named rts_game --profile dev                                                     play it, headless
```

| To | Do |
|---|---|
| Select | Click a soldier, or drag a box. Shift adds one, or lets one go. F takes them all |
| Order | Right-click the ground. The banner stands where the last order pointed |
| Look | WASD, the arrows or the edges of the picture move the camera, the wheel zooms, Q and E turn it |

## What is where

| Part | What it is |
|---|---|
| `project/author.cyscript` | The whole map as editor commands: ground, ridge, road, paint, bases, walls, plants, soldiers, light, bake |
| `project/worlds/`, `project/navigation/`, `project/export/` | What the editor made of it. Never edited by hand: change the script and run `just author-rts` |
| `project/game/Commander.swift` | The player: what is selected, and the orders |
| `project/game/Selection.swift` | Which soldiers a click or a box takes. Knows nothing of the engine |
| `project/game/StrategyCamera.swift` | The camera's arithmetic: pan, zoom, turn, and the map's edge |
| `project/game/CommandScreen.swift` | The box, and the line that counts |
| `project/game/Soldier.swift` | One soldier: an agent that walks or stands |
| `project/game/input/actions.cyinput` | The game's own actions, and that the cursor is free |
| `play/take-the-pass.input` | A recorded hand: a box round the army, a pan, and an order to the other side of the ridge |

An order is one call, `NavAgent.move(_:to:spacing:)`. The two hundred follow one flow field, and no path is searched.

## What was authored, what was generated, and what the editor could not make

- **In the editor's own vocabulary**: the terrain, its paint and its road, the plants, the lights and sky, every
  object and its place, the navigation mesh, and the soldiers, one placed and copied into a grid.
- **Copied from `samples/17-authored-world`**: the soldier's model, rig and animation, and the masonry texture.
- **Generated outside it**: the project's icon.
- **Written by hand**: the Swift, the input actions, and the numbers in `author.cyscript`. A script names an
  entity by its identity, not its name, so those were computed.
- **Not possible yet**: soldiers in a team's colour (a posed model takes no material graph), soldiers made while the
  game runs (`Spawn` is not available to a project), and ground beyond the terrain's edge, where there is sky.

## What it costs

`openspec/changes/order-an-army-in-an-authored-game/evidence/cost.txt` has the measurements, at 1080p with the two
hundred in view.

## Tests

`smoke.rts_game` (`tools/ship/test_rts_game.py`): the project is what its script makes; it is packaged; the
recorded hand selects all two hundred and sends them through the pass, where every one arrives, none having stood in
a wall; and a second run gives the same digest over every tick, and so does the editor's Play mode.
`smoke.rts_game_controls`: a click takes one soldier, Shift adds and lets go, and F takes all; and the camera moves,
turns, zooms and stops at the edge of the map.

## What you will notice

- The last to arrive take a while. Of two hundred sent through the pass, 162 stand 22 seconds after the order and
  the last one after 35, or 42 at the worst: they go round those who stand.
- The ground ends at the edge of the map, with sky behind it. More of it would cost the soldiers their shadows, as one
  shadow map covers the whole world.
- Soldiers avoid each other by steering, so in the pass they brush past one another.
- A soldier hidden by others is hatched when it is selected, which is busy in a dense crowd.
- In a window whose shape is not the picture's there are bars at the sides: the picture keeps the shape it started with.
