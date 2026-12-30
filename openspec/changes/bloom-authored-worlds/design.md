## An object of the world, beside the exposure

`Bloom` is carried as `Exposure` is: one component, read from the world every frame by `read_bloom`, the first shown wins, and
numbers outside what the chain takes are held to it. The editor refuses them before that.

## The threshold is in stops above white

The chain's threshold is a luminance, because bloom runs before the exposure. A luminance typed for a street at night would make
nothing glow by day. The engine already has `bloom_threshold_for_exposure`, so the author gives stops above the picture's white
and the frame gives the exposure.

With an automatic exposure the stops are what the last frame metered. The authored frame waits for the device before the next one,
so the CPU reads them from `GradingRenderer`'s readback, and no shader or binding changes. The glow is one frame behind the metering,
as the exposure is. Metering reads the colour before bloom, so a glow cannot brighten or darken the picture it is in.

## As wide on every screen

The chain's reach is a number of levels, so a fixed one is half as wide at twice the rows. `bloom_levels_for` halves until the
coarsest level has some 16 rows: five levels at 360, six at 1080, seven at 2160.

## Steadying

A lamp three texels across covers from seven to ten of them as the camera moves. Before a sky the picture's own temporal resolve
makes that worse: a texel without a surface has no history, so the lamp's edge comes and goes with the jitter. The lamp itself hides
it, being white either way. The glow does not: it is a tenth of the picture wide, and it changed by up to 54 % of itself from one
frame to the next.

So the chain's first level, at half resolution, keeps nine tenths of the last frame's:

- **Moved along the longest motion among the surfaces near it.** The texels around a lamp are sky, or a wall at another distance, and
  the light moves with the lamp. Texels with no surface are not asked: they hold the clear colour and not a motion.
- **Held to four times what is there now**, so that a light that went out or left the picture leaves nothing. Holding it to
  exactly what is there would keep the pulse.
- **Let go where light arrives.** Nine tenths of a dark frame would leave a lamp that is switched on, or comes out from behind a wall,
  a tenth of its glow in the first frame and most of it only after twenty, and a flash of a few frames next to none. So the step
  adds up the light about a texel now and in what was kept. A small light that covers a texel more is under twice as much of it; from
  there on less is kept, and at four times nothing.
- **Dropped only for another camera or place.** The picture's own history is dropped when the camera turns by more than half a degree a
  frame, as it hides less than it shows then. The glow has nothing to show through.

What is left is a lag of a light that changes by less than that: one that doubles, or dims to more than a quarter, takes some twenty
frames to have its new glow. The share is of a frame, as the picture's own temporal resolve's is, so at 30 frames a second
that is twice as long as at 60.

It is a step of `BloomChain` and two images of `BloomRenderer`, for a caller that calls `keep_history`. Any other chain declares the
passes it did.

### Alternatives

- **Take the bloom from the frame before the temporal resolve.** It still changes by 17 to 25 % a frame.
- **Give the sky a history in the resolve.** It would change every world's picture, with a bloom or without.
- **Clear the motion vectors to zero.** So would that, for the GI's reuse of them; the step reads the depth instead.

## Light the frame cannot hold

A half holds 65504. What is brighter is stored as infinity on some devices, and infinity over infinity in the prefilter is no number,
which the chain then spreads over all of the picture. The prefilter takes it as 65504. In a world at the daylight exposure white itself is
65536, so nothing there is brighter than white. The chain's knee is soft and starts a stop below the threshold, so the brightest things
still glow faintly at a `threshold_stops` of 0; more needs one below 0, or an exposure of the world's own. `bloom_prefilter`, the
processor's twin of the shader's, holds the same colours to the same number.

## Not in the glow

Selection outlines and interfaces are drawn after the tone curve and the editor's grid and handles over the finished pixels, so the
chain never sees them. The GI's and lightmaps' debug views are colours with a meaning, and are drawn without bloom.
