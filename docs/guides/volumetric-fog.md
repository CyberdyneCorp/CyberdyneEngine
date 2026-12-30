# Volumetric fog

How to put fog, mist and light shafts into a world made in the editor. The viewport, Play and the packaged
game draw the same fog. How it works inside is in [`src/rendering/fog/README.md`](../../src/rendering/fog/README.md).

![One camera and one exposure, with the fog off and on](../design/images/volumetric-fog-abbey-off-on.png)

*`worlds/abbey.cyworld` of [`samples/17-authored-world`](../../samples/17-authored-world/README.md), with the fog's
`enabled` off and on and nothing else changed. The sky on the left is black because the engine draws a sky only
with clouds, and this world has none; on the right the fog covers it. `just photograph-abbey` draws both.*

## 1. Add the fog

| To get | In the editor | As a command |
|---|---|---|
| Fog everywhere, thinner with height | Create or Select Volumetric Fog | `scene.create-fog` |
| Fog in one place: a pit, a doorway, a bank | Create Fog Volume, as a box, sphere, cylinder or cone | `scene.create-fog-volume shape=box at="0 1 0" size="12 2 12"` |

A world has one `VolumetricFog`. A volume is an object: move and turn it with the gizmo, and its scale is its size in
metres. Volumes work without a global fog, but a `VolumetricFog` that is not `enabled` turns all of them off.

Then give it something to show. **Fog is only as visible as the light in it is uneven.** A shaft needs a light, something
with a gap in it, and a darker place behind.

1. Turn the sun low, and put what has the gap between it and the camera. Fog scatters forward, so shafts are
   brightest when you look towards the light.
2. Add an exposure (`scene.create-exposure`). Lower `sky_stops` until the shade is dark. This matters most: under a
   noon sky's ambient light every fog is an even grey.
3. Only then change the visibility.

## 2. What the settings do

`VolumetricFog`:

| Setting | A new one has | What it does | Good starting values |
|---|---|---|---|
| `visibility_metres` | 400 | How far one sees through it at its base | 1000 haze, 100 to 150 a misty wood, 30 thick fog |
| `base_height_metres` | 0 | Below this height the fog is at its full density | The height of the ground |
| `falloff_height_metres` | 40 | Every so many metres higher it is about a third as dense | 5 to 10 lies low, 40 and more fills the sky |
| `albedo` | 0.95 | How much of the light it scatters and does not swallow | Leave it; 0.6 for smoke. Colour the light, not the fog |
| `anisotropy` | 0.2 | How much it scatters forward | 0.2 even, 0.6 to 0.8 for a glow round the sun and strong shafts |
| `noise_strength` | 0 | 0 is even fog, 1 is banks with clear air between | 0.6 to 0.9 for mist |
| `noise_scale_metres` | 12 | How wide the banks are | 4 to 7 beside a path, 12 and more in a landscape |
| `noise_speed` | 1 | Times the world's wind | 0 stands still |
| `max_distance_metres` | 500 | Where the fog's volume ends | As short as the scene allows: a shorter one is finer. 70 in the abbey |
| `quality` | medium | Section 6 | medium in a game, high or ultra for a picture |

`FogVolume` has the same visibility, albedo, anisotropy and noise, and:

| Setting | A new one has | What it does |
|---|---|---|
| `shape` | box | box, sphere, cylinder or cone |
| `edge_metres` | 1 | How softly it ends. Give a flat bank about half of its height |
| `emission` | 0 | Light of its own, for something magical or glowing |

At most 16 volumes are drawn at a time.

The abbey, as an example: visibility 120, falloff 9, anisotropy 0.75, noise 0.9 of 7 m, distance 70, a moon of 170 lux, EV 5.3
and `sky_stops` -15.5.

## 3. Lamps

Point and spot lights light the fog as they light the ground. Nothing has to be turned on.

- **A spot whose shadows are on is cut by what stands in its way**, in the air as on the ground. The eight spots that
  matter most in the picture have shadow maps; the others shine through walls.
- **Point lights have no shadows**, in the fog or outside it. Keep their `range` short of the next room.
- **A lantern takes two lights**: a spot pointing down for the cone, and a weak point light for the glow around it. Turn off
  the point's `casts_shadow`. Put the spot below the lantern's floor, or the lantern shades it.
- **Real brightness works.** Intensity is in candela, and 2000 to 3000 is a street lamp at EV 4 to 5. If a cone does not show,
  the fog around it is too bright: lower `sky_stops` or the sun, before you raise the lamp.
- Area lights are not in the fog.

### The glow of a lamp

