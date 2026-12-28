# Making a game playable

A game in this repository runs first as a scripted session — a timeline of synthetic key presses,
headless or drawn into images — because that is what a test can hold to a digest. This guide is the
other half: the same game in a window, a person at the mouse, the keyboard or a pad, through the
**desktop play host** in [`samples/play`](../../samples/play/README.md). `samples/15-first-person`
and `samples/14-third-person` are played under it (`just play-fps`, `just play-tps`); what follows
is what they did, and what a future game does.

![The arena played: the pause menu over the game, the look's sensitivity dragged up](../design/images/first-person-play-menu.png)

## 1. The split

| Who | Owns |
|---|---|
| the play host (C++, `samples/play`) | the window, the platform's input into the game's input server, the real-time loop, the pause, the interface the game builds through the ABI, the swapchain |
| the game's host (C++, the sample's `host/`) | its servers and adapters, its tick and its frame, its renderer — exposed as parts, not as one `frame()` |
| the game (Swift) | every decision: what the keys mean, the look and its sensitivity, the HUD, the menu, what a shot does, when a target gets back up |

The play host decides nothing about the game, and the game's host decides nothing about play: the
loop calls it, it does not call the loop.

## 2. A host that exposes its frame's parts

A scripted host's `frame()` is already five steps; the play host needs them separately, because a
real-time frame runs zero, one or several ticks and a paused one runs none:

```cpp
class MyHost {
public:
    using Step = FrameStep;                      // seconds, interpolation, paused
    cy::Status frame() noexcept;                 // the scripted run: the five below, one tick
    cy::Status pump() noexcept;                  // the scene tree's callbacks
    cy::Status tick(cy::Nanoseconds now) noexcept;   // one fixed tick, its input stamped `now`
    cy::Status drain(cy::Nanoseconds now) noexcept;  // paused: the input resolved, no tick
    void begin_frame() noexcept;                 // InputAdapter::begin_frame
    cy::Status update(const Step& step) noexcept;    // onUpdate, presentation, the mix
    cy::input::InputServer& input() noexcept;
    CyInputPointer pointer() noexcept;
    void set_pointer_over_ui(bool over) noexcept;
    void ui_event(const CyUiEvent& event) noexcept;
};
```

`cy::play::HostedGame<MyHost, MyRenderer>` turns that into a `PlayGame`. Three rules keep the
scripted run what it was — and `integration.first_person_sample` and `third_person_sample` still
hold it byte for byte:

- **`frame()` is the parts in their old order.** One `tick` at `(tick + 1) × step`, `begin_frame`,
  `update` with a default `Step` — one step's seconds, interpolation zero, not paused.
- **A tick is counted on its own.** It was `frame + 1`; in a real-time loop it is not.
- **What presentation advances by is the frame's seconds, or nothing when paused.** Lights, effects,
  the first-person spring, the camera's smoothing and the mix all take `step.paused ? 0 : seconds`;
  the behaviours' `onUpdate` takes the seconds and reads the pause.

## 3. Drawn at the frame's own time

A frame between two ticks is drawn where things are at that moment. `CyTime::interpolation` — the
ABI has carried it since 1.3 — is how far past the last tick the frame is, and each moving thing is
carried forward from the last tick by its motion over it:

```cpp
// the host: what the frame DRAWS, not what the simulation holds
cy::Transform MyHost::drawn_prop(u32 index) const noexcept {
    const cy::Transform now = bodies_->prop(index);
    if (interpolation_ <= 0.0) {
        return now;                              // a frame on its tick: exactly the tick's
    }
    return carried_forward(before_[index], now, static_cast<f32>(interpolation_));
}
```

```swift
// the game: the first-person head, and the third-person camera's focus, the same way
let ahead = Float(now.interpolation * now.fixedDelta)
if ahead > 0 { feet = feet + state.velocity * ahead }
```

A frame that falls on its tick moves by nothing, so nothing the scripted run draws or folds into its
digest changes. Draw from the `drawn_*` accessors; fold the digest from the simulation's.

## 4. Input: the platform's, through the game's actions

The play host attaches `Sdl3InputSource` to the game's input server and assigns the keyboard, the
mouse and every pad to player one; the game's action maps resolve them. Add the played game's
bindings **after** the scripted run's, so their indices — and so the arbitration — are what they
were (`play_bindings.h`):

```cpp
cy::play::scheme_binding(*reload, cy::input::key_control(Key::R)),
cy::play::stick_binding(*move, GamepadControl::LeftStickX, GamepadControl::LeftStickY),
cy::play::scheme_binding(*fire, cy::input::gamepad_control(GamepadControl::RightTrigger)),
```

A stick is a radial dead zone, rescaled so full deflection still reads one, with an actuation just
past zero: at the default half-way threshold an eased stick loses the arbitration to idle keys.

