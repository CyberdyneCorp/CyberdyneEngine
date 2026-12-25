# Proposal

## Why

The editor's Play mode sounds a world: its mixer, its audio sources, and what its behaviours play. The
package of the same world is silent, and its behaviours' `Audio.play` calls fail. An author hears a game
they cannot ship.

Play mode itself had faults that a shipped game would have inherited. A loop a behaviour started went on
after Stop and through Pause. A cue a behaviour played ignored its authored bus, volume, variation and
looping. A cue that did not load was passed over without a word.

## What changes

- **One player for a project's sound.** `cy::game-backend-sound` reads the mixer, the cues and the audio
  sources, and plays them. It is what the editor's audio service already did, moved out of the editor, and
  both the editor and a packaged world use it.
- **A package carries its sounds**: the mixer, the cues and clips its sources name, and every cue of the
  project when the world runs behaviours. Each is checked by the code that plays it. One that is missing or
  cannot be played stops the packaging, by the object's name.
- **Stop and Pause hold everything a game started**, and a bus a behaviour turned down is back at its level
  the next time.
- **A cue played by a behaviour is played as authored** where the call does not say otherwise.
- **A player's volumes scale the authored levels** of a mixer's `Music` and `SFX`, rather than replace them.
- A machine with no sound device, or one that loses it, plays the game in silence and says so.
- The example level `samples/17-authored-world/playable/` has steps, a struck plate, a gate and wind.

## Impact

- Specs: `audio`, `build-and-packaging`, `gameplay-framework`.
- The C ABI does not change. A Swift game whose cues have authored settings will hear them applied.
- Builds on `play-packaged-worlds` and `add-editor-audio-tools`.
