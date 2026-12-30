# Design

## A world is one thing from its start to its end

The menu could have been a state of the match. Then every behaviour would have to be put back when a match begins, and
one that is forgotten makes the second match another than the first. `Play.restart()` already starts a world over as it
was authored. So a world is the menu, a new match, or a saved match, from its first step to its last, and whoever wants
another says so in a static of the module (`Session`) and has the world start over.

Behind the menu nobody has a fixed step, so the map stands still, seen from above its middle without the fog. A map
without a `Menu` node, such as `ridge.cyworld`, is always a match.

## Who writes what

Much of what decides a match is the engine's: transforms, agents and the ways they follow, blows about to land, arrows in the
air, the fog. The rest is in the members of the behaviours. The engine cannot see those and the game cannot see the
engine's, so each writes its own part. The file is a head, the game's part and the engine's.

**The engine's part** (`play_state_save`) is taken between two steps. It has every node, what `spawn` made, the exports,
navigation, combat and the fog of war. It refuses a world with characters or with bodies the solver moves, whose state it
could not put back whole.

**The game's part.** Each behaviour that knows something has one function, `keep(in:)`, which both writes and reads.
With two functions, sooner or later a field is written and not read. Exports are not written there; the engine has them.

## Going on, in two steps

1. In the first step the game hands the engine its part. The engine makes everybody who was spawned, under the number
   they had, because orders and targets name each other by it.
2. In the second they are told that they are ready and take back what they knew. All are reminded at once, by whichever
   comes first, as some have no step of their own. At its end the engine puts its part over whatever the two came to, and
   compares.
3. The third is the step after the saved one.

Until then the page is black and says "Loading". When any of it does not fit, the world starts over as the menu, which says why.
Nothing is half-loaded, because the world that failed is thrown away.

## A file that is not to be trusted

The head has a magic, a version, the size and a sum of the rest, and a sum of itself. All of that is checked before a match is left, so a refused
file costs nothing. The engine checks its own version and that the world is the same one. Counts are checked against
the bytes that are left before anything is allocated. A sum is no signature: whoever writes a file on purpose with the
right sums gets as far as the checks of the values.

The version is of the format. When the behaviours keep something else, it has to be raised, and older saves are then
refused; none are converted. A map that is changed is another map, and its saves are refused too.

## Saving without holding a frame up

What takes long is the disk's flush, up to some 25 ms. `write_atomic` was split in two (`StagedFile`): the bytes are with
the system when the call returns, and a thread waits for the disk and then gives the file its name. A reader, the next write
and the end of the game wait for it. A game that is killed at any moment has the old file or the new one.

So a flush that fails later is logged, and the player was told "Saved". A disk that is full fails at the write, which
is told.

## The pause is the host's

Escape already pauses a packaged game, and with it the steps. The game's page is what
is shown then. The host resumes on any Escape, so Escape in a page of the pause resumes the match instead of going back.
In the title's pages it goes back. A plan in hand is let go of first, as before, since the game takes that Escape.

In the editor's Play Escape gives the mouse back to the author and never reaches the game, so the pause does not
open there. The title and its pages work, Quit says to press Stop, and there is nowhere to save, which the pages say.

## Leaving

Main menu and Quit save the match to the autosave first and so do not ask. They ask when that fails. Load and New match
ask before something is lost. Closing the window gives the game no moment to save: the last autosave is what is left.

## What is not kept

Where a walking or standing clip is in its cycle, and the sound counters. Neither decides anything.
