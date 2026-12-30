# Surround the strategy map

## Why

The strategy game's ground ended with its 96 m map. Zoomed out over a base in a corner, half of the picture was sky, and
the land nobody had been to was a black plate with a straight edge against it. Its README gave the reason: more ground
would have cost the soldiers their shadows. `fit-sun-shadows-to-the-view` has taken that away.

## What changes

- **Hills and woods go on for 156 m past every edge of the played ground.** The played ground keeps its place, its size
  and its buildings, gold and timber. The navigation mesh, the minimap, the opponent and the orders end with it.
- **No camera the player can reach sees the end of the world.** The camera's farthest distance follows from the lens and
  the window: 70 m at 16:9 as before, and less in a wider window.
- **An order given on the hills goes to the nearest place on the map.**
- **Land nobody has been to is a dim, blue haze that its shape shows through**, in an authored world. The fog of war's
  style has a tint for it, zero by default, which is the black it was.
- The fog's grid is marked and counted only where units see, and a cell is packed for the graphics card only when it changes. Every
  cell is still looked at, and all of the texture is uploaded, in every frame. A mesh of more than a million triangles builds its
  collision tree in the faster of Jolt's two ways.

## Impact

- `samples/12-rts` (map scripts, worlds, navigation, the camera and the commander, tests, README, pictures),
  `src/rendering/fog_of_war`, `src/gameplay/fog`, `samples/05b-editor-window/runtime/war_fog.cpp`, `src/backends/physics-jolt`, the guides.
- A world packaged earlier has to be packaged again: the fog's shader has changed.
- What the black hid shows dimly: the ridge, the woods, and gold and timber. Units and buildings of the enemy do not.
- From as far away as the camera goes, a shadow on the map has 13 cm a texel, where one map of the smaller world had 8. From
  54 metres on it is so; nearer it is finer than before, 7 cm at the distance the game starts at and 2 to 3 close by.
- A quad of the ground is 0.4 m, where it was 0.25, and the relief and trees of the played ground are placed anew.
