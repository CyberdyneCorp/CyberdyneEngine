# Proposal

## Why

`samples/12-rts` has an army and nobody for it to fight. The engine fights battles in its lockstep session only: over
fixed point, with everybody enlisted before the first tick, and with buildings that are circles. A game made in the
editor walks on `NavAgent`s, trains units and puts buildings up while it runs, and has none of that. Two armies that
meet also walk through each other, as whoever stands in a crowd's way for a second is passed through.

## What Changes

In two parts, each reviewed on its own.

**B1, the fight**

- The rules of the lockstep session's combat (when to acquire, chase, strike, take the way up again, and what a hit
  deals) move to `cy/gameplay/combat_rules.h` and are used by both. The session's digests do not change.
- `CombatAdapter` runs them for the entities of an authored game, on `NavAgent`s and on buildings. ABI 1.25 appends
  `combat_arm`, `combat_order` and `combat_state`; CyberdyneKit has them as `Combatant`.
- Orders: move, attack-move, attack, stop and hold.
- Agents have a side. Those of different sides block each other, always; those of one side pass, as before. An agent
  that walks alone stays on the mesh however it is pushed.
- The strategy game: soldiers and archers, towers that shoot, buildings that fall and open the way, and a garrison in
  the red base. Its numbers are exports.
- What everybody's combat is at goes into the state that a replay is compared by.

**B2, the look of it**

- Projectiles, health bars, and fog of war over the map, which the engine keeps and draws for any game made in the
  editor. ABI 1.26 appends `combat_set_health`, `combat_show_side` and `fog_show`, and grows `CyCombatSpec`.
- An attack whose target falls goes on as an attack-move.
- The strategy game: team colours, archers who look it and whom the barracks trains, buildings whose health grows as
  they are built, and the red side laid out for a real battle.

The red side's economy, its player and victory are the step after.

## Impact

- `src/gameplay`, `src/navigation`, `src/game_backend`, `src/abi`, `bindings/swift`, `samples/12-rts`.
- ABI 1.25 and 1.26, additive. No change to what the lockstep session computes.
