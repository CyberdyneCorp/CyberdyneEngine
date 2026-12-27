## MODIFIED Requirements

### Requirement: Input
The input pipeline SHALL be: platform event → `InputServer` normalisation → **timestamped event
stream and per-frame snapshot** → `input-and-actions` → consumers.

This capability's responsibility ends at normalised, timestamped device events. Actions, users,
contexts, bindings, and triggers are defined in `input-and-actions`, and gameplay commands in
`gameplay-framework`.

Event types SHALL cover: key press and release with scancode, keycode, modifiers and repeat flag;
text input as UTF-8 (separate from key events); mouse motion (absolute and relative), buttons,
and wheel; touch begin, move, and end with per-touch ids; pen input with pressure and tilt;
gamepad buttons, axes, and connection changes; and gestures where the platform provides them.

Every event SHALL carry a **high-resolution timestamp** taken as close to the platform's observation
as available, and a stable device identifier — because fixed-tick resolution, replay fidelity, and
latency measurement all depend on when an event happened rather than when it was processed.

Gamepad support SHALL use SDL3 as the backend, giving controller database mappings, rumble, and
hot-plug across platforms.

What an event says beyond one control taking one value SHALL be delivered on streams beside the
control events: a key's layout character, modifiers and repeats, each finger and pen by its own
identity, and gestures. A repeat SHALL NOT be a transition. The first finger, and the pen, SHALL also
move the touch controls that actions bind. A stream nobody reads SHALL be bounded and SHALL count
what it drops.

#### Scenario: Text input is separate from keys
- **WHEN** the user types a character with a compose key or IME
- **THEN** a text-input event with the composed UTF-8 SHALL be delivered, distinct from the raw
  key events

#### Scenario: Relative mouse for camera control
- **WHEN** the mouse is captured
- **THEN** relative motion SHALL be delivered without being clamped by screen edges

#### Scenario: Controller hot-plug
- **WHEN** a gamepad is connected mid-session
- **THEN** a connection event SHALL be delivered with a stable device id and its mapping resolved
  from the controller database

#### Scenario: Events are timestamped at observation
- **WHEN** an event is delivered late because a frame was long
- **THEN** its timestamp SHALL reflect when the platform observed it, so tick resolution remains
  correct

#### Scenario: A held key repeats
- **WHEN** the platform repeats a key held down
- **THEN** the repeat SHALL be delivered marked as one, and no action SHALL see a second press

#### Scenario: Two fingers
- **WHEN** a second finger touches the screen while the first is down
- **THEN** each SHALL be reported with its own id, and the touch controls SHALL follow the first

### Requirement: Clipboard, dialogs, and system integration
`DisplayServer` SHALL expose, gated by feature queries: clipboard read and write (text and
image), native file dialogs, native message dialogs, the system cursor shape and custom cursors,
IME positioning and composition state, on-screen keyboards, screen orientation and keep-awake
control, and system tray or status items.

Each call SHALL refuse with the feature's name where the feature is absent. A native file dialog
SHALL be shown without blocking the frame loop.

#### Scenario: Feature absent
- **WHEN** native file dialogs are unavailable
- **THEN** the engine SHALL fall back to its own in-engine file dialog

#### Scenario: A native dialog that cannot be shown
- **WHEN** the platform offers native file dialogs and then fails to show one
- **THEN** the engine's own SHALL be shown in its place, and the caller SHALL NOT have to know

#### Scenario: Text copied in a game
- **WHEN** a player copies from a text field where the platform has a clipboard
- **THEN** the text SHALL be on the platform's clipboard
