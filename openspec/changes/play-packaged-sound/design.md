# Design

## Shared, not copied

`AudioAuthoring` held three things: the parsers and the player, the editor's previews, and the editor's
wire format. The first is now `ProjectSound` in `src/game_backend/sound`. `AudioAuthoring` derives from it
and keeps the other two. A packaged world has a `ProjectSound` and no editor code.

The module is at the ABI layer because it owns the adapter that Swift's `Audio` reaches.

## What a package carries

A source names its cue, so a world without behaviours needs only what its enabled sources name. A
behaviour names a cue by a string that can be computed, so no reading of the source can say which ones it
plays. A world with behaviours therefore carries every cue of its project, and a broken cue anywhere in the
project stops the packaging. Files under `build` and in hidden folders are not the project's.

The files are carried as they are. A `.cycue` clip is already 48 kHz PCM16, the form it is played in, so
there is nothing to convert; the cook decodes each one to prove that it plays. The package's own list with
its digests decides what the game loads. An altered sound is refused as any altered file is.

## Order

The sounds are loaded and the adapter is bound before the behaviours start, so `onCreate` can play one. The
world's own sources start after them. On the way out the sounds stop first.

`WorldGame` gives the play host its audio server, for the player's volumes, and not its adapter. The host
would send a cue that names no bus to its effects bus; the editor sends it to the master.

## Not in this change

- Streamed music. `Audio.stream` finds no track in Play mode or in a package: a project has no form for one.
- A source follows nothing. It sounds from where it was authored, in both.
- Two cues with one file name: a behaviour gets the one whose path sorts last, in both.
