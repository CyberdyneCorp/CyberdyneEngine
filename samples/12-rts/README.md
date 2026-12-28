# samples/12-rts — a strategy game made in the editor

![A barracks going up, with workers at the gold and the timber](../../docs/design/images/rts-economy.png)

`project/` is a project of the editor and all there is of the game: a map of 96 m with a ridge across it, a base in
each of two corners, gold and timber beside both, a hundred and forty soldiers, sixty archers and forty workers. It has no program of its
own. Open it and press Play, or package it.

**You send soldiers through the pass. You have workers dig gold and fell timber, build a barracks and a storehouse, and
train more of either. You storm the red base**, where twelve soldiers, eight archers, two towers and a keep defend
themselves, **and raze it.** Red has no economy and no player yet, nobody wins, and there is no fog, no arrow to be seen
and no health bar. Those are the next steps of milestone M12's game.

```
just package world linux --project samples/12-rts/project --world worlds/ridge.cyworld     the game, packaged
just author-rts                                                                            make project/ again
just test-named rts_game --profile dev                                                     play it, headless
python3 tools/content/make_rts_kit.py                                                      the models again
```

| To | Do |
|---|---|
| Select | Click a unit, or drag a box: with soldiers in it, it takes only them. Shift adds one, or lets one go. F takes every soldier, G every worker |
| Order | Right-click the ground. The banner stands where the last order pointed |
| Attack | Right-click an enemy, a unit or a building. With Control and a right click on the ground they go there and fight whoever they meet on the way |
| Stop, hold | X: they stand, and go after whoever comes near. C: they stand whatever happens, and fight whoever comes in reach |
| Gather | Select workers and right-click gold or timber. They dig, carry it to the nearest keep or storehouse, and go back until there is none left near |
| Build | Select workers, press B for a barracks or H for a storehouse, or its button. Its plan follows the pointer, green where it may stand and red where not. Click to place it and pay. The right button or Escape lets go of it |
| Help build | Select workers and right-click the building. On one that is finished, those who carry something bring it |
| Train | Click the barracks for soldiers, or the keep for workers, and press T or the button. Right-click where they should go |
| Look | WASD, the arrows or the edges of the picture move the camera, the wheel zooms, Q and E turn it |

What cannot be done is said in words at the top: what is lacking and how much, or why a building may not stand there.
In the editor's Play, Escape gives the mouse back to the editor, so let go of a plan with the right button.

| | Gold | Wood | Work or time |
|---|---|---|---|
| At first | 300 | 300 | |
| Barracks, trains soldiers | 100 | 150 | 40 s of one worker, 7 s of the six that find room |
| Storehouse, takes what is gathered | | 100 | 25 s of one worker |
| Soldier | 60 | 20 | 4 s |
| Worker, from the keep | 50 | | 5 s |

| | Health | Armour | Damage | Every | Reach | Sees |
|---|---|---|---|---|---|---|
| Soldier | 60 | 2 | 10 | 1 s | 0.8 m | 10 m |
| Archer | 40 | | 8 | 1.5 s | 9 m | 11 m |
| Worker | 30 | | | | | |
| Tower | 500 | 5 | 16 | 1.2 s | 12 m | 12 m |
| Keep | 1500 | 5 | | | | |

These are exports of `Soldier`, `Worker` and `Building`: change them in the inspector. A hit takes the damage less the
armour, at least one point. Enemies never pass through each other, so a line of soldiers holds a pass.

A load is 10, and digging it takes 2.5 seconds. A side has 300 units at most, and a building trains 8 in a row.

## What is where

| Part | What it is |
|---|---|
| `project/author.cyscript` | The whole map as editor commands: ground, ridge, road, paint, bases, walls, plants, soldiers, workers, gold, timber, buildings, light, bake |
| `project/worlds/`, `project/navigation/`, `project/export/` | What the editor made of it. Never edited by hand: change the script and run `just author-rts` |
| `project/models/` | The buildings, their scaffolds and plans, gold, timber, hats and loads, made by `tools/content/make_rts_kit.py` |
| `project/game/Commander.swift` | The player: what is selected, the plan in hand, and the orders |
| `project/game/Orders.swift` | What may be asked of a side, and how it is done: march, attack, stop, gather, build, train. For any player, a person or not |
| `project/game/Realm.swift` | What a side has: stock, units, buildings, and what it was last told |
| `project/game/Worker.swift`, `Source.swift` | One who gathers and builds, and what there is to gather, with its twelve places to stand |
| `project/game/Building.swift` | The kinds of building with their prices, the labour that raises one, and training |
| `project/game/Site.swift`, `Footprint.swift` | Where a building may stand, and its plan in green and red |
| `project/game/Selection.swift` | Which units a click or a box takes. Knows nothing of the engine |
| `project/game/StrategyCamera.swift` | The camera's arithmetic: pan, zoom, turn, and the map's edge |
| `project/game/CommandScreen.swift` | The stock, the buttons, what the player is told, the box, and the line that counts |
| `project/game/Soldier.swift`, `Gait.swift` | One soldier or archer with what it fights with, and how anybody walks, stands and turns |
| `project/game/input/actions.cyinput` | The game's own actions, and that the cursor is free |
| `play/take-the-pass.input` | A recorded hand: a box round the army, a pan, and an order to the other side of the ridge |
| `play/storm-the-keep.input` | The third: attack the red base, bring the keep down and walk on through where it stood |
| `play/found-a-barracks.input` | Another: gather, build a storehouse and a barracks, train three soldiers and send them |

