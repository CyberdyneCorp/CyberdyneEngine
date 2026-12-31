# Proposal

## Why

`samples/12-rts` starts straight into a match and forgets it when it is closed. A match takes up to twenty minutes, and
there is no way to stop for a while, to turn the music down, or to go on tomorrow.

## What Changes

**In the project, `samples/12-rts/project`.**

- **A title** before the match, over the map that nobody plays: Continue when there is a save, New match with the
  opponent's level, Load, Settings and Quit, by the mouse or the keyboard.
- **A pause**, opened by Escape when there is no plan in hand: Resume, Save, Load, Settings, Main menu and Quit. The
  match stands still.
- **Saves**: four slots of the player's and an autosave, written every two minutes and when a match is left, by the
  menu or by closing the window. Each shows its date, the opponent's level and the time played. A match gone on with is in all
  that decides it the match that was never left. Only the clips of who walks or stands begin anew, and the counts of sounds.
  A file that is damaged, foreign or of another version is refused in words.
- The screen at the end of a match gains **Main menu**.
- `CY_RTS_START=match` in the environment begins with a match, for the recorded hands and the tests.

**In the engine**, what that needed:

- **ABI 1.28**: `play_state_save` and `play_state_restore`, a playing world as bytes and back, with `Play.state()` and
  `Play.goOn(from:)` in Swift, and `CY_TIME_CLOSING` in the last frame of a window that is closed. Navigation, combat and the fog of war can be kept as bytes.
- A packaged world keeps its player's files (`UserData`), which only the samples with a program of their own did. A file
  is flushed and named by a thread, so writing one does not hold a frame up.
- `Play.restart()` also works while the game is paused, and the game's window has the player's settings.
- Three faults: the interface of a world that starts over stayed on the screen; its input contexts stayed pushed; and
  `UserData` could not read the head of a file without reading all of it.

## Impact

- `samples/12-rts` (project, `match.cyworld`, README, tests), `samples/play`, `samples/17-authored-world`, `src/abi`,
  `src/game_backend`, `src/navigation`, `src/gameplay`, `src/core/assets`, `bindings`, `docs`.
- The ABI grows by two entries at its end and one flag. Nothing in it changes.
- `match.cyworld` begins with a menu. Whoever runs it by a script sets `CY_RTS_START=match`.
