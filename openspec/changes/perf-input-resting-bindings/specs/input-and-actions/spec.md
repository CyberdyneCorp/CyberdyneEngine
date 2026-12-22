# input-and-actions Spec Delta

## ADDED Requirements

### Requirement: Bindings at rest are not evaluated at the end of a tick
The end-of-tick pass SHALL NOT evaluate a binding whose evaluation cannot change what its action
reports, whatever its trigger kind. A binding is at rest when it is the only binding of its action,
its last evaluation left its trigger's phase unchanged, it is neither pressed nor triggered, and
nothing reads the clock for it (no `Pulse` or `Sequence` trigger, no `Smooth` processor, no mouse
delta). A `Hold` short of its duration SHALL NOT be at rest. Skipping a binding at rest SHALL leave
every action record identical to evaluating it: flags, transition counts, value, phase, winning
binding and outcome, on every tick. A full pass (a settings, focus, accessibility or device change)
and an enabled trace SHALL evaluate every binding as before.

#### Scenario: A finished tap and an abandoned hold cost nothing on a quiet tick
- **WHEN** a user's holds, taps and double taps have been pressed, released and left alone
- **THEN** a tick with no event SHALL evaluate none of them, and each action SHALL still report why
  it produced nothing

#### Scenario: Triggers fire on the same ticks
- **WHEN** the same events are resolved with resting bindings skipped and with every binding
  evaluated, including presses and releases on the tick boundary, duration boundaries, a rebinding
  in the middle of a hold, focus and accessibility changes, several users and several devices
- **THEN** every action record of every user SHALL be identical after every tick

#### Scenario: A hold still completes with no event
- **WHEN** a hold is pressed and nothing else happens
- **THEN** it SHALL trigger on the first tick whose timestamp is at least its duration after the press
