# Lakes, rivers and diving

The waters of a world made in the editor that are not its [ocean](ocean.md): adding them, what each setting does, what they cost and
where they stop.

## Lakes and pools

![A lake under a mountain, from the editor's frame at 1920x1080](../design/images/authored-lake.png)

Create > Lake makes an ellipse of water and Create > Pool a box, any number of either. Over MCP it is `scene.create-lake`, with `shape`,
`at` and `size`:

```
scene.create-lake shape=ellipse at="205 40 212" size="156 1 134"
```

The object's height is the water's level. Its scale along x and z is its size in metres, and it turns about the vertical; the water lies
level however the object is tilted. **The ground makes the shore**: whatever stands above the level hides the water, so make the lake
wider than the hollow and let the terrain cut it. Where the ground is lower than the level at the outline's edge the water ends in a
straight cut, so end a lake there on purpose, at a dam or a river. The viewport outlines each lake.

| Field | | |
|---|---|---|
| `clarity_metres` | 0.2 to 100 | How far one sees through it. 0.5 is a pond, 8 a clean lake, 30 a spring |
| `silt` | 0 to 1 | 0 is clear and blue, 1 milky and green |
| `ripples` | 0 to 2 | How much of the wind's ripples it has. 0 is a mirror |
| `foam` | 0 to 1 | The foam along its shore |
| `caustic_strength` | 0 to 2 | The net of sunlight on its bed |
| `depth_metres` | 0 to 10000 | How far down it is water, for what asks whether something is in it |

- **The wind** is the world's `Wind`, or the breeze of a world without one. A wider lake has longer ripples. In still air it is flat.
- **Reflections** come from the picture. What is behind the camera, or hidden behind something nearer, is not in the water. Where a
  reflection leaves the picture it goes on with what the picture's edge has, and with the sky above that.
- **Fog** lies on it, and is in its reflections.
- **An ocean and lakes** can be in one picture. Lakes over each other are drawn farthest first.
- **It is a picture of water.** Nothing floats in it and no path avoids it: an authored world's ocean has no buoyancy and no navigation
  either. Paint the navigation around it, or put a collider where nobody should walk.

A lake that fills more than half of a 1920x1080 picture costs 1.1 to 1.2 ms on an RTX 5060. A world without one draws the same bytes as
before and pays nothing; one that is out of the picture costs only its read.

## Rivers

![A stream running down its cut into a lake, from the editor's frame at 1920x1080](../design/images/authored-river.png)

A river is a line of points on the ground, each with its water level, width, depth and speed. In the terrain panel choose **Rivers** and
work in the viewport:

- **Drag** a point along the ground; it keeps its height above it. Click the line to put a point in, click the ground past an end to add
  one there, and use **Remove point** for the chosen one. Each of these is one step to undo.
- The panel has the chosen point's **water level, width, depth and flow speed**.
- **Lay on ground** puts every point just above the terrain under it, and **Fill to depth** as far above it as it is deep.
- **Carve bed** cuts the bed out of the terrain under the river, as deep as each point's depth and a little wider than its water there,
  with the terrain's own brush, and twice cuts twice. It is one step to undo. A bed of more than 32 m is refused: over MCP, `deeper` below
  1 cuts a part of it. It is not done for you, for the ground may already have the bed.

Create > River makes a first one, and so does **New river**. Over MCP it is `scene.create-river`, whose `points` are
`x y z width depth speed` with `;` between them, and `terrain.river.carve`:

```
scene.create-river points="240 40 240 7 1 1.5; 236 31 290 6 1 1.8; 244 26 330 9 1.2 1.2"
terrain.river.carve terrain=<node> river=<node>
```

The rest is on the object, and is what a lake has (`clarity_metres`, `silt`, `ripples`, `foam`, `caustic_strength`).

- **It never runs uphill.** Its level is the lowest that any point above it has had. A point that stands higher than the one before it is
  where the ground hides the water.
- **It keeps its water.** Between points it runs faster where it is narrower or shallower than they say it is, and up to three times as
  fast where it falls steeply. It is white in its rapids and for some metres after them, and along its banks.
- **It joins what it meets.** Over a lake it takes the lake's level and fades into it, and it comes out of one the same way. It ends in the
  ocean where the sea is over its bed. Lead its last point into the water by about its own width; one that ends on dry ground fades out.
- A river has at most 256 points, and no fork: two rivers that meet are two objects.
- While a point is dragged its line moves and the water follows when it is let go.

A river that runs through the whole picture costs 1.1 to 1.4 ms at 1920x1080 on an RTX 5060, or nothing out of the picture. Lakes and
rivers have the sun's shadows on them.

## Under water

![Diving off the shore, from the editor's frame at 1920x1080](../design/images/authored-underwater.png)

Move the camera into a lake, a river or the ocean, in the viewport or in a game, and the picture is one from in the water:

- **Colour goes with the distance**, red first, by the water's own clearness, and it is darker the deeper one is.
- **The surface is a mirror from below but for a window overhead**, in which is the sky and what stands on the shore. Both ripple with it.
- **Half in**, there is one line where the surface crosses the glass, with a dark rim, and it goes with the waves.
- **The net of sunlight** lies on what is under water, with the water's `caustic_strength`.
- Fog stays above the water. Exposure and bloom work as in air. Particles lose their colour and fade with the distance.
- **Where a river ends in a lake or the ocean**, the one's clearness and colour go over into the other's as one swims along it.

A lake and a river need nothing for it. **An ocean has the field `underwater_view`**: Create > Ocean turns it on, and a world saved before
there was one is drawn as it was until it is turned on.

Under water a frame at 1920x1080 costs what it did or up to 0.5 ms more on an RTX 5060, for the surface is no longer drawn from above. Half
in it is 0.2 to 1.6 ms more. Out of the water it costs nothing.

What it does not have:

- What is above the surface is in the window only where the picture has it. Elsewhere in the window is the plain sky, without its clouds.
- Glass and other see-through models look as in air, foam is not seen from below, and particles above the surface are not seen from under
  it.
- From in one water no other is seen.
- No shafts of light, no bubbles, no drops on the glass, and sound is not muffled.

## Where it is held

| Suite | What it holds |
|---|---|
| `unit.editor_water_settings` | What is read from the world, the outlines, the clearness, the wind's ripples, a river's course, speeds and joins, which water an eye is in and how much of the picture, the Metal bindings |
| `smoke.editor_ocean` | The pictures on a device: the same bytes without one, under the ground and behind the camera; with an ocean; still and blown; a river that runs and breaks; shadows on the water; no history; the ocean, a lake and a river from below and half in; particles through the water and in the waves |
| `smoke.packaged_waters` | A windy level in a lake with an ocean and a river: the packaged game's picture is the viewport's, and its Play mode's, over the water and in it |
| The editor's tests | Creating, dragging, laying and carving, with undo, and that the world they save is the one the runtime reads |

`runtime/authored_lakes.h` and `runtime/authored_rivers.h` list the fields, `runtime/water_bodies.cpp` draws them, and the shader is
`samples/10-world/shaders/water_body.slang`. Under water it is `runtime/under_water.h`, `runtime/under_water_pass.cpp` and
`water_under.slang`.
