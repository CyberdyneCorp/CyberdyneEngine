# samples/play — the desktop play host

What turns a game that runs scripted into one a person plays: a window, a mouse, a keyboard and a
pad. `samples/15-first-person` and `samples/14-third-person` are played under it with `--play`
(`just play-fps`, `just play-tps`), and a future game gets the same window, input, loop, pause and
presentation by implementing one interface.

![The first-person arena played: a target shot down, the hit marker red on the kill](../../docs/design/images/first-person-play-hit.png)

```
just play-fps                                  the arena in a 1280x720 window
just play-tps --window 1920x1080               the hillside, larger
just play-fps --fullscreen --no-vsync          borderless at the desktop's size, uncapped
just play-fps --bindings my-keys.txt           a player's rebinding (below), kept from then on
just play-fps --audio simulated                miniaudio's null device in place of the sound card
just play-fps --settings my.cfg                the player's settings from another file
cy_sample_first-person --play --headless ...   SDL's dummy video driver: no display, no device
just capture-play-fps / capture-play-tps       the films and stills in docs/design/
```

## What it owns, and what it does not

| | Owned here | The game's |
|---|---|---|
| the window | `Sdl3DisplayServer`: resizable, v-sync, full screen; focus and resize events | its title |
| input | `Sdl3InputSource` feeding the **game's** input server; the keyboard, the mouse and each pad assigned to player one; the mouse held (relative mode) while the game runs | its actions and bindings — the engine's action maps, rebindable |
| the loop | `run_host_loop`, the engine's one frame `while`; fixed sixty-hertz ticks, a frame's interpolation (play_clock.h) | what a tick and a frame do |
| the pause | Esc, a pad's Start, the window losing the focus (pause.h); the simulation stops, the mouse is released | what the paused game shows — its menu |
| the interface | CyberUI's store, text and toolkit, and the ABI's `UiAdapter` the game binds (play_ui.h) | every element and widget in it: HUD and menu are Swift |
| the sound | the platform's output device through miniaudio, the null backend standing in when it is missing or lost; music and effects buses (play_audio.h) | its sounds and its own buses |
| the player's settings | the look, the volumes, the display and the rebindings, kept in the user's configuration directory (player_settings.h) | applying the look settings its menu hands it |
| the picture | a Vulkan device, the window's swapchain, the game's picture scaled into it, the interface over it (presenter.h) | the picture: the game's own renderer draws it, on this device |

It decides **nothing** about the game. `PlayGame` (play_host.h) is five calls — `input()`,
`tick(now)`, `drain(now)`, `frame(clock)`, `draw()` — and `HostedGame` (hosted_game.h) is them for
any host that exposes a scripted frame's parts, which both samples' hosts do.

## One frame

```
the input script's events for this frame, onto SDL's queue    (input_script.h)
pump the platform           SDL's queue drained: the input source's watch feeds the input server
window events               close → exit, resize → the swapchain, focus lost → pause
Esc or Start pressed        → the pause toggled
the interface's requests    a click on `play-resume` resumes, on `play-quit` quits
the mouse                   held exactly while the game runs and the window has the focus
the clock                   the frame's ticks and its interpolation
paused:   game.drain(now)   the input resolved at the last tick: the menu's cursor moves, and
                            nothing pressed meanwhile reaches the next tick as an edge
running:  game.tick(now) × ticks
game.frame(clock)           the interface's frame, the behaviours' onUpdate, presentation; the
                            frame's text (typed or composed through an IME) goes to the focused
                            text field, never to the game's actions; Backspace, Delete, the
                            arrows and the shortcuts edit it, with the desktop's clipboard
text services               on while a text field has the focus, off otherwise (SDL_StartTextInput)
game.draw() → present       the picture, letterboxed; the interface over it at the window's size
```

A script also turns the wheel: `45 mouse wheel -1` is one notch towards the person at frame 45.
And `57 close` closes the window, as its close button does.

**The window is closed.** The game has one more frame, whose clock is `closing`, to keep what the player would lose. A packaged
world's behaviours read it as `Time.now.isClosing` (`CY_TIME_CLOSING`).

**A script is the only hand.** While an input script plays, the desktop's own keys, pointer, text and
gamepads are not read, so a scripted run repeats with somebody at the mouse. `turned_away` in the
`play loop` line counts them.

**The main thread's cores.** `play_host.cpp` keeps its thread on a hybrid processor's fast cores while
it draws (`cy/platform/thread_placement.h`); `--any-core` leaves it to the system, `--fast-cores` asks
for it in a run with no picture, and the `play cores` line says what was done and why not.

**Interpolated presentation.** A frame between two ticks is drawn at its own time:
`CyTime::interpolation` is how far past the last tick it is, and each moving thing is carried
forward from the last tick by its motion over it — the props, the targets and the hero by their
hosts, the first-person head and the third-person camera's focus by the Swift game. A frame that
falls on its tick — every frame of a scripted run — moves by nothing, so the scripted runs and their
digests are byte for byte what they were.

**The pause.** The game reads it in `Time.now.isPaused`, and CyberdyneKit's `PauseMenu` shows itself
while it is true. Only the player resumes: a window getting its focus back stays paused with its
menu up, so a click back into the window does not land in the game.
A game that asks for `Play.restart()` in its pause gets it there: the world starts over and is not paused. The
interface and the input contexts of the old one are gone by then.

