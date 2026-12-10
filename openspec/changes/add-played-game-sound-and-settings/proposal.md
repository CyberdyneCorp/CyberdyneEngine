# A played game is heard, and keeps its player's settings

## Why

The playable first-person, third-person and RTS games (#149, #150) were silent: a played game mixed
into the engine's null audio backend, which is what a scripted run does. And whatever the player
chose in the pause menu — the look's sensitivity, the inverted Y — or in a rebinding file lasted as
long as the run.

## What changes

- **The platform's output device in `--play`.** `cy::play::PlayAudio` is an `AudioBackend` over
  miniaudio (PipeWire or PulseAudio, then ALSA, on Linux; CoreAudio on macOS; WASAPI on Windows),
  handed to the game host in place of its own null backend. A device that does not open at start
  or stops underneath the game falls back to the null backend, driven by the wall clock so the
  mix still advances, and is opened again every so often (two seconds, doubling to thirty) at the
  rate the server mixes at. `--audio device|simulated|off`; `simulated` is miniaudio's null device,
  a real device thread with no sound card, on every CI host.
- **Music and effects buses.** `PlayMix` routes a game's cues through `sfx` and its streamed tracks
  through `music` (`AudioAdapter::set_default_buses`) and sets the master, music and effects volumes
  from the player's settings.
- **`AudioServer::set_bus_volume`**, a bus's volume through the command queue: a device's thread
  reads every bus's volume while it mixes, and `BusGraph::set_volume` from the game thread wrote it
  underneath that thread.
- **The player's settings file.** `play.cfg` in the game's per-user configuration directory — the
  one #155's packaged settings.cfg lives in (`cy::ship::user_directories`): XDG on Linux,
  Application Support on macOS, %APPDATA% on Windows. Versioned (`cyplaysettings 1`); a file that
  does not read, an older and a newer one are the defaults with the reason logged, and an unreadable
  one is set aside as `play.cfg.unread` rather than overwritten. Written to `play.cfg.tmp`, flushed
  and renamed, when the player resumes after a change and when the run ends. It holds the look's
  sensitivity and inverted Y, the three volumes, full screen and the window's size, and input user
  0's rebindings in the input layer's own profile text. Shared by the first and third person
  (`samples/play`) and the RTS's `--play`.
- **The menu's widgets are the contract.** The pause menus name their settings widgets
  (`play-sensitivity`, `play-invert`, `play-volume-master|music|sfx`, `play-fullscreen`); the host
  notes their `Changed` events and, at start, moves each to its saved value with
  `Toolkit::change_value`, which announces the change to the game as the player's would.
  CyberdyneKit's `PauseMenu` gains a "Sound and display" card beside its own; the RTS's Esc menu
  gains the three volumes.
- **A packaged game's display.** `cy::ship::store_setting` writes the chosen window size and full
  screen back into settings.cfg, whose flags come ahead of the player's.

## Impact

No ABI entry is added or changed. Headless and scripted runs keep the game host's own driven null
backend and read no settings file unless `--audio` or `--settings` asks, so their reports and
digests are what they were.
