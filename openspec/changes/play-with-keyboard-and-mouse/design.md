# Design

## Decisions

**1. The editor sends controls, not actions.** A batch names what was pressed as the engine names it,
`keyboard/w` or `mouse/moveX`, and `RemoteInput` submits it as an event of a keyboard and a mouse assigned
to user 0. From there it is the packaged game's path: the same server, the same `gameplay_input.h`. The
editor knows no action, so it cannot come to map one differently.

**2. Names on the wire.** A control the runtime does not know is refused by its name, as a play state is. A
number would be read as the nearest key. Keys are taken by their place on the keyboard, as SDL's scancodes
are, and only those the engine has a name for are sent: a test compares the two lists.

**3. A batch has a schema of its own.** The message is tag 21; its payload is versioned apart, as a service
request's is. A batch is applied whole or not at all, and a refused one also releases what was held,
because what is held is no longer known. Only refusals are answered.

**4. The toolkit's events are taken before the toolkit reads them.** `raw_input_hook` runs ahead of egui, so
exclusion is one filter and not a check in every shortcut, field and panel. Key releases still pass, or
egui would go on believing a key was down.

**5. What is still held afterwards.** A person who presses Escape with `W` down goes on holding it, and the
system goes on repeating it. Those repeats, and the letters they type, are dropped until it comes up.

**6. Two ends release.** The editor sends "let go" however the game loses the input. The runtime also lets go
on pause, on stop, when the editor's connection closes, and when a graph breakpoint pauses the game, because
an editor that has gone cannot say so. Stop resolves the releases at once: the input server outlives the
session, and a key left down would be the next session's first press.

**7. The cursor.** X11 has no locked cursor, so there and on Windows it is confined to the window and hidden;
on Wayland and macOS it is locked. Motion is read from the device either way, not from the cursor.

## Limits

- The seven actions are fixed; `add-project-input-actions` lifts this.
- Escape never reaches the game, and there is no gamepad through the editor.
- After a pause the Game view has to be clicked again.
- Only the keys the engine has a name for are sent, which leaves out digits and function keys until
  `add-project-input-actions`.
- `Ctrl` with `C`, `X` or `V` reaches the editor as a clipboard event and not as a key, so the game misses the
  letter.
- Tested by hand-like input on Linux and X11 only.
