# `src/gameplay/play/` — layer 4: spawning, and play mode

`SpawnService`, and `PlaySession`: the authored world simulated, and put back exactly.

**Governed by**: `gameplay-framework` (→ Seed at M8.a), and — since M11.b — the *Play modes*
requirement that `editor-architecture` and `live-editing` both carry. Section 5 of the M8.a tasks and
section 3.1 of M11.b's.

## Why this is a separate target from `cy::gameplay`

Read `src/gameplay/CMakeLists.txt`'s own header first — "READ THE DEPENDENCY LIST BEFORE YOU EXTEND
IT". `cy_gameplay` depends on `cy::ecs` and the core and nothing else, and that is load-bearing:
`tests/test_bypass.cpp` checks with `__has_include` that an input header is not on a gameplay
translation unit's path at all.

A play session needs `cy::scene` for the tree it spawns into, `cy::scene-serialization` for the
authored `.cyworld`, and `cy::physics-bridge` for the bodies. Adding those to `cy_gameplay` would put
four modules' headers on the include path of a suite whose whole argument is about what is *not*
reachable from it. So the dependency goes the other way: this target depends on `cy::gameplay`, and
the module above keeps its short list unchanged. `cy::servers-input` is not here either.

## What is here

| | |
|---|---|
| `spawn.h` | `SpawnRequest`, three policies, reservation, spawn points as metadata, batch spawning |
| `session.h` | `PlaySession`: `enter`, `tick`, `pause`, `resume`, `step_tick`, `step_frame`, `stop`, and the report |
|  | `PlaySession::copy_node`, a copy of an authored node and all below it, as its author left it. A copy is a row of the played world, so whoever draws that world draws it; a row whose copy is gone goes to the next, and Stop takes them all away |
| `mode.h` | `PlayMode`, its per-mode capabilities, and the refusal an unavailable mode produces |
| `launcher.h` | `RuntimeProcess`: the second runtime process, launched, supervised, and driven over a versioned line protocol |
| `driver.h` | `PlayDriver` and its two implementations — one command vocabulary, two localities |
| `joints.h` | Joints authored in a world: the `Joint` component's names, `authored_joint`, and frame B derived so both anchors coincide in the authored pose |
| `host/main.cpp` | `cy_play_runtime_host`, the binary the launcher starts. It *is* separate-process play |

## The three play modes, and the one rule that makes them worth naming

`live-editing` and `editor-architecture` name `InEditor`, `SeparateProcess` and `RemoteDevice`, and
say what they are not: *"locality SHALL be an optimisation of transport, not a different
architecture."* Until M11.b no code in this tree named any of the three, which is most of why
`editor-architecture` sat at Seed from M5. `mode.h` is the table, and `PlayConfiguration::mode`
carries the choice into a session.

**One world model, two processes, and it is measured rather than argued.**
`tests/test_editor_play.cpp` drives one authored world through one command stream in the editor's own
process and in a second runtime process this engine launches, and compares the simulated float BIT
FOR BIT. A second world model could not produce that agreement by accident, and neither could a
second `PlaySession` in the same process — see below.

### What this section said before the repair round, and why it was worth rewriting

It said the suite drove *three modes* and compared them. It did: it built three `PlaySession`s in one
process, gave each a different `PlayMode`, and compared the three results — which agree whatever the
mode argument said. `PlayModeSupport::runtime_launcher` was a literal `true` beside a comment reading
"this build carries no launcher yet", so the availability it gated was a constant, and `grep -rn
'fork\|exec\|posix_spawn\|CreateProcess'` over this directory returned four string literals and no
code. Deleting separate-process play outright would have left the suite green. M11.b's gate found it
and refused the rung.

The repair is three parts:

* **`launcher.h` launches a real process.** `Platform::spawn_process` has existed since M0 and
  nothing in `src/gameplay/` had ever called it; what it lacked was a channel, so
  `ProcessOptions::piped_standard_streams` and the three stream calls beside it were added and this
  is their first consumer. `RuntimeProcess::launch` asks the operating system for the child's
  identifier and requires the CHILD to report the same one in its handshake — an agreement no
  in-process stand-in can manufacture.
