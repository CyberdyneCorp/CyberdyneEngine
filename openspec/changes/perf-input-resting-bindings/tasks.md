# Tasks

## 1. Measure

- [x] 1.1 Count where the full-tilt tick goes (end-of-tick visits by trigger kind, republished, evaluated, event-provoked) and sample it; `evidence/timings.md`.

## 2. Engine

- [x] 2.1 `InputUser::rests()`: a steady binding with nothing to republish that is its action's only binding is not visited at the end of the tick; `classify_idle()` still explains it.
- [x] 2.2 `ResolvedBinding::sole_binding_of_action`, computed at `rebuild()` from a count sized at `configure()`.
- [x] 2.3 Dense claim and outcome resets in `begin_tick()`; the command frame and buffered-intent expiry walk only the actions that have a slot or a window.

## 3. Proof

- [x] 3.1 `integration.input_resting`: lockstep against a full-pass reference, a digest recorded from main, a rebinding mid-hold, stated hold and tap ticks, the quiet-tick evaluation count, tracing.
- [x] 3.2 Mutations in `evidence/mutate.py`, output in `evidence/falsification.txt`: each condition of the rule removed turns a suite red.
- [x] 3.3 Before and after timings, Linux dev and release, in `evidence/timings.md`, with the hosted Windows figures and why they are not a comparison.

## 4. Docs

- [x] 4.1 `src/servers/input/README.md` describes the resting rule.
