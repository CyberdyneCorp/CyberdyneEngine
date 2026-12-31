# Keep hidden things out of the light

## Why

An authored strategy game leaves out of its picture what the player's side does not see. Its light did not. The global
illumination was built from the whole world when a game loaded: an enemy's barracks nobody had found threw shadow into
the bounce on the ground beside it, a torch behind the hill lit the hill, and a soldier who walked into the fog stayed in
the caches where he had been read at the start. A player who looked for that could find what the fog of war hides. That
is one of the two reasons why no game made in the editor may switch the GI on.

Three smaller holes were beside it: the smoke and fire of a hidden unit was drawn, so was a decal it carries, and a mark
that a game leaves on the ground showed from the moment it was made, wherever that was.

## What changes

- **The GI holds what the picture draws, and nothing else.** One list, `AuthoredFrame::hidden_nodes()`, decides both. A
  thing that comes into sight is added to the GI, one that leaves is taken out of it, and one that moves is moved, all in
  place. It is built anew only when what has been seen has outgrown the distance that light is followed over.
- **What is gone is gone at once.** The places a hidden thing had thrown light on forget their history in that frame: the
  resolve's, and the volumetric fog's.
- **Nothing says that something is hidden.** Numbers that the GI gives to objects, materials and triangles are given in the order in
  which things are first drawn, so that not even noise differs.
- **The game keeps its say.** What a script set of the GI (its settings, an object's class, a lamp switched off) holds while the
  world is followed, and for an object that goes out of sight and comes back. A call about a hidden object is answered as any other.
- Particles and decals of a hidden node are not drawn. A mark a game leaves in the fog shows once its place has been
  seen, and then stays, as the ground does. There are as many hidden marks at a time as shown ones, and the one kind never
  takes the place of the other.
- The GI's own traced triangles now move with what they belong to. They stood where the world was authored.

## Impact

- `src/rendering/gi`, `gi_gpu`, `gi_world`, `src/vfx`, `src/game_backend/play`, `samples/effects`, the editor's runtime and
  the packaged game.
- The simulation is not touched. A world with no fog of war and nothing hidden is lit by the same objects as before.
- A skinned character is a moving thing for the GI from the start, and so takes light and throws none back.
