# Dress the strategy game's armies

## Why

The strategy game is played with one soldier who only runs and stands. An archer is that soldier with a hood and a stick, a
worker is a puppet that does not move, a blow is dealt by somebody who stands still, and whoever falls vanishes. The keep
and the towers are boxes with a blue or a red lid.

## What changes

- **Swordsmen, archers and workers have a body, clothes, arms and tools of their own**, in blue and in red.
- **They are seen to do what they do.** They run at the pace they go at, stand on guard before an enemy, strike or
  shoot in time with the blow, dig, chop and hammer, and go down where they fall. The body lies there for a while.
- **The keep, the towers, the barracks and the storehouse are medieval buildings** with roofs and flags in their side's
  colour, on the ground that they took before. Units come out of the door.
- The models are made from seven archives under CC0 1.0 by `tools/content/make_rts_models.py`, which pins them by digest and can
  check what is committed.
- `smoke.rts_looks` holds what is seen to what the rules did.

- **A match can be saved in any step.** One that was saved in the step in which somebody fell, or for some seconds after gold or
  timber was spent, was refused as damaged and lost. This was so before this change too; `smoke.rts_saves_any_step` holds it.
- **The middle of the map is open.** An invisible wall stood there, before this change too.

**No rule changes**: health, damage, times, prices, speeds, footprints and obstacles are what they were.

## Impact

- `samples/12-rts` (characters, models, the map's scripts, worlds and navigation, `Motion.swift`, `Fallen.swift`, `Gait.swift`, `Soldier.swift`,
  `Worker.swift`, and `Session.swift`, `Realm.swift`, `Source.swift`, `Sightings.swift`, `Commander.swift` for the saves), `tools/content`, `tools/ship`, `THIRD_PARTY.md`, the README and its pictures. No engine source.
- Saves made before are refused, as what a unit keeps has changed.
