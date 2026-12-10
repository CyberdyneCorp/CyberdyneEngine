## MODIFIED Requirements

### Requirement: Lockstep frames
Under the `Lockstep` profile, simulation SHALL advance from **lockstep frames**: for each tick, the
set of participants' commands and a reference to a previously agreed state hash.

An **input delay** SHALL be configurable, so commands are issued for a tick some ticks ahead,
allowing distribution. Changing the delay SHALL be coordinated and deterministic.

A participant missing its deadline SHALL be handled by a **declared policy** — treat as no command,
repeat the previous command, predict, pause the session, substitute an agent, or remove the
participant — and the decision SHALL be authoritative and recorded, so replay reproduces it. A
session that waits on one participant alone SHALL be able to decide that participant's deadline
alone, recording the decision as a frame's closing would.

State hashes SHALL be exchanged periodically at a configured frequency; divergence SHALL be detected
rather than accumulating silently.

#### Scenario: A late participant is handled by policy
- **WHEN** a participant's commands do not arrive by the deadline
- **THEN** the declared policy SHALL apply, and the decision SHALL be recorded so replay reproduces
  it

#### Scenario: One participant is expelled alone
- **WHEN** the next frame waits on one participant past its deadline and on no other
- **THEN** that participant alone SHALL have the declared policy applied and recorded, and every
  other participant SHALL stay in the session

#### Scenario: Divergence is detected, not endured
- **WHEN** two peers' hashes disagree
- **THEN** the disagreement SHALL be detected at the next exchange
