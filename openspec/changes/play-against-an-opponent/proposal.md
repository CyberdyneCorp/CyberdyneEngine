# Proposal

## Why

`samples/12-rts` has two sides, an economy, a battle and a fog of war, and nobody to play against. The red side is a
garrison that stands where the map put it, and nothing that happens ends the game. M12's slice asks for a win and a
loss, both reached from a new game.

## What Changes

**In the engine, ABI 1.27**

- `play_request` appended, `Play.restart()` and `Play.quit()` in Swift: a game asks its host to start its world over, or
  to end. The host does it between two frames, by stopping the play and starting it again, so the second match is a new
  one and not the first one tidied up. The packaged game and the editor's Play both do it. The editor's Play is ended by
  its author only, so there `quit` is refused and says so.

**In the game**

- `worlds/match.cyworld`: a keep, two towers, eight workers and four soldiers a side, on the same map. It is made from
  the script of `worlds/ridge.cyworld`, which stays as it is for the recorded hands and the cost runs.
- An `Opponent` that plays a side with the orders a person has, `Orders.swift`, and pays the same prices. It gathers,
  builds, trains, scouts, defends, attacks and retreats. It knows of the enemy what its side's fog shows, or has shown.
- Three `Temper`s, easy, normal and hard: nodes of the map whose exports say how often it thinks and what it aims for.
- A `Match` that ends when a side has no keep and no finished barracks left, a screen for victory and for defeat, and
  play again or quit.
- A building may be put only where one's side sees, and an attack on a unit that gets out of sight goes on to where it
  was last seen. Both close what gave away who is under the fog.

## Impact

- `src/abi`, `src/game_backend/play`, `samples/play`, `samples/17-authored-world`, `samples/05b-editor-window/runtime`,
  `bindings/swift`, `editor/crates/cy-editor-sdk` (generated), `samples/12-rts`, `tools/ship`, `tools/content`.
- ABI 1.27, additive. Nothing changes for a game that does not ask.
