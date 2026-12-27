# `src/servers/input/` — CyberInput

Layer 2. Turns normalised, timestamped device events into semantic actions and per-tick command
frames. Section 4.1 of the M4 tasks; the governing specification is `input-and-actions`.

## The boundaries are the specification

```
platform/desktop-sdl3/  ──►  src/servers/input/  ──►  src/gameplay/
   timestamped events          users, contexts,          commands
   (no coalescing)             bindings, actions
```

The platform layer ends at normalised, timestamped device events. This layer owns users, contexts,
bindings, processors, triggers and actions. Gameplay owns commands. *"A gameplay system that reads a
key code has crossed a line, and so has an input layer that writes a transform."*

Both halves of that sentence are enforced by the build rather than by review:

* This module is layer 2, so it cannot include `cy/backends/**`, `cy/rendering/**`, `cy/scene/**`,
  `cy/runtime/**` or an ECS world. There is no transform reachable from here, and
  `set_reference_frame()` takes three vectors precisely so that a camera-relative binding needs no
  camera type.
* `src/gameplay/` declares **no dependency on this module**, so a gameplay translation unit cannot
  include these headers at all. See `src/gameplay/README.md` and `design.md` §3.

## The file to read first

`src/user.cpp`, and the test that drove it: `tests/test_fixed_tick.cpp`.

`design.md` §5 names the defect this milestone exists to avoid: *"the implementation most likely to
be written is 'sample the current state each tick', which works in every manual test and loses
inputs precisely when the frame rate is uneven — which is when players notice."*

The resolution is therefore three phases and not one:

1. `begin_tick()` clears the per-tick half of every action record — the flags and the two transition
   counts — and keeps the level half. It walks only the records `publish()` wrote last tick. Every
   other record already holds that reset, so a thousand-action set costs what was touched.
2. `observe()` is called once per accumulated event, **in `(timestamp, sequence)` order**, and
   re-evaluates only the bindings that read the control the event touched. Every rising edge
   increments `press_count`; every falling edge increments `release_count`.
3. `finish_tick()` advances the triggers that depend on elapsed time rather than on an event — a
   hold reaching its duration, a pulse repeating — and builds the command frame. A binding whose
   last evaluation left its phase unchanged and that reads no clock is *steady*: re-evaluating it
   would publish the same flags, so the pass publishes them without gathering or processing. A
   `Sequence` or `Pulse` trigger, a `Smooth` processor or a mouse delta reads the clock, as does a
   hold short of its duration. A steady binding with nothing to publish — not pressed, not
   triggered — that is the only binding of its action is *at rest* and is not visited at all, only
   explained (`classify_idle()`): its evaluation would rewrite the record with what it already
   holds. That is where a time-based trigger goes once it is let go (a hold not held, a tap that
   finished or was cancelled, a completed hold), so an idle `Hold` or `Tap` costs no more than an
   idle `Down`. A second binding of the same action keeps both evaluated, because which of the two
   the record ends a tick with depends on which was published. A device lifecycle change, a focus,
   setting or accessibility change, or tracing forces every binding through in full.
   `integration.input_resting` drives a skipping server and a full-pass reference in lockstep and
   compares every record after every tick, and against a digest recorded before the rule existed.

A press and a release inside one window therefore leave `press_count == 1` and `release_count == 1`
behind, with the *level* back where it started. Both facts are true at once, and that is the point.

`test_fixed_tick.cpp` ends with a negative control that computes what a level-sampling resolver
would have answered on the same events and asserts the two differ — so the file's green cannot
become vacuous.

## What is here

| Header | What it owns |
|---|---|
| `types.h` | Device kinds, resolved `Control`s, action value types, `Interpretation`, trigger kinds and phases, schemes, `EventSource`. The one path parser lives in a `cook` namespace. |
| `event.h` | `DeviceEvent` and the accumulation window. **Never coalesces**; drops are counted and reported. |
| `device.h` | Devices, capabilities, lifecycle, the reconnection memory, and the keyboard/mouse ownership policy. |
| `action.h` | Action declarations, the two identities (stable and dense), and the compact per-user state record. |
| `binding.h` | Processors (numerical), modifiers (contextual), composites, mapping contexts. |
| `profile.h` | Player overrides and the explicit rebinding flow with its conflict policy. |
| `scheme.h` | Control schemes, and detection with **both** a significance threshold and hysteresis. |
| `frame.h` | The per-tick `CommandFrame`, and the text stream: `TextEvent`, and `utf8_prefix()`, which cuts composed text only at code-point boundaries. |
| `cooked.h` | The cooked input tables — actions with their stable ids, contexts, bindings — their binary encoding, and `install_input_tables()`, which declares and registers them. The authored `.cyinput` asset and its importer live in `tools/import/` (`input_map.h`). |
| `diagnostics.h` | Why an action did not trigger, per-processor values, the event trace, the latency view. |
| `server.h` | `InputServer`: users, contexts, the window, and `resolve_tick()`. |

