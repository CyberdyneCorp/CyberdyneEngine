## What is kept

Each froxel's own source and extinction, not the integral along its column: a column's integral belongs to one view, and a
froxel can be found again from another. Two `Rgba16Sfloat` atlases, W by H·D, hold the mean and a *probe*, as square roots,
which spreads a half float's steps over the range the eye sees.

## One sample, and a probe

A frame takes two samples a froxel. One is at one of sixteen places in it, the same place in every froxel, and joins the
mean. The other is always at the middle, and is compared with last frame's from the same place. A jittered sample
cannot be compared with the last one: they differ because they are elsewhere. The march is as deterministic as before: the
place is counted from when the history began, not from the application's start.

Where nothing is kept, the froxel takes the sub-steps of the march without a history, so the first frame after a cut is
the picture that march draws.

## What ends a history

| What happened | What is done |
|---|---|
| a cut, a resize, another quality, a frame without fog | the whole volume begins again: the framework's `valid`, and the frame it was written in |
| a lamp moved, went out, came on, or changed | the processor compares the lamps with last frame's and names up to sixteen changes; what their cones reach begins again. More than sixteen, and all of it does |
| a caster moved, or the sun did | the probe changes: a large change replaces the mean by the probe, a small one shortens the average so that the froxel is never more than about 6 per cent behind |
| the camera moved | the froxel is looked up where it was. Its mean, softened by reading between froxels, is held to eight times the brightest probe about it |
| mist drifted by | the froxel's probe is so many times as dense as it was: the mean is multiplied by that, up to fourfold |

The lamps need a list of their own because near a lamp the light changes by far more across a froxel than from frame to
frame, and a probe at the middle can miss a cone that swept through the corner.

## How long the mean is

256 frames when neither the camera nor the froxel changes, 32 when the camera moves. The 256 is for the sixteen places to
come round so often that the last of them is not seen: over sixteen frames of a still picture nothing changes by more than
1 per cent of the brightest, but within half a metre of a lamp, where it is 3.

## The sky's bands are the output's

Neighbouring pixels of the dark sky never differ by more than one step of eight bits at any quality, so the fog is smooth
and the picture is not. Finer froxels change nothing there. The resolve adds up to half a step either way, by the pixel's
place alone: the same in every frame, so a still picture is still.

## Noise

Value noise of two sizes on a lattice hashed from integers, so that the processor and the device agree and there is no
texture to load. It has a mean of one: a mist hides as much as the even fog it was made from. The wind's way is reduced
modulo the pattern's period in double precision, so that the mist is as fine after a day as in the first minute.

The time is the one the frame gives its grass and plants. In a packaged game that is the game's, and stands still when it
is paused. In the editor it is the viewport's, which goes on when Play is paused, for the mist as for the grass.

## Alternatives

- **Keeping the integrated volume.** Half the work to read, and wrong as soon as the camera moves.
- **Clamping to the neighbours' range**, as the picture's own resolve does. Neighbouring froxels at a lamp's tip differ by
  so much that the range holds any ghost, or, taken tightly, darkens the tip in every moving frame.
- **A noise texture.** Cheaper to read than to compute, and one more asset for every host of the module to bind.
