# Design

## The played ground keeps its coordinates

A terrain is a square that starts at its node. The node now stands at (-156, 0, -156) and the square is 408 m, so the
played ground is still 0 to 96 in the world. No position in the scene, the navigation mesh's bounds, the minimap, the
opponent or a test had to move. Only the strokes in `author.cyscript` are given as shares of the square, and those were
converted. The strokes round the map come last in the script, under a comment that `make_rts_match.py` knows.

Two other ways were refused. A second terrain round the first has a seam that both must match, and the game takes one
terrain. A ring of meshes has no paint, no plants and no fog.

## How much ground is enough

The camera looks at a point at least 6 m inside the map, from at most 70 m, 56 degrees down, turned any way. The upper corners of
the picture reach farthest. At 16:9 they need less than 156 m past the edge, with 5 m to spare for ground that is lower
than the point looked at. In a wider window they would need more, so the camera's farthest distance is what 156 m allow.
The alternative is ground for the widest window there may be, which everybody would pay for.

The game counts how often a corner's ray meets no ground (`Commander.pastTheEnd`), so a test can ask a number and not a
picture. The test stands over the four corners at the farthest distance, which is enough for every place: a corner of the
picture reaches a certain way from the point looked at, shorter from nearer, and both that point's range and the ground are
squares. A window narrower than 16:9 sees less to the sides and no more ahead. 144 m with 3 m to spare was too little: 4 rays of the round trip, 8 in the packaged game, met nothing.

## The land under the fog

`unexplored = colour + luma x tint`, on linear HDR. The hue goes, so grass, rock and woods are one haze, and a seventh of the
light stays. Explored land keeps 45 % of its light and a fifth of its colour, and is about three times as bright. The
grid covers the whole terrain, so nothing is off it. The minimap stays black where nobody has been: there black is a
legend, not a landscape.

The tint is a property of the look and not of the grid: which units and buildings are drawn is decided from the grid, as
it was, and what red digs or builds is not to be seen.

## What the larger ground costs

The grid has 166,464 cells and most of them rest. `VisibilityField::advance` looks at every one, packs it when it changes and passes
over one that has arrived, which took back most of the 1.1 ms a frame that the larger grid had cost. `FogOfWar::update` went over every cell in every
tick, a fifth of an unoptimised match. It now marks and counts inside the discs it stamps, and only clears the grid as a
whole. The bits are the same, and the committed digest says so.

Still done for the whole grid in every frame: copying the states, that look, and the upload of the texture, 650 KB.

The ground's collision mesh has 2.1 million triangles. Jolt's finer way of splitting its tree took 20 of the 25 seconds
that an unoptimised game needed to start, so a mesh of more than 2^20 triangles is split at the mean. The world after 2,800 ticks of
the march is the same in every value with either tree. A height field would be smaller still, but Jolt cuts a quad along
the other diagonal than the drawn ground does.
