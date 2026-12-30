# Proposal

## Why

`samples/12-rts` can be won and lost, and does it without a sound. A player learns that a base is attacked when
they look there, finds the way back to it by holding a key, and selects an army with a box each time. M12's slice
asks for sound, a minimap and control groups.

## What Changes

**In the project, `samples/12-rts/project`. Nothing in the engine changes, and nothing in its ABI.**

- **Sound.** A `Soundscape` node on both maps plays swords, bows, arrows that hit, deaths, digging, felling, hammering,
  a building that falls, one that is finished, a unit trained, an attack out of sight, the buttons and the orders, the
  theme, and a short tune for victory and for defeat. Each comes from where it happens and is as loud as it is near to
  where the camera looks. What the fog hides is not heard. So many of each kind sound at once and no more.
- **CC0 sounds** from nine recordings on OpenGameArt, cut and levelled by `tools/content/make_rts_sounds.py` from
  originals pinned by digest. The theme is the repository's own, and the two tunes of the end are made beside it.
- **A minimap** in the lower right corner: the ground that the side has seen, its own units and buildings, the enemy's as
  it sees or remembers them, gold and timber, what the camera sees, and a flash where somebody is attacked. The left
  button moves the camera there, the right one sends the selected.
- **Control groups** 1 to 9: Control and a number makes one, the number selects it, twice goes there, and Shift and the
  number adds to it.
- The opponent's level is chosen with **F1, F2 and F3**, which was 1, 2 and 3.

## Impact

- `samples/12-rts` (project, worlds, README, tests), `tools/content`, `tools/ship`, `docs`, `THIRD_PARTY.md`.
- 4.9 MB of sounds are added, 3.1 MB of which are the theme.
- Whoever has learnt 1, 2 and 3 for the level finds them on the buttons as F1, F2 and F3.
