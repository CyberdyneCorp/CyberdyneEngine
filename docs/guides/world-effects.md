# World effects

Effects of the picture that a world made in the editor can switch on. Each is an object of the world: create it, set its fields in
the inspector, undo it, save it. The viewport shows it at once, and Play and the packaged game draw the same. The last two belong to
a camera, and are seen only through one.

A world without an effect, or with its `enabled` off, draws the picture it always drew, byte for byte, and pays nothing.

| Effect | Create menu and command | Component |
|---|---|---|
| [Ambient occlusion](#ambient-occlusion) | Ambient Occlusion, `scene.create-ambient-occlusion` | `AmbientOcclusion` |
| [Contact shadows](#contact-shadows) | Contact Shadows, `scene.create-contact-shadows` | `ContactShadows` |
| [Decals](#decals) | Decal, `scene.create-decal` | `Decal`, as many as you like |
| [Colour grading](#colour-grading), vignette and film grain | Colour Grading, `scene.create-colour-grading` | `ColourGrading` |
| [Upscaling](#upscaling) | Upscaling, `scene.create-upscaling` | `Upscaling` |
| [Depth of field](#depth-of-field) | Camera Effect, `scene.add-depth-of-field` | `DepthOfField`, on a camera |
| [Motion blur](#motion-blur) | Camera Effect, `scene.add-motion-blur` | `MotionBlur`, on a camera |

[Bloom](volumetric-fog.md#the-glow-of-a-lamp) and `Exposure` work the same way.

![The shaded side of a house, without the effects and with them](../design/images/effects-shade-off-on.png)
*The same frame without and with ambient occlusion and contact shadows at their defaults.*

## Ambient occlusion

Corners, eaves and the ground under things get less light from the sky than an open field. This darkens them.

| Field | Default | What it does |
|---|---|---|
| `radius` | 1 | How far a surface looks for what hides the sky from it, metres, 0.05 to 10. |
| `strength` | 1 | 1 is what the shapes give, more is darker, up to 4. |

- **It darkens the light of the sky and of the global illumination**, never the sun's or a lamp's. In full sun it hardly shows, and
  that is right.
- **At night it hardly shows either**: there is little light from the sky to take away. In the abbey it changes no pixel by more than
  2 levels of 255.
- **With global illumination on**, the radius is held to one cell of it. What is larger, the global illumination darkens itself.
- It sees only what is in the picture. What is hidden or out of the frame darkens nothing.

## Contact shadows

The sun's shadow maps miss the last centimetres: a thin line of light at the foot of a wall, a blade of grass with no shadow. This
draws them.

| Field | Default | What it does |
|---|---|---|
| `length` | 0.3 | How far towards the sun a surface looks, metres, 0.01 to 2. |
| `strength` | 1 | How dark it is. 1 is as dark as the sun's own shadow. |

- **A place is never darkened twice.** The frame takes the darker of this and the sun's map.
- It needs a sun with `casts_shadow` on, and is the sun's only: lamps have none.
- It fades out from 12 metres to 40.
- Keep `length` short. A long one takes more light away behind thin things than they do, since their depth is not in the picture.

## Decals

A poster, moss, a painted line, a scorch: a picture on what is there already, lit with it.

![A wall and the ground beside it, without decals and with a poster and a scorch](../design/images/effects-decals-off-on.png)

Create one, move it to the surface, and size its box with the scale gizmo. It paints along the box's own -Y, so one that is not
turned lies on the ground; for a wall, turn it a quarter about X. The selected one shows its box and an arrow, and each has an orange
mark to click.

Import an image, then drop it on the decal, or give its path to a command: `asset.assign`, or `image` of `scene.create-decal`. The
field itself holds the image's identity, so a path typed there is not found: the viewport's log names the decal, and it is not
drawn. Where the image is transparent there is no decal.

| Field | Default | What it does |
|---|---|---|
| `image` | none | A texture of the project. Without one the decal is a plain patch of `colour`. |
| `colour.r`, `.g`, `.b` | 1 | Multiplies the image. |
| `roughness` | 0.8 | Of the painted surface: 0 is a mirror, 1 is matt. Lower it for something wet. |
| `opacity` | 1 | How much of the surface it covers. |
| `fade_angle` | 65 | Degrees. A surface turned farther away than this takes none, so a stain does not run down a wall. |
| `distance_metres` | 100 | Where it is gone. It fades over the last quarter. |
| `order` | 0 | A higher one lies on top. |
| `on_characters` | off | Whether characters take it too. |

- **The box is what it can reach.** Make it deep enough for the bumps of the ground, and no deeper than it has to be.
- It paints the terrain, grass, plants and meshes, with any material. Glass, water and particles take none.
- A thing that moves without a skeleton, like a crate, takes it as it passes through the box.
- At most 1024 of the world's are drawn, and no place has more than the 64 nearest.

### Marks a game makes

A game places decals while it plays, in the look of a `Decal` of the world with that name. Switch its `enabled` off and it is only the
pattern:

```swift
let scorch = try DecalMaterial.named("Scorch")
try Decal.spawn(.mark(scorch, at: point, normal: normal, radius: 0.75, depth: 0.3))
```

- There are 256 at a time. One more takes the place of the least important, and of those the oldest.
- A mark made where the player's side does not see shows once the side has seen its place. There may be another 256 of
  those, and they take none of the shown ones' places.
- They are not saved, and do not count for a replay: a game that is loaded or starts over has none.
- `fadeStart` and `fadeEnd` are 20 and 40 metres unless given. A camera high above the ground needs more.
- Place them in a frame's update. In a fixed step it is refused.

## Colour grading

The colours of the finished picture, and the film it seems to be taken on.

![The abbey at night, as it is and warmer, with darker corners](../design/images/effects-grade-off-on.png)

| Field | Default | What it does |
|---|---|---|
| `warmth` | 0 | -1 to 1. Above zero is warmer, below is colder. |
| `tint` | 0 | -1 to 1. Above zero is greener, below is more magenta. |
| `contrast` | 1 | 0 to 2. |
| `saturation` | 1 | 0 to 2. 0 is black and white. |
| `lift.r`, `.g`, `.b` | 0 | -0.5 to 0.5. Added to the dark tones. |
| `gamma.r`, `.g`, `.b` | 1 | 0.2 to 5. More brightens the middle tones. |
| `gain.r`, `.g`, `.b` | 1 | 0 to 4. Multiplies, the bright tones the most. |
| `look` | none | A look file of the project, applied after the rest. |
| `vignette` | 0 | 0 to 1. How much darker the corners are. |
| `vignette_softness` | 0.6 | How far from the corners that begins: 1 is in the middle. |
| `grain` | 0 | 0 to 1. The film's noise. |

- It works on the picture as it is shown, after exposure and bloom. For a picture that is too dark, set the exposure
  first. What the editor draws over the world keeps its colours.
- **A look file** is a `.cube` table, as colour tools export them, or a `.cygrade` text with the same controls and more: see
  `content/beauty/looks`. Put it in the project and give its path, like `looks/night.cube`. A `.cube` that a `.cygrade` names is
  in the project too. The viewport shows a file that is saved again at once. One that cannot be read is named in the viewport's log and left out, and a game is not packaged with it.
- Grain changes 24 times a second with the world's clock. Paused, it stands still, and so it does in a picture taken of one moment.

## Upscaling

Draws the scene smaller and rebuilds the picture from several frames of it. It is the setting to reach for when a frame takes too
long, and above all on a large screen.

![Soldiers' field and trees, drawn whole, at two thirds and at half](../design/images/effects-upscaling.png)
*Whole, at 0.67 and at 0.5 of each side, at 2560x1440.*

| Field | Default | What it does |
|---|---|---|
| `scale` | 0.67 | How much of each side is drawn, 0.5 to 1. At 1 the object does nothing. |
| `sharpness` | 0.3 | 0 to 1. Sharpens the rebuilt picture. |

- **Text, the interface, outlines, gizmos, the vignette and the grain stay at the picture's own size.** Picking is as exact as before.
- The first picture after a cut is a little soft, and sharp a few frames later.
- At 0.5, distant grass sparkles a little while the camera moves. 0.67 is hard to tell from the whole picture.
- **A player can choose too.** A packaged world's `settings.cfg` has `render_scale` and `sharpness`, in percent or `auto`, which is what
  the world says. So has the command line: `--render-scale 67 --sharpness 30`. A scale below 50 is taken for 50. See [shipping](shipping.md).

## Depth of field

What the camera is focused on is sharp, and what is nearer or farther is not.

![The abbey at night, sharp throughout and focused five metres ahead](../design/images/effects-depth-of-field.png)

| Field | Default | What it does |
|---|---|---|
| `focus_distance` | 5 | How far from the camera things are sharp, metres, along the way it looks. |
| `blur` | 1 | How blurred the farthest things are: a radius in percent of the picture's height, 0 to 3. |

- **It is the camera's.** Select a `Camera` and add it from the Create menu, under Camera Effect. With none selected, the world's first
  camera gets it.
- **The view you edit in never has it.** Look through the camera in the Game view, or play.
- A world whose script moves the view has the effects of its camera all the same. A packaged world needs a `Camera` object for them.
- What is nearer than the focus blurs up to one and a half times `blur`.
- Water, glass and particles are blurred like what is behind them.
- Nothing focuses by itself: `focus_distance` is a fixed one.

## Motion blur

What moves while the shutter is open leaves a streak.

| Field | Default | What it does |
|---|---|---|
| `amount` | 0.5 | How much of the time between two pictures the shutter is open, 0 to 1. |
| `camera` | 1 | How much of the camera's own motion counts. 0 blurs only the objects that move. |

- It goes on a camera as depth of field does, and is seen where that is.
- A still camera and still things are drawn as before.
- The streak is a share of the time between two pictures, so at 120 pictures a second it is half as long as at 60.
- For a game seen from above, try `camera` at 0: scrolling the map stays sharp.

## What they cost

Device time of the whole frame at 1920x1080 on an RTX 5060, the same camera, 300 frames.

| | Abbey, night | RTS map, 240 soldiers |
|---|---|---|
| neither | 3.69 ms | 3.09 ms |
| ambient occlusion | +1.7 ms | +2.4 ms |
| contact shadows | +0.25 ms | +0.35 ms |

Three decals near the camera cost 0.2 ms, and 256 marks of a metre and a half around it 0.6 ms and 2.6 ms of the processor in a
development build.

Colour grading costs 0.05 ms, however many of its fields are used.

Depth of field costs 0.5 to 0.7 ms, and motion blur 0.3 ms.

All of them on together, with three decals, bloom and fog and not upscaled, the whole frame takes 10.4 ms in either world, against 5
to 7 without. Global illumination is the costly one: alone it makes a frame of 16 ms there, and with all the effects 19 to 21, which is
over the 16.7 of a frame at 60 a second. Upscaled from 0.67 that is 14 ms in the abbey. On the RTS map it is 15.5 to 17 ms, which is
at the limit: there, take 0.5, for 14 ms.

Upscaling wins time back. The same worlds with global illumination and fog on:

| | whole | 0.67 | 0.5 |
|---|---|---|---|
| Abbey, 2560x1440 | 14.2 ms | 10.2 ms | 8.0 ms |
| RTS map, 2560x1440 | 13.4 ms | 9.6 ms | 7.4 ms |
| Abbey, 3840x2160 | 29.2 ms | 18.6 ms | 13.9 ms |
| RTS map, 3840x2160 | 26.2 ms | 22.2 ms | 13.2 ms |

Where a frame is cheap it wins nothing: the RTS map without global illumination takes 4.3 ms at 2560x1440, and 4.6 ms at 0.67.

## Limits

- Tried on Vulkan and NVIDIA. The Metal shaders are generated and checked, and were not run. On Metal, textures of an upscaled
  picture are softer: its samplers take no level-of-detail bias.