**The mouse's look is the pointer's counts**, per frame, not an action: `Input.pointer().delta`, in
window pixels with +y down like `position`. Two things made that true here: the input adapter
converted the input layer's +y-up `MoveY` into the ABI's +y-down delta (a real mouse pushed away read
as a pull before), and it now observes the events still waiting for a tick when a frame begins (a
frame that ran no tick published no motion, and a fast display juddered). The play host holds the
mouse — relative mode, raw counts — exactly while the game runs and the window has the focus.

**Rebinding** is a text file read into the input user's profile at start:

```
player.jump       keyboard/f
weapon.fire       gamepad/rightTrigger
```

A slot is the action's own: the first binding of jump is slot 0 whatever is bound before it.

## 5. The pause and the menu

Esc, a pad's Start, or the window losing the focus pauses: no tick runs, presentation stands still,
the mouse is released, and `Time.now.isPaused` is true. The game shows its menu then — CyberdyneKit's
`PauseMenu` is one — and applies what the player sets where it applies its look, once:

```swift
menu = try? PauseMenu(for: self, title: "Paused") { [unowned self] settings in
    lookSettings.lookSensitivity = FirstPersonSettings().lookSensitivity * settings.lookSensitivity
    lookSettings.invertY = settings.invertY
    try? eye?.configure(lookSettings)            // the camera's one sensitivity
}
// onUpdate
try menu?.update(paused: Time.now.isPaused)
```

`try?`, because a scripted run has no interface and refuses it. The play host reads two widget ids
and nothing else: a click on `play-resume` resumes, on `play-quit` ends the run. Only the player
resumes; a window getting its focus back stays paused with the menu up.

The HUD is the game's too — ABI 1.6 elements under `UI.root()`: the first-person crosshair, hit
marker, magazine and score are `game/Hud.swift`.

## 6. The sound and the player's settings

![The pause menu with the player's sound and display card beside the game's own](../design/images/first-person-play-settings.png)

**Heard on the platform's device.** A person's `--play` hands the game host a `cy::play::PlayAudio`
(samples/play/play_audio.h) as its `HostOptions::audio_device`, in place of the null backend the
host drives each tick: miniaudio opens PipeWire or PulseAudio (then ALSA) on Linux, CoreAudio on
macOS, WASAPI on Windows, and the server's render runs on that device's thread. It starts HELD until
the play host's first frame, so the buses are made before a thread mixes them.

```
--audio device       the platform's output (the default for a person's --play)
--audio simulated    miniaudio's null device: a real device thread, no sound card (what CI plays)
--audio off          the game host's own null backend (the default headless or with a script)
```

A device missing at start, or one that stops underneath the game — unplugged, its server gone — is
not an error: the null backend stands in, driven by the wall clock so one-shots end and streams
drain, and the device is opened again after two seconds, then four, eight, up to thirty, at the rate
the server mixes at. `play audio` in the report counts the frames each mixed, the losses, the
recoveries and the failed opens. Moving between outputs while one runs (a headset plugged in) is the
platform's to do: PipeWire, PulseAudio, CoreAudio and WASAPI move the stream.

**Three volumes.** `PlayMix` makes the buses `music` and `sfx` under the master (or finds the game's
own), routes the cues a game plays with no bus through `sfx` and its streamed tracks through `music`
(`AudioAdapter::set_default_buses`), and sets the three volumes with `AudioServer::set_bus_volume`,
which the audio thread applies at the top of its next block — a device's thread reads every bus's
volume while it mixes, so the game thread never writes one.

**Kept between runs.** What the player chose — the look's sensitivity and inverted Y, the volumes,
full screen and the window's size, and their rebindings — is `play.cfg` in the game's per-user
configuration directory, the one a packaged game's `settings.cfg` lives in
(`cy::ship::user_directories`): `$XDG_DATA_HOME/CyberdyneEngine/<game>/config/` on Linux,
`~/Library/Application Support/CyberdyneEngine/<game>/config/` on macOS,
`%APPDATA%\CyberdyneEngine\<game>\config\` on Windows. `--settings <file>` names another.

The device's compiled pipelines are kept too, as `pipelines.bin` in the game's cache directory beside it,
so only the first run compiles them. `--pipelines <file>` names another file, and a headless or scripted
run keeps none unless it is given one.

```
cyplaysettings 1
look.sensitivity = 1.5
look.invert_y = off
audio.master = 0.8
audio.music = 0.5
audio.sfx = 1
video.fullscreen = off
video.window = 1600x900
binding = 1 keyboard 0 keyboard/f player.jump
```

A `binding` line is one line of the input layer's own profile text (stable id, scheme, slot,
control, action): a game that renames an action keeps the choice, one that removes it drops it. The
file is read at start and written when the player resumes after changing something and when the run
ends — to `play.cfg.tmp`, flushed, then renamed over it, so a crash leaves the old file or the new
one. A file that does not read, or of an older or newer version, is never a reason not to start: the
defaults are used, the reason is logged with its line, and the file is moved aside to
`play.cfg.unread` at the next save rather than overwritten.

**Through the menu's widgets, and nothing else.** The host notes `Changed` events on six widget ids
— `play-sensitivity`, `play-invert`, `play-volume-master`, `play-volume-music`, `play-volume-sfx`,
`play-fullscreen` — and at start moves each to its saved value with `Toolkit::change_value`, which
announces the change as the player's own would: `PauseMenu`'s closure hears the saved sensitivity
without the game reading a file, and no ABI entry is involved. `PauseMenu` shows the four host
settings in a "Sound and display" card beside its own, whose place does not move.

A packaged game's `settings.cfg` turns `window` and `fullscreen` into flags ahead of the player's;
the play host writes the display the player chose back into it (`cy::ship::store_setting`), so the
next launch does not undo it. A window size or `--fullscreen` on the command line wins over the
saved one.

**Headless and scripted runs are untouched**: no device and no settings file unless `--audio` or
`--settings` asks, so their reports and digests are what they were.

## 7. The picture

The play host makes the Vulkan device; the game's renderer draws on it, at its own extent, and leaves
its output sampled for the presenter:

```cpp
graph.add_pass("hand off", rhi::QueueKind::Graphics)
    .read(output, rhi::Access::FragmentSampledRead)
    .side_effect();
