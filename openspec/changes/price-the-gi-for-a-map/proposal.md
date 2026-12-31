# Price the GI for a map

## Why

The global illumination was measured in rooms: about 2 ms at 1920x1080. In an authored world it cost 9 to 11 ms, on the RTS
map with 240 soldiers and in the abbey alike, more than everything else the frame draws. That is the second of the two
reasons why no game made in the editor may switch it on.

Taken apart by stage, most of it was one loop. A ray that hits something looks the lit card up in the cell that holds the
hit, and where small meshes stand close a cell lists hundreds of cards: 325 on average in the abbey, 962 at the worst.

## What changes

- **A lookup reads the nearest cards first and stops.** The list of a cell is in order of distance from the cell's middle.
  The card it names is the one it named before.
- **A probe's work is spread over its lanes and takes less shared memory**, so the card runs more probes at once.
- **The adaptive probes are numbered in three short passes** in place of one that a single workgroup made over the whole
  screen.
- **The guidance that only the cascade and the half grid read is written only for them.**
- **A world can ask for half resolution** (`GiSettings.half_resolution`): a quarter of the pixels are lit and the rest filled in by depth
  and normal. Today's full grid stays the default.
- A played world can be drawn and timed without a window, stage by stage (`--cost`, `--film`).

None of the first four moves a pixel: pictures of the abbey and of the RTS map are the same to the byte with them and without. (The RTS map with GI
is not what it was before `keep-hidden-things-out-of-the-light`, which took the hidden things out of its light.)

## Impact

- `src/rendering/gi`, `src/rendering/gi_gpu` and its shaders, `gi.settings.set` and the Lighting panel, the authored world's
  reader, `samples/17-authored-world`.
- A cache may hold 2 097 152 cards on the device; it was 16 777 216. The RTS map has 49 591.
- A world without GI draws the same bytes and runs the same passes.
