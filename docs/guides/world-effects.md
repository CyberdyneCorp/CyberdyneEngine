# World effects

Effects of the picture that a world made in the editor can switch on. Each is an object of the world: create it, set its fields in
the inspector, undo it, save it. The viewport shows it at once, and Play and the packaged game draw the same.

A world without an effect, or with its `enabled` off, draws the picture it always drew, byte for byte, and pays nothing.

| Effect | Create menu and command | Component |
|---|---|---|
| [Ambient occlusion](#ambient-occlusion) | Ambient Occlusion, `scene.create-ambient-occlusion` | `AmbientOcclusion` |
| [Contact shadows](#contact-shadows) | Contact Shadows, `scene.create-contact-shadows` | `ContactShadows` |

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

## What they cost

Device time of the whole frame at 1920x1080 on an RTX 5060, the same camera, 300 frames.

| | Abbey, night | RTS map, 240 soldiers |
|---|---|---|
| neither | 3.69 ms | 3.09 ms |
| ambient occlusion | +1.7 ms | +2.4 ms |
| contact shadows | +0.25 ms | +0.35 ms |

## Limits

- Tried on Vulkan and NVIDIA. The Metal shaders are generated and checked, and were not run.
