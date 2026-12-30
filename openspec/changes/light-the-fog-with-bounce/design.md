## What each kind of world gets

| World | Its surfaces have | Its fog has |
|---|---|---|
| no "Global Illumination" node | the flat ambient light | the same, byte for byte as before |
| mode `none` | the flat ambient light | the same |
| mode `baked` or `probe` | the flat ambient light: an authored frame composites no baked light | the same |
| mode `dynamic` or `hybrid`, on Vulkan | the GI in the ambient's place | the GI's grid in the ambient's place |
| the same, on Metal or D3D12 | the flat ambient light: the device GI has run on Vulkan only | the same |
| a GI view in the viewport over a world of another mode | the flat ambient light | the same |

One rule covers all of them: the fog takes the GI where the surfaces do. `AuthoredFrame` asks one question for both.

## A grid of its own

`IlluminationSystem::media_indirect` samples a grid once, about the camera's probes. A frame needs one in every frame, and
three things in the cache stand in the way:

- **Probes follow the camera.** A grid about them would slide through the fog as one walks, and everything outside of them
  would be lit by the open sky. The grid stands in the world instead, over the box of what the GI holds. A point that no
  probe reaches sends 32 rays of its own through the GI's tracer.
- **Probes are noisy.** Each gather is of a few rays. With the light handed over as it was answered, half of the
  points changed in every frame by more than the fog's history takes for rounding, and the fog averaged over a few frames
  what it could have averaged over 256. Each point holds the mean of its last sixteen answers. Noise falls on both sides of
  a mean and a change on one: where the last few answers are all on one side the mean is replaced. In a steady room 9 per
  cent of the points still move in a frame, by 0.9 per cent at most.
- **It costs.** 128 points a frame are asked again, so all of them in at most 32 frames.

At most 4096 points, the room there is in the march's buffer. No shader changed, and no layout: the words are four floats
each, which Metal lays out as the processor does.

## The ambient light when the grid is there

It is not added. The radiance cache holds the sky already: the GI's sky is set to the frame's ambient light, and a point
in the open answers with just that.

The sky that the fog is lit by outside the grid can differ from the GI's, though: with an authored cloud layer it is the
drawn sky's mean. So each point also knows what share of the sky its rays see, and gets that share of the difference. The
share is measured. Taking it from the point's brightness, as a first version did, gave a closed lamp-lit room part of the sky.

The outermost points are the frame's ambient light itself, so the fog has no edge where the grid ends.

The lamps and the sun are not in the grid: the march lights the fog by them itself. An emissive surface that the GI made
a light of is not in it either but for its bounce, so such a panel lights the walls and does not make the fog beside it glow.

## The history

| What happens | What is done |
|---|---|
| the GI runs on in a steady room | the probe of each froxel sees changes below its tolerance: the history grows as it does without a grid |
| the caches' light changes | the grid follows over about a second and a half; the froxels' probes follow the grid |
| a GI volume's diffuse intensity changes | it is a known factor and no estimate, so it is multiplied in as the grid is read: an eighth of the points a frame at the least |
| the world's geometry or lights are edited | the GI is built again and the grid with it, answered whole before the next frame. Froxels whose light jumped begin again |
| the GI comes, goes, or changes to a mode that lights nothing | the whole history ends, as when the sun gets or loses its shadow map |

## What leaks

A probe is asked only when a ray finds nothing between it and the point, so the grid's points are right on both sides of a wall. A point
inside a wall takes the mean of its open neighbours, of both sides if they are that near, and that is most of the leak. Between
two points the march mixes them, through a wall that is thinner than they are far apart. In the test, half a metre of wall and
points 0.89 m apart: of the red that the fog has before the lit wall, the other tunnel has 12 per cent along the dividing wall, 5
per cent a third of a metre on and 3 per cent in the middle. A grid over a larger world is coarser: a hundred metres of flat
country has points three or four metres apart, and a hut's wall there is no wall to the fog.

A finer grid about the camera would leak less, at the price of a seam to the coarse one and a buffer that the march does
not have. It was not needed for the requirement.

## The packaged game

Its world was drawn without the GI at all. The scene's reader (`authored_gi_world`) and `gi_world::IlluminationWorld` are now what the
viewport and the game share. The game reads the node when it loads, and builds the GI then and not in its first picture.
