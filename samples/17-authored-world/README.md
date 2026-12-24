# samples/17-authored-world — a world made in the editor, as a game

![The packaged world beside the editor's viewport](../../docs/design/images/packaged-painted-foliage.png)

`project/` is an editor project: a hill, a road, two painted layers, a sun, clouds, and fir trees,
broadleaf trees, shrubs, ferns and grass painted on the ground. This sample turns it, or any project
like it, into a game that holds the same ground and the same plants.

```
just package world linux                                     the sample, packaged
just package world linux --project <dir> --world <file>      a world of your own
just author-sample-world                                     make project/ again from author.cyscript
ctest -R "authored_world|packaged_world"                     the two tests below
```

From a build tree, without packaging:

```
S=build/dev/samples/17-authored-world; P=samples/17-authored-world/project
$S/cy_world_cook --source $P/export/wood.cyground --project $P --engine . \
    --plants build/dev/samples/plants/vegetation.cyplants --out /tmp/wood
$S/cy_sample_authored-world --world /tmp/wood --play           fly through it
$S/cy_sample_authored-world --world /tmp/wood --picture a.png  one picture; --seconds <s> is the time it is of
$S/cy_sample_authored-world --world /tmp/wood --check          load it and say what it holds
```

Playing: WASD and the mouse, or a gamepad's sticks; Q and E go down and up; Shift hurries.

## From the editor to the game

| Step | What it does |
|---|---|
| `world.ground.export` (editor) | Writes `<project>/.cy/cooked/worlds/<world>.cyground`: the world, and the terrain, foliage and heightmap requests the viewport's engine is sent |
| `cy_world_cook` | Evaluates those requests once with the editor's own services, and writes a directory: `world.cypak`, the ground images, meshes and materials the world uses, and the cooked plants |
| `cy_sample_authored-world` | Loads the directory, checks it, and draws it with the editor viewport's `AuthoredFrame` |

- **Where the plants stand is stored, not the strokes.** That is 87 KB here, ground included. Nothing is
  placed when the game starts, so a later change to the placing code cannot move a shipped game's plants.
- **The world keeps its path.** Every node's identity follows from it, and the clouds are shaped by one:
  read under another path, the game would have another sky than its author saw.
- **Only the species used are listed**, with what drawing them needs, so the game does not read
  `plants.txt`. The plants' models and images are one cooked file, `vegetation.cyplants`, and it is carried
  whole.
- **The same saved world and files cook to the same bytes.**
- **What is not whole is refused.** The package's entries are checked against their hashes as they are
  read, and every file beside it against the size and hash the cook recorded. The game names the file and
  does not start. The cook names the object whose file is missing, and refuses a graph material,
  because a shipped game has no shader compiler.

## Tests

- `integration.authored_world`: cook, load and compare plants and identities; two cooks; every refusal; bytes altered across the
  package.
- `smoke.packaged_world` (`tools/ship/test_packaged_world.py`): the world painted from nothing by an
  editor staged as a release stages it, packaged twice, unpacked, run, and compared plant by plant.
- `smoke.ship_games` packages and launches it with the other games.

## What it does not do

- It draws the world. It does not run the project's scripts, physics, audio or navigation, and nothing
  collides with the ground or the plants.
- Linux with Vulkan only.
- The game's name and icon are the sample's, whatever project is packaged.
- One terrain, unrotated and unscaled, as in the viewport.
