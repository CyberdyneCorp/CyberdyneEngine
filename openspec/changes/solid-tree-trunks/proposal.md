# Proposal

## Why

Painted trees are drawn and not solid. A character walks through every trunk, a crate rolls through a wood,
and a shot fired into it hits the ground behind. `play-packaged-worlds` made the terrain solid and listed
this as what was left.

## What changes

- **A tree declares its trunk**: a line up its middle and how thick it is, measured from the model and held
  to it by a test. Bushes, ferns and grass declare none and stay passable.
- **Trunks are static bodies** in the editor's Play mode, in a packaged world and in the third-person sample,
  placed with each plant's scale, turn and lean.
- **One body for each kind of tree in each 16 m cell**, all made when play starts. A forest costs the solver a
  body a cell, and nothing is made while the game runs.
- **A hit says what it was**: a node named for the plant (`fir`, `broadleaf`), below the terrain's.
- The play camera does not pull in for a trunk.
- **The Colliders overlay draws a body of several shapes** shape by shape. On Jolt it stopped the process at
  one, which every wood now has.

## Impact

- Specs: `foliage`, `gameplay-framework`.
- The C ABI does not change.
- The RTS does not use it.
- Builds on `package-painted-foliage` and `play-packaged-worlds`.
