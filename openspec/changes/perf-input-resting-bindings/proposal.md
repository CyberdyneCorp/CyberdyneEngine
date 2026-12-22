# Proposal: the input tick skips bindings at rest, whatever their trigger kind

## Why

`integration.input_scale` holds a full-tilt tick of eight players to 333 us. On the hosted Windows
runner in `dev` (MSVC, assertions on) it costs about 335 us in every round (CI job 157347552415), so
the budget is now asserted in `profile` and `release` only (`fix-input-scale-timing`). This change
makes the tick itself cheaper, so that the figure has margin in `dev` too.

Measured first, with counters in a temporarily instrumented build: `InputUser::finish_tick` visited
every `Hold` and `Tap` binding on every tick, 288 of each user's 384, because their trigger kind is
time-based. Most of those visits did nothing. A hold that is not held, a tap that finished and a hold
that completed read the clock only while actuated or on an event, and the evaluation republished
zero flags and rewrote the action record with what it already held. The rest of the tick went to
evaluations events provoke, to the end-of-tick evaluation of smoothed sticks (a `Smooth` processor
reads the clock), and to per-action loops over all thousand actions.

## What Changes

- `InputUser::rests()` decides whether the end-of-tick pass visits a binding. As before, an idle,
  unactuated level trigger rests. New: a binding rests when it is steady, has nothing to republish
  (`steady_flags == 0`) and is the only binding of its action (`ResolvedBinding::sole_binding_of_action`,
  computed at `rebuild()` from a per-action count sized at `configure()`). Being the only binding is
  what makes skipping exact: with a second binding, which one the action record ends the tick with
  depends on which was published. A resting binding is still explained by `classify_idle()`.
- A `Hold` short of its duration is never steady (unchanged), so it is never skipped. A full pass
  and tracing turn the skip off, as they already turn off republishing.
- `begin_tick()` resets claims and outcomes with two dense fills instead of one indexed store per
  action. The command frame and buffered-intent expiry walk the actions `configure()` listed as
  having a frame slot or a buffer window instead of all of them.
- Not changed: processors (their numerics are untouched), the trigger state machines, arbitration,
  the 333 us budget and where it is asserted.

## Impact

- `input-and-actions`: ADDED *Bindings at rest are not evaluated at the end of a tick*.
- New suite `integration.input_resting`: a skipping server and a full-pass reference in lockstep
  over 1200 scripted ticks (three users, two devices each, every trigger kind, one- and two-binding
  actions, events on tick boundaries, focus and accessibility changes), every record compared after
  every tick and against a digest recorded from main before the change; a rebinding in the middle
  of a hold; stated trigger ticks at hold and tap boundaries; the quiet-tick evaluation count; a
  traced resting binding.
- Engine code: `src/servers/input/src/user.cpp`, `user.h`. Docs: `src/servers/input/README.md`.
