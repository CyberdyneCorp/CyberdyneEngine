## An object of the world, as the bloom is

`read_wind` reads the first shown `Wind` every frame. Without one the frame uses the same constant and the same arithmetic as before,
so no byte changes; `WorldWind::usual` is that path.

## What is carried is carried by all the wind there has been

The drift of a bank of mist was `wind * time`. With a wind that changes, an hour into a game, that product jumps by kilometres. `WorldWind`
keeps how far the air has gone. While a wind stands, that distance is a formula of the time, gusts included, since a gust is a sum of
sines with an integral; so a capture of one moment is the same picture whatever was drawn before it. While a wind comes up it is
summed frame by frame.

Clouds want one wind to multiply by the time, so they get the one that would have brought them where they are. They turn as the wind below
turns, and go twice as fast for four times the wind: at one to one a gale would send them across the sky at 80 m/s.

Plants are bent by the wind and not carried by it. Their sway has a fixed frequency and an amplitude in proportion to the wind, so the
wind eased over a second and a half is enough.

## Another sea

A wave far from the world's middle cannot be turned: a degree there is many wavelengths. So there are two seas for four seconds, and each
vertex goes from the one to the other. The 48 ripples that the shader adds per pixel cannot be doubled without its parameter block, so
each goes down, is replaced while there is none of it, and comes up, in its own part of the four seconds; at no time is more than about
a third of them missing.

The second mesh is built on a second thread, and costs 1.0 to 1.5 ms of a frame while the sea changes and nothing otherwise.

A change asked for during a change waits for it. A slider that is dragged therefore leaves the sea a few seconds behind.

## Gusts stop at the shore

A sea is the work of hours of wind, so the ocean has the wind without its gusts.

## The field for materials

Material graphs read their wind from a field image that the editor's weather publishes. With a `Wind` that weather's prevailing wind is the
`Wind`'s, and while a new one comes up the image is made again for each half metre a second. Making it takes a tenth of a millisecond, and
waits for the device.

A world without a `Wind` has had 10 m/s along x there and 3 m/s everywhere else, and keeps both to the byte. So the materials' wind is eased
beside the other, from and to its own usual one.

## An ocean's own wind

Where the world has no `Wind` the ocean's is its own, and a change of it is an edit of the ocean as its clarity is: there in the next frame.
Only the world's wind, and its coming and going, take four seconds.
