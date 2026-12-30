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
| an explicit cut, another camera, a step of more than 4 metres, a resize, another quality, a frame without fog | the whole volume begins again: the framework's `valid`, and the frame it was written in |
| the camera turned, or a light, a material or an exposure changed | nothing by itself. These end the anti-aliasing's history, for ghosts of near surfaces; the framework's cause `Surfaces` leaves a history `of_the_world` |
| a lamp or a fog volume moved, went, came or changed | the processor compares them with last frame's and names up to sixteen changes; what those reach begins again. More than sixteen, and all of it does |
| the sun, the ambient light, or the global fog's albedo, phase or banks changed | every mean is shortened by how fast, and ended at a jump. The probe is not enough: a sun that goes out stays in a froxel whose corner saw it and whose middle did not |
| a caster moved | the probe changes: a large change replaces the mean by the probe, a small one shortens the average so that the froxel is never more than about 6 per cent behind |
| the camera moved | the froxel is looked up where it was, and its mean is held to twice the brightest probe about it, but for beside a lamp |
| mist drifted by | the froxel's probe is so many times as dense as it was: the mean is multiplied by that, up to fourfold |

The lamps need a list of their own because near a lamp the light changes by far more across a froxel than from frame to
frame, and a probe at the middle can miss a cone that swept through the corner.

## A camera that moves

Its froxels' middles are in other places than last frame's, and what lies between last frame's is not what is there. Three
things follow, and the march for a moving camera, compiled apart, has them:

- **A mean read between froxels blurs a little every frame.** Where the eight about it differ by more than 5 per cent in
  light for their density, a cubic takes their place, held to the eight's range.
- **A probe that differs may only be elsewhere.** Then the light is looked at once more, in the place where the nearest kept
  probe was taken, and that is compared.
- **Beside a lamp with a cone one sample is not enough**, so a froxel within sixteen half-widths of one takes 18, of the
  lamp's light alone.

What it costs at medium, of 0.84 ms: about 0.5 for what a still camera has too and the eight reads, 0.15 to 0.3 for the cubic
and a second sample where the light is uneven, 0.07 to 0.11 for the second look, 0.06 to 0.15 beside lamps. Cheaper ones
were tried and refused:

- a six-read correction: at one degree a frame no nearer than one frame alone
- weights leaned towards the nearest froxel: ghosts of 3 to 5 per cent
- calling the light even up to 20, 25 or 50 per cent: ghosts
- half as wide a neighbourhood of a lamp: a worse tip than one frame alone at 1.4 and 3 degrees
- a cubic of 64 reads, the exact one: 0.42 ms more

## How long the mean is

256 frames when neither the camera nor the froxel changes, 10 when the camera moves. The 256 is for the sixteen places to
come round so often that the last of them is not seen: over sixteen frames of a still picture nothing changes by more than
1 per cent of the brightest, but within half a metre of a lamp, where it is 3. With fewer than 10 the picture jumped by 3 to 7
per cent when the camera stopped; it is 3 at most with 10, and was 35 when stopping began the history again.

## Dim and bright worlds

Every comparison is a share of what is compared, so a night with lamps of candela and a noon are the same to it. What is not
relative is the storage and the least values that keep a quotient finite: at 1/4096 and at 4096 times the light the picture is
the same to 5e-6 of its brightest. The exposure is applied to the finished picture, so one that changes in every frame changes
nothing here.

## The sky's bands are the output's

Neighbouring pixels of the dark sky never differ by more than one step of eight bits at any quality, so the fog is smooth
and the picture is not. Finer froxels change nothing there. The resolve adds up to half a step either way, by the pixel's
place alone: the same in every frame, so a still picture is still. A metered exposure has a resolve of its own, which does the
same.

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