An order is one call, `Combatant.order(_:_:spacing:)`. The two hundred follow one flow field, and no path is searched.
Whom they see, chase and strike on the way is the engine's ([the guide](../../docs/guides/rts-combat.md)); the game
gives the numbers, turns them to face whom they fight, and removes who has fallen.

**What the game makes, it copies from the map.** A barracks is a copy of `Barracks`, a node that stands hidden and
disabled in the middle of the map with its walls and its scaffold below it, and a soldier trained is a copy of
`Soldier`, with its model, animation, agent and behaviour (`Spawn.copy(of:)`). A building has a `NavObstacle`, so
whoever is on the way goes round it.

A worker at work passes through others, as one with a load must get home whoever stands about. Sent somewhere like a
soldier, it steps aside like one.

## What was authored, what was generated, and what the editor could not make

- **In the editor's own vocabulary**: the terrain, its paint and its road, the plants, the lights, sky and haze, every
  object and its place, the navigation mesh, and the soldiers and workers, one of each placed and copied into a grid.
- **Copied from `samples/17-authored-world`**: the soldier's model, rig and animation, and the masonry texture.
- **Generated outside it**: the project's icon, and the models of the economy, by a script of the engine's. No model was
  downloaded.
- **Written by hand**: the Swift, the input actions, and the numbers in `author.cyscript`. A script names an
  entity by its identity, not its name, so those were computed.
- **Not possible yet**: units in a team's colour (a posed model takes no material graph), and ground beyond the
  terrain's edge, where there is sky.

## What it costs

`openspec/changes/order-an-army-in-an-authored-game/evidence/cost.txt` has the measurements, at 1080p with the two
hundred in view, and `openspec/changes/gather-and-build-in-an-authored-game/evidence/cost.txt` with the economy at work.
`openspec/changes/fight-in-an-authored-game/evidence/cost.txt` has a battle of two hundred a side.

## Tests

`smoke.rts_game` (`tools/ship/test_rts_game.py`): the project is what its script makes; it is packaged; the
recorded hand selects all two hundred and sends them through the pass, where every one arrives, none having stood in
a wall; and a second run gives the same digest over every tick, and so does the editor's Play mode.
`smoke.rts_game_controls`: a click takes one soldier, Shift adds and lets go, and F takes all; and the camera moves,
turns, zooms and stops at the edge of the map.
`smoke.rts_game_economy` (`tools/ship/test_rts_economy.py`): the other hand gathers, is refused a building, builds two,
and trains three soldiers and sends them. At eleven moments the stock is what was dug less what is carried and paid,
to the piece, and nobody is inside a building. Again the same digest twice, and in Play.

`smoke.rts_game_battle` (`tools/ship/test_rts_battle.py`): the third hand storms the red base. All of red falls and some
of blue, the towers and the keep go with their roofs, the army walks through where the keep stood, and X stops it.

## What you will notice

- Archers look like soldiers, and an arrow is not seen: a hit lands in the moment it is shot. A wall does not stop one.
- When the one they were sent to attack has fallen, everybody stands where they are.
- A barracks trains soldiers and no archers.
- A building that goes up has its whole health from the first moment.
- The last to arrive take a while. Of two hundred sent through the pass, 162 stand 22 seconds after the order and
  the last one after 35, or 42 at the worst: they go round those who stand.
- The ground ends at the edge of the map, with sky behind it. The haze softens the edge and does not hide it. More
  ground would cost the soldiers their shadows, as one shadow map covers the whole world.
- Workers who gather walk through soldiers and each other. Whoever else is stopped by a crowd that stands waits a
  second and walks through it: a recruit whose way is behind the army does so at the door.
- Units that stand set off about a tenth of a second after an order across the map, while the way across the map is searched for.
- Placing a building takes one tick of 3 to 4 ms in the dev profile, where one is 1.5 otherwise.
- A plan is red while anybody crosses the ground under it, your own workers too.
- Soldiers avoid each other by steering, so in the pass they brush past one another.
- A soldier hidden by others is hatched when it is selected, which is busy in a dense crowd.
- In a window whose shape is not the picture's there are bars at the sides: the picture keeps the shape it started with.
