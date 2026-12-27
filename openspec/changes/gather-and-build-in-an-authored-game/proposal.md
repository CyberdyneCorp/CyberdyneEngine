# Proposal

## Why

The second step of M12's strategy game: workers gather gold and wood, buildings are put up with them, and those
buildings train soldiers. The first step, `order-an-army-in-an-authored-game`, moved units that the map's author
had put there. Here the game makes things of its own, and a project's game could not. `Spawn` was refused in an
authored world, what the game hid or destroyed went on being drawn, and nothing it put on the ground was in
anybody's way.

## What changes

- **A behaviour of an authored world copies what is in it.** `Spawn.copy(of:)` names an authored node as a
  prefab (C ABI 1.24, `spawn_prefab_of`), and each copy has what the node was authored with: its behaviours, model,
  rig, body, navigation agent and everything below it. `Spawn.destroy` takes a copy or an authored node away.
- **`SceneTree.setVisible` and `setEnabled`** hide a node or switch it off, with all that is below. A node its author
  made hidden and disabled is a pattern: the game copies it, and nobody sees it or walks round it.
- **An obstacle comes and goes while the game runs.** A `NavObstacle` is on the mesh while its node is there and
  enabled. Agents on their way, alone or in a group, are sent round one that appears, and through where one was.
- **An obstacle takes its own ground**: the mesh of a played world is cut along its sides.
- **What may go away is not baked**: a disabled node, or one that a blocking `NavObstacle` stands for. Nor is
  what a character or a moving body carries.
- **An agent may yield to nobody**, and passes through a crowd that would have stopped it. Any
  other stops at a standing crowd for a second, and then passes through as well.
- **An agent stands on the floor under it**, not on a rock beside it that is as high as its model's middle.
- **A game has Escape while it has something open**: a context that binds it. Otherwise Escape pauses, as before.
- **A game's objects coming and going no longer drop the picture's history.**
- **`samples/12-rts` has an economy**: forty workers, gold and timber, a keep, a barracks, a storehouse, prices, a
  stock, a limit on units, training and rally points.

## Impact

- Specs: `gameplay-framework`, `native-abi`, `swift-scripting`, `navigation`, `input-and-actions`,
  `testing-and-quality`.
- C ABI 1.24 appends one function and one constant. A module built against an earlier minor loads as before.
- A world whose blocking obstacles had models of their own bakes without those models, and is reported stale until it
  is baked again. None in the repository had.
- Part of `implement-m12-the-game`, whose register lists what was found. There is still no fight, no opponent, no
  fog and no way to win.