**The two names.** The whole contract between a game's menu and the host is two widget ids: a click
on `play-resume` resumes, one on `play-quit` ends the run. Every event still goes to its owner first.

## Controls, and rebinding them

The keys, the mouse and the pad are each sample's action maps (`host/content.cpp`,
`host/level.cpp`); the pad's sticks are radial dead zones (play_bindings.h). A player's file of
overrides is read into the input user's profile at start (bindings_file.h):

```
# action          control              slot (optional)
player.jump       keyboard/f
weapon.fire       mouse/right
player.crouch     gamepad/north
```

A line naming an action the game did not declare, or a control the input layer has no path for,
refuses the whole file and names the line.

## The sound and the settings

A person's `--play` is heard on the platform's output device and keeps what the player chose in
`play.cfg` in the game's configuration directory; a headless or scripted run does neither unless
`--audio` or `--settings` asks. The device, its fallback and recovery, the buses, the file's format
and its atomic save are `docs/guides/playing-a-game.md`'s section 6. The menus' contract grows from
two widget ids to eight: `play-sensitivity`, `play-invert`, `play-volume-master`,
`play-volume-music`, `play-volume-sfx` and `play-fullscreen` are noted as they change and restored
at start.

## The frame log

`--frame-log <file>` writes one CSV row for each frame the host runs (frame_log.h). Each row has the
frame's number, whether it is one of the warm frames the statistics leave out, its phases in
milliseconds (input, simulate, update, draw, present, work and the whole frame), and the game's own
numbers for that frame. A game reports those through `PlayGame::frame_scopes` and names each one.
`HostedGame` collects them from the game's host and renderer when they have `frame_scopes()`.

```
just play-tps --frame-log frames.csv
awk -F, 'NR > 1 && $2 == 0 && $8 > 14' frames.csv     # the slow frames, phase by phase
```

The `play frame` line's mean and 99th percentile tell you a frame was slow. A row tells you which
part of it was slow and what the game was doing. The third-person game's 25 to 35 ms frames were
traced this way. They were the game's update, every time the hero crossed a GI brick, and the
distance field was re-solving the slab it uncovered from every placement
([third-person-demo.md](../../docs/guides/third-person-demo.md#frame-spikes)).

`--draw-unseen`, with `--play`, opens no window and still draws every picture on the device: for timing a run, or
for `--capture`, while somebody works at the screen. The packaged world's player has it
(`samples/17-authored-world`), and its rows have the device time of the opaque, sun and lamp shadow passes, the
characters, the poses worked out and the shadow draws.

## A lost graphics device

The game ends with a report of what the card was doing, and the player is told
(`loss_message.h`): in the system's own message box when somebody is at the window, on stderr always.
[When the graphics device is lost](../../docs/guides/graphics-device-loss.md) has the rest.

## The tests

| Suite | What |
|---|---|
| `unit.play_audio` | the output device: held until the first frame, a loss, the null backend's wall-clock mix, the backoff, a recovery, a device at another rate refused; the buses |
| `integration.play_settings` | the settings file: its round trip, every kind of corrupt line, an older and a newer version, a save cut short, the unreadable file set aside, the widgets, a rebinding carried into a fresh input server |
| `integration.play_audio_device` | a tone on the effects bus reaching miniaudio's null device's own thread, at the player's volume |
| `unit.play_host` | the clock (a fast display, a hitch, a pause, a fixed clock), the pause and the focus, the rebinding file, the input script, the frame log and `--frame-log`; what a player is told when the graphics device is lost |
| `integration.play_host_without_vulkan` | the host linked as a `CY_RENDERER_VULKAN=OFF` build links it, against `presenter_unavailable.cpp`, in every build: the presenter refuses to start and names `--no-draw`, and a headless window opens and closes; and a scripted `compose`/`text` sequence reaches a focused text field as committed UTF-8 while the keys pressed meanwhile type nothing; and a mouse moved or a key pressed during a scripted run changes nothing |
| `integration.sdl3_injector` | a key, the mouse and a virtual pad pushed through SDL's queue arrive as a person's would, and a source reading the script alone turns a person's away |
| `integration.first_person_play`, `integration.third_person_play` | each sample played headless with scripted hands through the platform: the look per mouse count, the walk, the shot that hits, the pause on focus loss, the menu's Resume and Quit, the pad, the rebinding, the magazine, the respawn |
| `smoke.first_person_play`, `smoke.third_person_play` | drawn on a device: every frame presented without a validation error, the game the headless run's, a resized window still presenting, and a 1080p frame's work under 16.7 ms; the third-person game's 99th percentile and worst frame too, and the device's time for them from its frame log |

## What is not here

- **Vulkan only.** Metal and D3D12 compile the present shader (`just build-shaders --strict`); this
  host makes a Vulkan surface only, and its presentation was run on Linux with an RTX 5060. A build
  without the Vulkan renderer compiles `presenter_unavailable.cpp` in place of `presenter.cpp`: its
  presenter refuses to start, and a game is played with `--no-draw`.
- **No rebinding screen.** A rebinding is a `--bindings` file; once applied it is kept with the
  settings. The pause menus have no control for it.
- **Device audio ran on Linux.** PipeWire's PulseAudio server on this host, and miniaudio's null
  device in CI; CoreAudio and WASAPI are miniaudio's, compiled on macOS and Windows and not played.