## Two decisions worth knowing

**An override addresses a component, not a binding.** `{action stable id, scheme, slot}` where
`slot = binding_ordinal * kMaxComponents + component_index`. That is what makes *"full remapping
including composite elements"* expressible: a player may rebind the `A` of WASD without touching the
other three. It is also why an override survives a content update — the stable id survives a rename
and a reorder, and a binding index would not.

**Every setter that can change what an idle binding produces marks the next resolution as a full
pass.** The evaluation path deliberately touches only the bindings whose controls changed, so a
dead-zone slider changed through a reference would appear not to work until you wiggled the stick.
`set_accessibility`, `set_setting`, `set_state`, `set_focus`, `set_text_entry_active` and
`set_reference_frame` all set the flag, and there is no accessor that could bypass it.

## Headless is the default, not a mode

`initialize()` opens no device and never fails for want of one. A device exists when something calls
`devices().connect()`. Every case in `tests/` runs with no platform layer at all, which is what makes
them tests of the model rather than of SDL — and it is the same path a dedicated server takes.

## What is thinner than the tasks claim

* **Input assets are cooked, and stable ids come from a manifest beside the asset.** A `.cyinput`
  asset is imported by `tools/import`'s `InputImporter` into the tables `cooked.h` encodes, through
  the derived data cache and the import derivation key. Stable ids are allocated by the asset's own
  identity manifest (`<asset>-ids`, `assign_input_identities()`), read through the import resolver
  so that assigning or renaming an action re-cooks the asset. It is a manifest per input asset, not
  an entry in `identity/manifest.toml`, which names assets rather than the actions inside one.
  A project's own actions are one such asset, `game/input/actions.cyinput`, which
  `cy::import::cook_project_input` reads for the editor's Play and for the package. The editor's reader and
  writer of the format, `cy-editor-services/src/input_map.rs`, is held to this one by
  `tools/import/tests/data/input_map_cases.txt`.
  A context may end in `cursor free` or `cursor held`, and `InputServer::cursor_mode()` answers for a user: free
  while any context on their stack asks. The cooked format is version 2 since.
  `InputServer::binds()` answers whether one of those contexts binds a control. The play host asks it about Escape
  and Start: they pause the game except while the game has a context pushed that binds them.
* **Interface routing is the focus-layer half only.** Focus layers, pass-through and text-entry
  suppression are implemented here. Platform text reaches the stream from SDL's text-input and
  text-editing events (`Sdl3InputSource`), and the shared play host feeds it to the focused text
  field and turns the window's text services on only while one has focus.
* **Performance is measured at the stated population, not at every load.** `integration.input_scale`
  resolves eight users holding eight pads each, a thousand actions and 384 bindings per user for
  twelve rounds of thirty-two ticks: zero allocations (the server's allocator and the global heap
  both counted), a tick with no change evaluates no binding (`InputUser::bindings_evaluated()`), and
  the median tick with every player in play is under 2% of a 60 Hz frame in `profile` and `release`
  builds. `debug` and `dev` print that figure without asserting it, because their assertions are
  part of what they measure (about 335 us on the hosted Windows runner in `dev`); they still fail on
  any allocation. With all sixty-four pads moving at once it still allocates nothing, but that burst
  is printed rather than held to the budget. The suite is `RUN_SERIAL`: a timed median taken beside
  other suites measures them, not the server. The budget holds the fastest round's median, not one
  median over every tick: a hosted runner that ran slow for a stretch of the run took a single
  median to 371 us, and the fastest round still fails when the code is slower, because every round
  is.
* **The pose value type is declared and unfed.** `ActionValueType::Pose` and `ActionValue::rotation`
  exist so that tracked devices need no model change; no backend produces one.
* **Windows and macOS are unverified.** The SDL3 event source is written against SDL3's own API and
  compiles here; only Linux was executed.
