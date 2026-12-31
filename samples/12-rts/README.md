# samples/12-rts — a strategy game made in the editor

![A barracks going up, with workers at the gold and the timber](../../docs/design/images/rts-economy.png)

![The army at the red camp: arrows in the air, bars over the hurt, two control groups, and the minimap with the attack on it](../../docs/design/images/rts-red-camp.png)

![The title, with a match to go on with](../../docs/design/images/rts-menu.png)

![The camera as far away as it goes: before, sky past the map's edge and black where nobody has been; now, hills and woods in a dim haze](../../docs/design/images/rts-round-the-map.png)

`project/` is a project of the editor and all there is of the game: a map of 96 m with a ridge across it, a base in
each of two corners, and gold and timber beside both, with hills and woods all round it. It has no program of its own. Open it and press Play, or package
it.

**You play a match against the computer.** Each side begins with a keep, two towers, eight workers and four soldiers.
You have workers dig gold and fell timber, build barracks and storehouses, train soldiers, archers and more workers, and
send them through the pass. Red does the same, by the same rules, and comes for you. **Whoever has no keep and no
finished barracks left has lost**, and when neither side has anybody who fights nor the means to get one, it is a draw.
You see what your own side sees: the rest of the map is under the fog of war. **Where nobody of yours has been is a dim,
blue haze**: the hills, the woods, and the gold and timber on it show through, and neither a unit nor a building of the
enemy does.

The project has two worlds. `worlds/match.cyworld` is the match, with the menu before it. `worlds/ridge.cyworld` is the same map with two hundred
soldiers and forty workers of yours before a garrison of seventy-two, and nobody plays red: what the recorded hands and
the measurements of the earlier steps need. It has no menu and starts at once, as the match does with
`CY_RTS_START=match` in the environment.

```
just package world linux --project samples/12-rts/project --world worlds/match.cyworld     the game, packaged
just author-rts                                                                            make project/ again
just test-named rts_ --profile dev                                                         play it, headless
python3 tools/content/make_rts_models.py --originals <dir>                                 the soldiers, workers and buildings again
python3 tools/content/make_rts_kit.py                                                      the gold, the timber and the scaffolds
```

| To | Do |
|---|---|
| Begin | Continue goes on with the last save. New match begins one against the level that is marked. The mouse, or the arrows and Enter |
| Pause | Escape, when no plan is in hand, and Escape or Resume to go on. Save, Load, Settings, Main menu and Quit are there too |
| Select | Click a unit, or drag a box: with soldiers in it, it takes only them. Shift adds one, or lets one go. F takes every soldier, G every worker |
| Order | Right-click the ground. The banner stands where the last order pointed. On the hills round the map, that is the nearest place on it |
| Attack | Right-click an enemy, a unit or a building. With Control and a right click on the ground they go there and fight whoever they meet on the way |
| Stop, hold | X: they stand, and go after whoever comes near. C: they stand whatever happens, and fight whoever comes in reach |
| Gather | Select workers and right-click gold or timber. They dig, carry it to the nearest keep or storehouse, and go back until there is none left near |
| Build | Select workers, press B for a barracks or H for a storehouse, or its button. Its plan follows the pointer, green where it may stand and red where not. Click to place it and pay. The right button or Escape lets go of it |
| Help build | Select workers and right-click the building. On one that is finished, those who carry something bring it |
| Train | Click the barracks and press T for a soldier or R for an archer, or click the keep and press T for a worker, or use the buttons. Right-click where they should go |
| Keep a group | Control and a number from 1 to 9 makes the selected a group, and Shift and the number adds them to it. The number selects it, and pressed twice it takes the camera there. Who falls leaves it |
| Choose the opponent | F1, F2 and F3, or the buttons at the top right: easy, normal, hard. At any time; it is kept for the next match |
| Go on after the end | Play again, or Enter, begins the match as it began the first time. Main menu goes back to the title. Quit closes the packaged game; in the editor, press Stop |
| Look | WASD, the arrows or the edges of the picture move the camera, the wheel zooms, Q and E turn it |
| Use the minimap | The left button takes the camera there, and along while it is held. The right button gives the selected the order it gives on the map there: go, with Control go and fight, gather, or attack the building that stands there |

**A match can be saved** in four slots, from the pause. The game also saves it by itself every two minutes, and when you
leave for the main menu, quit or close the window. Each save shows its date, the opponent's level and the time played, and goes on exactly
where it was: the same orders, queues, fog and thoughts of the opponent. A file that is damaged, or was saved by another
version of the game or on another map, is refused in words and costs you nothing. The files are `autosave.cyridge` and
`slot-1.cyridge` to `slot-4.cyridge`, in the folder the game keeps for its player. The editor's
Play saves nothing. When a match is won or lost its last autosave stays, for whoever wants to try the end again.

![The saves](../../docs/design/images/rts-saves.png)

**The minimap** in the lower right corner has north up. Blue is yours, orange is red's, yellow is gold and brown is
timber. Ground nobody of yours has seen is black, and what they do not see now is darker. An enemy's unit is on it while
you see it, and a building from when you first did until you see that it is gone. The white lines are what the camera
sees. A ring closes in where somebody of yours is attacked.

**You hear** what happens near to where you look, from its direction: swords, bows, arrows that hit, cries, picks, axes
and hammers, and a building that falls. The fog hides sounds as well. Wherever you look, you hear that a building is
finished or a unit trained, and a horn when somebody is attacked out of your sight. The volumes of effects and of music
are those of the game's settings.

What cannot be done is said in words at the top: what is lacking and how much, or why a building may not stand there.
In the editor's Play, Escape gives the mouse back to the editor, so let go of a plan with the right button. The pause does
not open there.

| | Gold | Wood | Work or time |
|---|---|---|---|
| At first | 300 | 300 | |
| Barracks, trains soldiers and archers | 100 | 150 | 40 s of one worker, 7 s of the six that find room |
| Storehouse, takes what is gathered | | 100 | 25 s of one worker |
| Soldier | 60 | 20 | 4 s |
| Archer | 40 | 50 | 4.7 s |
| Worker, from the keep | 50 | | 5 s |

| | Health | Armour | Damage | Every | Reach | Sees |
|---|---|---|---|---|---|---|
| Soldier | 60 | 2 | 10 | 1 s | 0.8 m | 10 m |
| Archer | 40 | | 8 | 1.5 s | 9 m | 11 m |
| Worker | 30 | | | | | 9 m |
| Tower | 500 | 5 | 16 | 1.2 s | 12 m | 12 m |
| Keep | 1500 | 5 | | | | 14 m |
| Barracks, storehouse | 600 | 5 | | | | 14 m |

These are exports of `Soldier`, `Worker` and `Building`: change them in the inspector. A hit takes the damage less the
armour, at least one point. Enemies never pass through each other, so a line of soldiers holds a pass. An arrow follows
whom it was shot at and hits when it gets there. It flies in an arc, over walls and buildings alike.

"Sees" is how far one looks for somebody to fight. The fog opens a few metres further round a unit, and 14 m round a
building. What was seen once and is out of sight is dimmed, with its buildings; enemies there are neither drawn nor to
be clicked. A building starts with a tenth of its health and gains the rest as it is built. Whoever is hurt has a bar
over them, blue or red.

A load is 10, and digging it takes 2.5 seconds. A side has 300 units at most, and a building trains 8 in a row.

## The opponent

It is a player like you: it gives the same orders to the same `Quartermaster`, pays the same prices from a stock that its
own workers fill, and has the same limit of units. **It knows what its side sees or has seen**, and nothing else
(`Sightings.swift` is the only file of it that asks about you, and it asks the fog first). It keeps its workers busy and
replaces them, builds a barracks, then storehouses where the way is long and more barracks when it is rich, trains
soldiers and archers, sends a scout now and then, and musters its army before the keep. The army sees off who comes near,
goes out when it is large enough, turns back from an enemy it cannot take, and goes with more the next time. When it has
waited long, it goes with half of that, and after twice as long with whom it has.

How good it is, is a node of the map with a `Temper` on it. Change the numbers in the inspector:

| | Easy | Normal | Hard |
|---|---|---|---|
| Thinks every | 2.5 s | 1 s | 0.4 s |
| Workers, barracks it wants | 12, 1 | 20, 2 | 24, 4 |
| Trains in a row, in each building | 1 | 2 | 3 |
| Goes out with | 14 | 22 | 28 |
| Goes with half of that after | 150 s | 100 s | 70 s |
| Turns back from an enemy so many times as strong | 3.5 | 2 | 1.5 |
| Scouts every | 70 s | 40 s | 25 s |

What it does follows from the state, the tick and its `seed`: the same match every time you do the same. Normal beat
easy in 16 matches of 16 and hard beat normal in 13 of 16, from either side
(`openspec/changes/surround-the-rts-map/evidence/fairness.txt`).

**The map favours neither side**, as far as 64 matches between equals, with the seeds exchanged, can say: blue won 31, red
31, and 2 were drawn (`openspec/changes/surround-the-rts-map/evidence/fairness.txt`). Keeps, towers, gold and timber are
mirrored through the middle; the ridge's noise, the old walls and the trees are not. A match between equals takes 4 to 12
minutes, and up to 22 when all the gold goes first.

## What is where

| Part | What it is |
|---|---|
| `project/author.cyscript` | The whole map as editor commands: ground, ridge, road, paint, bases, walls, plants, soldiers, workers, gold, timber, buildings, light, bake |
| `project/match.cyscript` | The match, written from it by `tools/content/make_rts_match.py`: the same ground, and other units |
| `project/worlds/`, `project/navigation/`, `project/export/` | What the editor made of it. Never edited by hand: change the script and run `just author-rts` |
| `project/characters/` | A swordsman, an archer and a worker with their motions, each in both colours, made by `tools/content/make_rts_models.py` from the work of others. [Where they came from](project/models/PROVENANCE.md) |
| `project/models/` | The buildings with their plans, by the same tool; and their scaffolds, gold, timber, loads and the arrow, by `tools/content/make_rts_kit.py` |
| `project/game/Commander.swift` | The player: what is selected, the plan in hand, and the orders |
| `project/game/Orders.swift` | What may be asked of a side, and how it is done: march, attack, stop, gather, build, train. For any player, a person or not |
| `project/game/Realm.swift` | What a side has: stock, units, buildings, and what it was last told |
| `project/game/Worker.swift`, `Source.swift` | One who gathers and builds, and what there is to gather, with its twelve places to stand |
| `project/game/Building.swift` | The kinds of building with their prices, the labour that raises one, and training |
| `project/game/Site.swift`, `Footprint.swift` | Where a building may stand, and its plan in green and red |
| `project/game/Match.swift`, `MatchScreen.swift` | When it is over and who has won, the screen that says so, and the choice of an opponent |
| `project/game/Session.swift` | What the world was started for, the menu, a new match or a saved one, and how a saved one comes back |
| `project/game/Menu.swift`, `MenuScreen.swift` | The title, the pause, the saves, the settings and the question before a match is lost |
| `project/game/Archive.swift` | What a behaviour knows, as bytes. One function of each, `keep(in:)`, both writes and reads |
| `project/game/SaveFile.swift`, `Saves.swift` | The file of a match and what is refused, and the slots |
| `project/game/Opponent.swift` | The player who is not a person: one small step of a thought in each tick, and what the world shows of it |
| `project/game/Sightings.swift` | What a side has seen of the other |
| `project/game/Steward.swift`, `Marshal.swift` | Its economy, and its army and scouts |
| `project/game/Temper.swift` | How good it is, in numbers, and its dice |
| `project/game/Selection.swift` | Which units a click or a box takes. Knows nothing of the engine |
| `project/game/StrategyCamera.swift` | The camera's arithmetic: pan, zoom, turn, and the map's edge |
| `project/game/CommandScreen.swift` | The stock, the buttons, what the player is told, the box, and the line that counts |
| `project/game/Soldier.swift`, `Gait.swift` | One soldier or archer with what it fights with, and how anybody walks, stands and turns |
| `project/game/Motion.swift` | What a unit is seen to do: the motion that goes with what it is at |
| `project/game/Fallen.swift` | The body of whoever falls: it goes down, lies there for a while and is gone. Nothing in the rules knows of it |
| `project/game/Minimap.swift` | The minimap: what it shows, by the fog, and which place a point of it is |
| `project/game/ControlGroups.swift` | The units under each number. Knows nothing of the engine |
| `project/game/Soundscape.swift` | What of all that happens the player hears: near enough, seen by their side, and not too many at once; and the music |
| `project/game/Sounds.swift` | The kinds of noise, how many of each may sound and for how long, and where a voice is put for a camera high above. Knows nothing of the engine |
| `project/game/audio/` | The clips, their cues with a volume for each, and the mixer with a bus for the map, the interface and the music. [Where they came from](project/game/audio/PROVENANCE.md) |
| `project/game/input/actions.cyinput` | The game's own actions, and that the cursor is free |
| `play/take-the-pass.input` | A recorded hand: a box round the army, a pan, and an order to the other side of the ridge |
| `play/storm-the-keep.input` | The third: attack the red base, bring the keep and the towers down and walk on through where the keep stood |
| `play/found-a-barracks.input` | Another: gather, build a storehouse and a barracks, train two soldiers and an archer and send them |

An order is one call, `Combatant.order(_:_:spacing:)`. The two hundred follow one flow field, and no path is searched.
Whom they see, chase and strike on the way is the engine's ([the guide](../../docs/guides/rts-combat.md)); the game
gives the numbers, turns them to face whom they fight, and removes who has fallen.

**What you see follows from what happens, and never the other way.** In every step a unit says what it is at, and its
motion goes with it: a blow, a shot or a stroke of a pick is seen in the step after it. Who falls is out of the fight, the
way and the count at once; the body that lies there is a node of its own, which nothing asks about.

**What the game makes, it copies from the map.** A barracks is a copy of `Barracks`, a node that stands hidden and
disabled in the middle of the map with its walls and its scaffold below it, and a soldier trained is a copy of
`Soldier`, with its model, animation, agent and behaviour (`Spawn.copy(of:)`). A building has a `NavObstacle`, so
whoever is on the way goes round it.

A worker at work passes through others, as one with a load must get home whoever stands about. Sent somewhere like a
soldier, it steps aside like one.

## What was authored, what was generated, and what the editor could not make

- **In the editor's own vocabulary**: the terrain, its paint and its road, the plants, the lights, sky and haze, every
  object and its place, the navigation mesh, and the soldiers and workers, one of each placed and copied into a grid.
- **Copied from `samples/17-authored-world`**: the masonry texture.
- **Generated outside it**: the project's icon, and the gold, the timber, the loads, the scaffolds and the arrow, by a
  script of the engine's. The music, by another.
- **Modelled by others**: the soldiers, archers, workers and buildings, from seven archives under CC0 1.0 from
  OpenGameArt, cut, joined, dyed and animated by `tools/content/make_rts_models.py` in Blender
  ([the record](project/models/PROVENANCE.md)).
- **Recorded by others**: the other sounds, pieces of nine recordings under CC0 1.0 from OpenGameArt, cut and levelled by
  `tools/content/make_rts_sounds.py` ([the record](project/game/audio/PROVENANCE.md)).
- **Written by hand**: the Swift, the input actions, and the numbers in `author.cyscript`. A script names an
  entity by its identity, not its name, so those were computed.
- **Not possible yet**: a posed model takes no material graph, so
  the sides' colours are imported materials, one for each kind of unit and side. It has one level of detail too.

## Adding something to the game

What decides the match and is no export of its behaviour has to be written in the behaviour's `keep(in:)`, or a saved
match goes on differently; `smoke.rts_saves` compares the two. When what is kept changes, raise the version in
`SaveFile.swift`: older saves are then refused.

## What it costs

`openspec/changes/order-an-army-in-an-authored-game/evidence/cost.txt` has the measurements, at 1080p with the two
hundred in view, and `openspec/changes/gather-and-build-in-an-authored-game/evidence/cost.txt` with the economy at work.
`openspec/changes/fight-in-an-authored-game/evidence/cost.txt` has a battle of two hundred a side, and
`openspec/changes/play-against-an-opponent/evidence/cost.txt` a late match and the opponent's own ticks.
`openspec/changes/hear-and-read-the-battle/evidence/cost.txt` has what the sounds and the minimap add,
`openspec/changes/menu-and-saves/evidence/cost.txt` what saving and loading take,
`openspec/changes/surround-the-rts-map/evidence/cost.txt` the hills round the map, and
`openspec/changes/dress-the-rts-armies/evidence/cost.txt` the models.

**The bounced light stays off on this map.** It could be switched on, with a "Global Illumination" node: what the fog of
war hides does not show in it ([the guide](../../docs/guides/global-illumination.md), "Light and the fog of war"), and it
costs half of what it did. But it hardly changes the picture. Played through a founding, a march and the fight at the
pass, with it and without it, the pictures differ by 0.1 to 1 of 255 levels on average, and by more than 8 in at most
one pixel of 160. What does change is the inside of the keep, the gold and the scaffold, which get a little lighter. The
ground and the painted plants, which fill the picture, take the light but are not in it: no green comes off the grass
onto a wall. For that it asks 4.2 ms of the graphics card at 1080p with 240 marching, or 2.9 at half resolution, and
about 0.5 of the processor, on a card at half its clock
(`openspec/changes/price-the-gi-for-a-map/evidence/cost.txt`).

![The base without the bounced light, and with it](../../docs/design/images/gi-rts-off-on.png)

## Tests

`smoke.rts_game` (`tools/ship/test_rts_game.py`): the project is what its script makes; it is packaged; the
recorded hand selects all two hundred and sends them through the pass, where every one arrives, none having stood in
a wall; and a second run gives the same digest over every tick, and so does the editor's Play mode.
`smoke.rts_game_controls`: a click takes one soldier, Shift adds and lets go, and F takes all; and the camera moves,
turns, zooms and stops at the edge of the map; from every corner of it, as far away as it goes and all the way round, no
corner of the picture is past the end of the ground, in a window of 21:9 or of 32:9 either; and an order given on the hills goes to
the nearest place on the map.
`smoke.rts_game_economy` (`tools/ship/test_rts_economy.py`): the other hand gathers, is refused a building, builds two,
and trains two soldiers and an archer and sends them. At eleven moments the stock is what was dug less what is carried
and paid, to the piece, nobody is inside a building, and what goes up has the health its labour gave it. Again the same
digest twice, and in Play.

`smoke.rts_game_battle` (`tools/ship/test_rts_battle.py`): the third hand storms the red base. Its whole
garrison falls and some of blue, the keep and then the towers beside it go, the army walks through
where the keep stood, and C holds it.

`smoke.rts_looks` (`tools/ship/test_rts_looks.py`): three swordsmen against three, three archers against three, and a side
at its work, looked at in every step. As many are seen to strike or to shoot as do, in the step after; who moves runs; who
works digs, chops or hammers, and has a load when a stroke ends; and who falls leaves a body of their kind and side,
which is gone five seconds later, workers too. Every model that is shown is packaged, and every unit and building has its own side's colour.

`smoke.rts_match` (`tools/ship/test_rts_match.py`): the match is what the map's script makes; the opponent beats a player
who does nothing, and everything it has was dug and paid for; the defeat is on the screen, Play again gives the same
match again, tick for tick, and Quit ends the package; the same in Play; and neither a building nor an attack gives away
what is under the fog.
`smoke.rts_duel`: a side with a storehouse and towers alone has lost, and one with a barracks has not; a few soldiers go
out in the end though their side wants more; and opponents of several seeds and levels against each other, each match to
an end in a set number of ticks, the stronger side winning, and a draw on a map with nothing in the ground.
`smoke.rts_fair_play`: until the opponent sees somebody it gives the same orders in the same ticks, wherever your units
stand and however many they are.

`smoke.rts_sound` (`tools/ship/test_rts_sound.py`): the storm is heard, every kind of noise of it, with few voices at once; the battle is the same in every value with a sound device and with none; at the red base, which nobody
of blue's has seen, red digs unheard and is not on the minimap; a fight out of the picture is a warning only; the player's
two volumes hold; and a button clicks and an order is confirmed, one that is refused not. In a copy of the game a crowd makes
every noise in every step: each kind has as many voices as it may and no more, and hidden ones who are nearer keep nobody
quiet. `smoke.rts_game_economy` hears the work, `smoke.rts_game_battle` the buildings that fall, and `smoke.rts_match` and `smoke.rts_duel` have the tunes of the end.
`smoke.rts_minimap`: the camera goes where the minimap is pressed and dragged, a right click there is an order, both also
in a window of another shape than the picture's; the player's own, the sources and the camera's view are on it; the
groups are made, added to, selected and visited, the dead leave them, and no number changes the opponent.

`smoke.rts_menu` (`tools/ship/test_rts_saves.py`): the game begins with its menu and the map stands still; New match is the
match of a game without one, against the opponent that was picked; Escape lets go of a plan and then pauses, and what is
pressed in the pause changes nothing; a volume is kept; in Play the menu works and Quit ends nothing; and on a map
without a menu Play again begins the match again.
`smoke.rts_saves`: a match that was saved is, 600 ticks on, the one that was never left; the autosave changes nothing,
closing the window saves too, and Continue finds it; and a game killed while it saves
leaves the old save.
`smoke.rts_saves_any_step`: a match that is saved in the very step in which somebody falls or a source is spent, or while the last
of a source is carried, is the one that was never left. `smoke.rts_save_files`: twelve files that are no save of this game, or do not
know everybody who is there, are refused in words. The other smokes of the match begin with `CY_RTS_START=match`.

## What you will notice

- In the pause's pages Escape resumes the match, and Back goes a page back.
- After a load, whoever walks begins the step anew, and whoever fights or works is seen to again from their next stroke,
  which decides nothing.
- Who falls lies there for four seconds, sinks into the ground and is gone. Nobody goes round them, and they cannot be
  clicked. A building that falls is gone at once, with its sound, and leaves no ruin.
- A building goes up in one piece, so its flag shows first and its roof before its walls.
- Saves made before the soldiers had their own models are refused, as those of another version.
- A wall does not stop an arrow, and arrows are drawn larger than they would be, to be seen from the camera's height.
- The fog limits what you see and click, not whom units fight: they go by how far each of them sees.
- A building may not stand where units are, nor on ground your side does not see just now.
- Those sent at a unit that gets out of sight go to where it was last seen.
- The opponent does not hunt your workers, burn storehouses first or use the walls. It goes for the nearest building it
  knows of, with everybody at once.
- All who walk share a tick's time for finding ways, so a crowd that sets off can hold up somebody else by a tick or two.
- When the one they were sent to attack has fallen, everybody goes to that place and fights whoever they meet.
- On the ridge, the barracks and the storehouse of the red side are only there to be razed.
- The last to arrive take a while. Of two hundred sent through the pass, 125 stand 22 seconds after the order and
  the last one after 37: they go round those who stand.
- Of many swords at once you hear a few, those nearest to where you look. Loudness goes by that too, and not by how high
  the camera is, but for a little.
- An order that is refused, for want of gold or of room, has no sound. The words at the top say why.
- The theme is 32 seconds long and goes round.
- On the minimap those who stand together are one mark, and it is drawn ten times a second.
- Nobody goes to the hills round the map: the navigation mesh, the minimap and the orders end with its 96 m. The ground
  goes on for 156 m more on every side. In a window wider than 16:9 the camera does not go as far away as in others, as
  its corners would see past that.
- From high up the shadows are softer than they are close by: 13 cm a texel from as far away as the camera goes, 7 where the
  game starts, 2 or 3 near the ground.
- A match takes about a second longer to load, and 330 MB more memory, than when the ground ended with the map.
- Workers who gather walk through soldiers and each other. Whoever else is stopped by a crowd that stands waits a
  second and walks through it: a recruit whose way is behind the army does so at the door.
- Units that stand set off about a tenth of a second after an order across the map, while the way across the map is searched for.
- Placing a building takes one tick of 3 to 4 ms in the dev profile, where one is 1.5 otherwise.
- A plan is red while anybody crosses the ground under it, your own workers too.
- Soldiers avoid each other by steering, so in the pass they brush past one another.
- A soldier hidden by others is hatched when it is selected, which is busy in a dense crowd.
- In a window whose shape is not the picture's there are bars at the sides: the picture keeps the shape it started with.
