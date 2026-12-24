# A script is a run's only hand

## Why

`smoke.third_person_play` holds a drawn run to the headless run of the same script. It failed once
with the drawn hero four metres away and turned 0.39 radians further, about 156 counts of a mouse.

The drawn run opens a window on the desktop and holds the mouse in relative mode, as a player's run
does. `Sdl3InputSource` read every event SDL reported, so a person's mouse was added to the script's.
Pointer motion sent with XTEST to a nested X server moves the hero in every run of the old code, and
in none of the new (`evidence/nested-x-server.txt`).

## What changes

- `Sdl3InputSource::read_script_only`: only what `Sdl3EventInjector` pushes is read, and only virtual
  gamepads are opened. SDL calls an event watch inside the push, so the injector says when it is
  pushing and no event has to carry a mark.
- The sample play host and the RTS host set it whenever an input script is given.
- The play report counts the events turned away.

The window's own events are still a person's: closing it ends the run.

## Impact

- `input-and-actions`: one requirement added.
- A person can no longer take over a run started with an input script.
