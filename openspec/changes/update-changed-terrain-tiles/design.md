# Design

## A key, and not a rectangle

The obvious design is to work out the rectangle an edit touched. It needs a rule for every kind of edit:
adding, removing, reordering, disabling, abandoning a stroke, changing noise that is keyed by its place
in the stack, changing what a flatten levels to. A missed rule is stale ground nobody notices.

Instead each tile has a key over exactly what evaluating it reads:

- the ground generator, the layout and the tile's coordinate;
- the width of the halo it evaluates, which depends on the smoothing and erosion that reach it;
- each enabled modifier whose reach meets the tile and its halo, with its numbers;
- for a brush, only the dabs near enough to matter, so a long stroke does not change the tiles it left;
- the place in the stack of noise that has no seed, because that place is its seed;
- the height a flatten or road resolved to, which the service puts in the modifier.

`evaluate()` uses the same selection, so what the key leaves out cannot have been read. An edit is never
described; undo, redo, reordering and abandoned strokes give the old key back and need no case of their
own. Noise and erosion reach every tile, so changing one changes every key. That is the full evaluation.

A tile shares its edge samples with its neighbours. Both evaluate them from the same surface, so a tile
that is not evaluated again already holds the value its neighbour now has: if it did not, the edit would
have reached it. Normals are taken inside the tile, as they were.

## What crosses the wire

The caller names the generation it holds, and the reply has the tiles made since. A reply that was lost
costs nothing, because the next one covers it. When every tile changed, the size changed, or the
generation is not one this session reached, the reply is format 1. An editor that connects to another
engine drops the generation it held.

The document's whole stack still goes to the engine each time. It is small.

## The viewport

A terrain keeps its vertex count while its size stays, so changed tiles are copied over their old
vertices. Triangles depend on holes alone. They are rewritten when a hole changed, within room kept for a
terrain with none, so nothing after them moves. The copy waits for the device to finish its frame, as the
full upload did.

The layer map the ground is shaded from is two textures over the whole terrain. The texture table
replaces textures and does not write into them, so the map is sent whole, but only when a texel changed.
Raising, lowering, smoothing and flattening never send it.

The buffers are written by the host and read by every draw. In system memory a 1024 m terrain costs most
of its frame in bus traffic, so they ask for device memory the host can write. The allocator falls back
where a device has none.

## Not done

- Painting sends the whole layer map, 8 MB at 1024 m.
- A stroke is evaluated from its first dab each time, so a very long stroke over one tile grows slower.
- The terrain is one instance, so the viewport draws every tile whether or not the camera sees it.