* **`driver.h` makes locality a transport.** `PlayDriver` is the command vocabulary
  `editor-architecture` requires of play mode and says nothing about where the runtime is;
  `LocalPlayDriver` calls a session here and `ProcessPlayDriver` sends the same calls, one line each,
  to the launched process.
* **`PlaySession::enter` refuses the old shape.** A session labelled `SeparateProcess` in the process
  that did the launching is the in-editor world under another name, and it is now an error naming
  `ProcessPlayDriver`. Only `cy_play_runtime_host` sets `PlayModeSupport::hosted_runtime_process`.

**Availability is measured.** `play_mode_support(platform)` resolves `cy_play_runtime_host` beside the
calling executable and asks the filesystem whether it is there; the no-argument overload answers
`runtime_launcher = false`, because a caller with no `Platform` cannot start anything. Move the host
binary out of a build directory and the suite fails at `runtime_launcher_available` — which is the
negative control the old constant made impossible.

**A mode that is not available refuses BY NAME and starts nothing.** `RemoteDevice` is unavailable in
every configuration of this tree because nothing encodes a frame — `EncodedStream` is declared on
both sides of the viewport transport and implemented on neither — so `enter()` refuses before it
snapshots the document, and the message names the mode and the missing part. `PlayModeAvailability`
also carries the rung the mode is due at, so "not yet" is a recorded decision rather than the absence
of a check.

Availability is a function of `PlayModeSupport` rather than a constant, and that is the point: the
suite flips `frame_encoder` and watches the same mode become available, then flips it back and
watches it refuse. A refusal that cannot be made to stop refusing is untested. The suite does **not**
claim a remote runtime ran — there is no machine at the other end, and what it asserts is the
capability table and the refusal, not a console.

**Standalone play can be launched stopped.** `editor-architecture` asks for standalone play to launch
*"with the debugger attached"*. Which debugger, and whether one is installed, is not an engine's to
know; the half an engine can do is start the runtime, announce which process it is, and build nothing
until told to go. `RuntimeLaunchRequest::wait_for_debugger` is that, `resume-launch` releases it, and
a case drives both — a flag that is plumbed and never exercised is the shape of the defect this
directory was rewritten to remove.

**A capability is queried, not discovered by trying.** `capabilities_of` declares what each mode can
be asked to do, and the one thing that differs — `RemoteDevice` cannot step a single *frame*, because
an encoded stream's frames are not individually addressable — differs by transport. A tick step is a
message rather than a picture, so every mode keeps it.

## `stop()` restores exactly, and here is how that is kept rather than claimed

Task 5.2: *"no residue in the document, the scene or the persistence overlay. A play session that
leaves any makes undo a lie."* Three mechanisms, in increasing order of what it would cost to fool
one:

1. **Play writes ONE thing.** The only mutating call into the authored world during a session is
   `set_transform`. There is no other in `session.cpp`.
2. **The pre-play placement of every node is kept**, and `stop()` writes each one back — the value
   that was there, into the same field of the same component.
3. **The whole file is snapshotted at `enter()` and rewritten at `stop()`, and the two byte strings
   are compared.** `PlayReport::restored_exactly` is that comparison and `restored_difference` is the
   first offset at which they differed. A future change that starts writing something else during
   play turns it false on the first run.

When the comparison fails the session re-reads the snapshot over the world — the total restore — and
reports that it had to. A caller seeing `restored_exactly == false` has found a defect **and** has a
correct world, which is the right way round.

`tests/test_play.cpp` compares the strings itself rather than reading the report and trusting it, and
runs a session twice over one world to show that the second run reproduces the first — which it
cannot if the first left a velocity, a body, a node or a nudged placement behind.

## The physics components are read by NAME out of the file's own type section

`resolve_against` matches a `.cyworld`'s declared names against the engine's `AuthoringSchema`, which
is built from the reflection registry — and physics' eight components are registered with
`register_builtin`, by name, with no reflected type behind them. So a `RigidBody` in a world file
resolves to no `reflect::TypeId`, exactly as `MeshRenderer` does for `cy_editor_services::primitives`.

