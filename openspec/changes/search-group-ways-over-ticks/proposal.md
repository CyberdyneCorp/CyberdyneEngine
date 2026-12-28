# Proposal

## Why

An order to several units of `samples/12-rts` made one long frame: 16 to 22 ms at 1080p, over the 16.7 ms that a
frame has. The way of a group is one flow field over the whole map, 57,600 cells there, and all of it was made in
the update of the order: the ground was sampled at each cell, then the way searched from each. Another 4 ms went by
whenever a building came or went under a group. Combat gives orders all the time, and to several groups at once.

## What Changes

- All groups together search at most `NavigationAdapter::Config::cells_per_update` cells in an update, 16,384 by
  default, in equal shares. It is a number of cells and not a time, so a run is the same on every machine that
  rounds alike.
- The ground is sampled once for a world, its areas and its costs, and kept for the orders after.
- A field is searched outward from its target, and a group sets off once the search has come to all of its members.
  Nobody waits for the far side of the map.
- Whoever stood is COMPUTING until then. Whoever was on its way walks on, and is not told that it arrived.
- When the mesh changes, what is blocked is blocked at once, so nobody walks into it. The ways round it are searched
  within the same budget while the group walks on by the old ones.

## Impact

- `src/navigation` (`flow_field.h`, `group_move.h`), `src/game_backend`.
- The ABI keeps its table. The comment of `nav_group_move_to` says that the way may take a few ticks.
- Placing a building costs a long tick for another reason, which stays: see `design.md`.
