## The sky has a setting of its own

Ambient light, the drawn sky, and what the fog, the GI and the sea take from them come from one fixed atmosphere: a clear noon's.
An exposure alone would show a street lamp under a white sky. `sky_stops` scales the atmosphere's illuminance and the clouds'
radiance together. It is separate from the exposure because they are separate facts: a lit room at noon has a low exposure and
a bright sky in its window. Deriving the sky from the sun's intensity would change worlds that exist.

## The Editor view's fill

The Editor view adds a flat 12000 to the ambient, so that a world without lights can be seen. At a night's exposure that is
white. Scaling it to look the same would drown the lamps the exposure is there for. So it is off where the world has an
exposure and a light. Without a light, the fill and the preview light are scaled to look the same at any manual exposure.

## The automatic exposure is the engine's

`GradingRenderer` already meters by histogram and adapts by the second. It is made only for a world that asks for it, outside
a device frame, and replaces the frame's resolve, which it equals byte for byte at the same stops.

**Its clock is the frames' own.** The step is the difference between two frames' times, never a measured duration. A still
clock adapts nothing. The first frame, another camera and a step of more than 4 m adapt whole, so what follows is
metered and not a fade from another place. Metering is one frame behind, so the very first frame is drawn at `ev100`.

`set_automatic` starts again, which would flash with every edit of a field; `adjust_automatic` changes the settings only.

## The background is black

What nothing draws is cleared to a few hundredths of a nit, so that a failed frame can be told from a cleared one. In daylight
no one sees it. At EV 3.7 it is a grey sky, so a frame with an exposure clears to black.

## A test without a reference picture

Every light and the sky twelve stops darker, at an exposure twelve stops lower, is the same picture. Scaling by a power of two
is exact in floating point, so on the machine it was written on the two are equal to the byte. A radiance the setting does
not reach is twelve stops too bright and cannot hide; the grey background was found so.

## Alternatives

- **A field of the camera.** A world's cameras would each need one, and the Editor view has none.
- **A command-line or project setting.** The worlds of a project differ: this sample's two are noon and dusk.