The fog glows where light passes through it. The lamp itself, a flame or a bright edge of metal is only white until the world has a
**bloom**: Create > Bloom, or `scene.create-bloom`. A world has one, and it is saved with it.

![A lantern of the abbey, without a bloom and with one](../design/images/bloom-authored-off-on.png)
*The same frame without a `Bloom` and with one at its defaults. `just photograph-bloom` draws it; the abbey world itself has none.*

| Field | Default | What it does |
|---|---|---|
| `intensity` | 0.3 | How much of the light above the threshold is spread, 0 to 1. It is moved and not added: the lamp gives what glows. |
| `threshold_stops` | 0 | How bright something must be to glow, in stops above the picture's white, -8 to 8. It is a soft line: the glow starts a stop below it, faintly. |
| `scatter` | 0.7 | How far the glow reaches, 0 to 1. |

- **Nothing glows?** It is less than half as bright as white. Give the flame's material more emission, or lower `threshold_stops`; at
  -1 what is a quarter as bright as white glows a little too, and a pale sky with it.
- **By day, give the world an exposure or a threshold below 0.** At the exposure of a world without one, white is the brightest light the
  picture can hold, so even the brightest lamp gives only the faint glow of what is at the threshold.
- **It follows the exposure**, also an automatic one, and does not change what is metered.
- **It holds still.** The glow of a far, small lamp does not pulse as the camera moves. A lamp that is switched on, a flash or a lamp
  that comes out from behind a wall glows from its first frame.
- It costs 0.34 ms at 1920x1080 on an RTX 5060. A world without a bloom, or with `enabled` off, costs nothing and is the picture it was.
- Selection outlines, menus and the editor's grid do not glow.

## 4. Mist that drifts

Give `noise_strength` a value above 0. The banks move on the world's wind, the one that moves the grass, times `noise_speed`.
The wind is 3 metres a second and is not a setting yet. For mist that lies on the ground, use a `falloff_height_metres` of a
few metres, or a flat, wide box volume over it. The mean density stays the same, so noise does not change how far one sees.

## 5. Bounced light

With Global Illumination in the world ([its guide](global-illumination.md)) in the mode `dynamic` or `hybrid`, the fog is lit by what
the walls around it throw back: red by a red wall, and dark in a closed room. It needs no setting. In every other mode, and
without GI, the fog has the sky's even ambient light, which also reaches into rooms. So use it indoors. In the open it changes
little, and the abbey is drawn without it.

It costs the fog about a tenth more on the GPU and 0.2 to 0.5 ms of the CPU, beside the GI's own cost of about 2.6 ms.

## 6. Quality, and what it costs

GPU time of the fog alone at 1920x1080 on an RTX 5060 (Vulkan), the median of 320 frames, in milliseconds. Turning is one degree a
frame; it costs more because the fog looks again at what it kept from the frame before.

| `quality` | The dusk world, still | turning | The abbey, still | turning |
|---|---|---|---|---|
| low | 0.37 | 0.45 | not measured | not measured |
| medium | 0.47 | 0.85 | 0.60 | 1.10 |
| high | 1.27 | 1.84 | 1.39 | 2.19 |
| ultra | 1.58 | 2.59 | 1.74 | 3.15 |

The picture's size does not change the cost much, because the fog's volume has its own size. More volumes, mist and lamps
close to the camera do. Medium is enough for most games. High and ultra sharpen narrow shafts and the tips of cones.

## 7. Package it

```
just package world linux --project <your project> --world worlds/<name>.cyworld
```

**Package your worlds again after an update of the engine that changes its shaders.** A package holds the shaders it was
made with, and a game built from others refuses it by name. A package that you have already shipped carries its own game, and
keeps working. The [shipping guide](shipping.md) has the rest.

## 8. Limits

- **It runs on Vulkan and on Metal, and not on Direct3D 12**, which has no shaders for it. On Metal the fog, its volumes,
  lamps and spot shadows are tested on a Mac. The mist and the history from frame to frame are untested there, and so is a
  world's bloom.
- Bounced light is for Vulkan only, because the GI is. On Metal the fog has the ambient light.
- Point lights cast no shadows, and only eight spots do.
- One shadow map holds the whole world's sun shadows. A small world has sharp shafts; in a large one narrow gaps blur.
- Particles are not seen through the fog. Glass and other transparent surfaces are.
- A world lit only by baked lightmaps has the even ambient light in its fog.
- A model imported from glTF keeps its colours but not its textures (one from FBX keeps its base colour's). Give it a
  material graph, as the abbey's stone has.
