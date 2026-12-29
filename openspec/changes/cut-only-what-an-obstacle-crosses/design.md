# Design

## Where the time went

One barracks where four tiles meet, on the strategy game's own mesh: 36 tiles of about 1,400 polygons, eight of them cut
again, as those beside had obstacles already. Milliseconds, dev profile.

| | Before | After |
|---|---|---|
| Matching the edges within each tile | 2.1 | 0.2 |
| Matching across borders | 1.3 | 0.1 |
| Taking the corners of the tiles beside | 1.2 | 0.2 |
| Disconnecting the tiles that are replaced | 0.9 | 0.0 |
| Unpacking, cutting and packing polygons | 1.1 | 0.4 |
| The rest | 0.6 | 0.1 |
| **All of it** | **7.2** | **0.8** |

Some 100 polygons lie along the walls. The other 11,000 of the eight tiles were done again for nothing.

## Less work, and not work put off

Spreading 7 ms over ticks would need a mesh that is right while half of its tiles are old, and a way to keep everybody
out of the building meanwhile. At 0.8 ms neither is needed.

## Why the result is the same

Every cut still begins from the baked tile, and never from the last cut, so nothing depends on what stood there before.
A polygon keeps its baked number, and what is cut off goes to the end, so the baked joins between polygons that nobody
touched hold as they are. Corners taken from the tiles beside are sorted by place, as the order in which tiles are cut
differs from one history to another.

Three checks: a mesh after random changes is, bit for bit, one made with what stands there now; its joins are those of a
mesh that matches every edge; and over 60 random changes to the game's own mesh, the code before and after gave the same
polygons and neighbours, to the centimetre, at each of ten comparisons.