```

The presenter scales it into the swapchain image inside a letterbox, draws the interface over it at
the window's own resolution, and presents. A resize rebuilds the swapchain and the interface
renderer, never the game's frame. (The Vulkan device's resize destroyed the swapchain and created
another under a handle it never returned; the presenter's next frame failed. It is rebuilt in place
now, and `smoke.first_person_play` resizes the window twice.)

## 8. Testing a played game

Nothing calls the game. A test writes the hands down — `play/*.input` — and the play host pushes them
through `Sdl3EventInjector` onto SDL's own queue, so they take the path a person's take:

```
10 mouse move 200 0          # counts, window pixels, +y down
20 key w down
30 focus lost
40 pad attach                # SDL's virtual joystick
41 pad axis leftStickY 1
50 mouse to 491 416          # the menu's Resume
51 mouse left down
```

`--headless` runs it under SDL's dummy video driver with no device, which is how
`integration.first_person_play` and `integration.third_person_play` run in CI; `--fixed-clock` makes
every frame one tick, so the run is reproducible frame for frame. `smoke.*_play` draw the same hands
in a window and hold the game to the headless run's, the frames to no validation error, and a 1080p
frame's work to 16.7 ms. A mean can hide a slow frame, so `smoke.third_person_play` also holds its
99th percentile and its worst frame to the budget.

`--frame-log <file>` writes a CSV row for every frame. The row has the frame's phases and the
game's own named numbers (`PlayGame::frame_scopes`: a system's milliseconds, a count). Use it to
find what a slow frame was doing (samples/play/README.md, "The frame log").

**The main thread's cores.** On a processor with fast and slow cores the play host keeps the thread
that runs the frames on the fast ones, all of them, once everything the game starts with has started.
The workers, the audio device's thread and the driver's keep the whole machine. It does nothing on a
processor with one kind of core, nor to a game that was started with cores of its own (`taskset`, a
launcher, a container). The report says what was done:

```
play cores   main=fast cpus=0-15 of=24 means=affinity freed=0 aside=0
```

`--any-core` turns it off, as does `"fast_cores": false` in `project.json` for a packaged world. A
run that draws nothing is not placed unless it is given `--fast-cores`. A program the game starts
gets the game's cores on Linux. Where something else keeps the fast cores busy the thread leaves them for a while,
and `aside` counts the times. `openspec/changes/keep-the-main-thread-on-fast-cores` has the
measurements.

## 9. Pitfalls

- **Lay out what `onUpdate` wrote before flattening.** A menu shown this frame has no rect until a
  layout runs; flattened first, it is drawn at the origin for a frame (`PlayUi::settle`).
- **Close the pads before detaching a virtual joystick.** SDL frees the device on detach; a gamepad
  still open on it is then closed through freed memory.
- **A resize can land between a frame's events and its present.** The window manager resizes the
  window asynchronously, so the present finds the swapchain out of date. The presenter follows the
  window and draws the frame again into the new swapchain, once — dropping it instead lost a frame
  per resize, which `smoke.first_person_play`'s resize case caught (149 of 151 presented).
- **A real desktop changes focus under a film.** Captures and timed tests pass `--no-focus-pause`.
- **The toolkit's widgets belong under the screen's root.** Started with its own root, a document's
  anchors were a zero-sized parent's and the menu sat in the corner.

## 10. Not built yet

- Metal and D3D12 compile the present shader; the play host makes a Vulkan surface only, and it ran
  on Linux with an RTX 5060.
- An in-game rebinding screen: a rebinding is made with `--bindings <file>` and kept from then on.
- The RTS's Esc menu sets the volumes; its window's size and full screen are its command line's.
- A bus volume a game sets through the ABI (`audio_set_bus_volume`) is still written on the game
  thread; the play host's own volumes go through the queue.