It is read by name instead, out of the `type` section that `serialization-and-prefabs` requires
precisely so that data a build does not know survives a round trip. **That makes four type names and
six field names a contract across a process and a language boundary**, and it is pinned from both
ends: `kRigidBody`/`kFieldMass`/… in `src/session.cpp`, `BodyBinding`/`ColliderBinding` in
`editor/crates/cy-editor-services/src/bodies.rs`, a whole golden `.cyworld` in `tests/test_play.cpp`
and the same strings in `a_body_is_a_transaction.rs`.

The day those components are reflected, `attach_physics` becomes a lookup through `engine_type` and
nothing else changes.

**Joints are read the same way, after the bodies.** A `Joint` on body A's node names body B by
entity reference (none is the world) and carries its kind, anchor and axis in body A's unscaled
frame, and the limits, motor, ratio and break thresholds the kind reads — `joint_fields` in
`joints.h`, `JointField` in `editor/crates/cy-editor-services/src/joints.rs`, and a golden pendulum
in `tests/test_joints.cpp`. `build` syncs the bridge once so the bodies exist, resolves both handles,
derives frame B, adds the ECS `Joint` and syncs again. A joint it cannot hand over is counted in
`PlayReport::joints_refused` and the world plays without it; a live edit that rebuilds a body
rejoins every joint touching it.

## What `gameplay-framework` asks for that is not here

**Seed, and the gaps are named rather than implied.**

* **Five of the eight spawn policies.** Region, weighted random, formation, navigation-reachable and
  authority-assigned each need something this milestone does not have — a region volume, a
  spawn-weight surface, a formation description, a navmesh (M8.b) and a network authority (M9). The
  seam is `SpawnPolicy` and `select()`, and adding one changes neither the request nor any call site.
  A policy this build cannot honour is REFUSED by name rather than silently falling back.
* **Batch spawning is one call and is not yet one operation.** `SceneTree::create_node` makes a name
  unique among its siblings by scanning them, so N instances of one name cost O(N²) comparisons:
  two hundred measured **9.4 ms of CPU at -O2**, nine times a unit test's whole budget. The
  requirement's ten thousand would not finish in a frame. Closing it is a naming scheme that does not
  scan plus `World::instantiate` over the template's archetype block.
* **Session state, rules, participants and teams during play.** A `PlaySession` is the *play mode*
  half of the session model — enter, tick, stop, restore. `GameSession` and `WorldSession` are
  `cy::gameplay`'s and are not joined to it yet; a session that spanned a lobby and a play world is
  the thing that would join them.
* **Time domains.** The session runs one `SimulationClock` in `FixedStep`. Pausing is a state on the
  session rather than a per-domain policy.

## What the play modes ask for that is not here

* **`RemoteDevice` has no transport**, and the mode says so rather than pretending. See above: the
  refusal names `EncodedStream` and the rung it is due at. When an encoder lands, the only thing that
  changes is what fills in `PlayModeSupport`.
* **`SeparateProcess` is a session, not yet a launcher.** The mode is available and the live bridge
  already crosses a real socket, but *starting and supervising* a second runtime process is
  `build-and-packaging`'s and is M11.d's. `PlayModeSupport::runtime_launcher` is where that lands.

## What checks the mode table, and why it is not a grep

`editor-architecture` sat at Seed from M5 to M11 because `grep -rniI 'SeparateProcess|RemoteDevice|
InEditor' src/ editor/ tools/` returned nothing across five milestones. M11.b's first criterion was
that grep INVERTED, and M11's gate refused it in three words: *word-greps a dummy job satisfies*.
Reproduced since — with this directory deleted outright and one comment file holding the three words
added, the inverted grep passes.

Two checks replaced it, and they answer different questions:

| | |
|---|---|
| `tools/editor/play_contract.py play-modes` | the engine, the editor and both specifications name the same three modes, spell them the same way, and agree on which can step a frame and which isolate editor state |
| `cy_test_integration_editor_play` | one world, one command stream, three modes, and the simulated result compared between them |

A suite cannot establish that its own subject is the specification's subject; a contract cannot
establish that the modes run. `just quality-editor-contract` runs the first,
`integration.editor_contract_play_modes` and `integration.editor_contract_gate` run it and its own
negative cases in CI, and `m11b:play-modes-exist` names it. See `tools/editor/README.md`.
