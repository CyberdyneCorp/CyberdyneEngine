# Design: online play for the RTS

## Where each part lives

| Part | Module | Why there |
|---|---|---|
| `LockstepMatch`, its wire, `RecordedStateTree` and the descent | `src/networking` (layer 4) | A match is transport and protocol; it holds no simulation, so it names no game type, and the dedicated-server link graph is unchanged |
| `LockstepSession::expel()` | `src/replay` | Deadline decisions live where `close_frame()` records them: one record type, one log |
| `LockstepSession::describe_state()`, `inject_fault()` | `src/game_backend/lockstep` | The session's private state, walked by the session; no networking type is named (`LockstepStateVisitor`) |
| `OnlineLockstep`, ABI 1.19's backend | `src/game_backend/net_lockstep` | Above both; a module of its own so `-D CY_NETWORKING=OFF` removes it and nothing else |
| `--host`, `--join`, the side, the lobby | `samples/13-rts-api` | The game decides what a player is; the engine says which units a slot may order |

## A relay, not a mesh

Every peer sends its turn to the host; the host closes a tick when every participant has declared
it, and broadcasts it. One machine therefore orders every tick's commands — slot by slot, each
slot's in the order they arrived — and decides everything a mesh would have to agree about: a drop,
a return, a pause, a delay change. Each is an EVENT at a tick in the frame stream, met by every peer
when its simulation reaches that tick. The price is a client's command crossing twice; the turn
delay pays it.

## The turn delay

`delay = ceil((worst RTT + 2 × jitter) × rate) + 2 × send interval + margin`, clamped to the
settings' bounds, reconsidered every quarter second: raised at once, lowered only after a second of
agreement two ticks below. A change is scheduled at `frontier + 1` in `replay::LockstepSession`
(the one place input delay lives) and sent as an event. The issue tick is `max(sim + delay(sim),
through)`: a command never lands on a tick its issuer already declared complete, so a shrinking delay
holds commands rather than putting them in the past.

A peer runs one tick a frame while it is within the delay and two send intervals of the frontier,
and catches up a quarter of the excess a frame beyond — so a rejoin's re-simulation converges in a
few frames, and a peer that is merely at the delay never runs ahead of real time.

## Unreliable, redundant turns and frames

The first version sent turns and frames on a reliable ordered channel. At 5 % loss a minute of
match took 62.6 s on two peers and 64.8 s on four: a lost datagram held every later turn until it
was retransmitted, a round trip and a timeout later, and the frontier waited. Turns and frames are
now UNRELIABLE and each repeats what the receiver has not acknowledged: a client's turn carries every
command it issued that the host has not closed, and the frontier and event count it holds; the
host's frames carry every closed tick and event the client has not acknowledged. A lost datagram is
covered by the next one, a send interval later. The minute now takes 60.1–60.4 s. The lobby, the
start, a rejoin's catch-up, pauses and the hash protocol stay reliable.

## Who is waited on, and dropped

The host times only participants BLOCKING the next tick — whose declared tick is behind it. A
player waiting for that tick like everyone else is ahead by the delay and is not late. A blocker
silent for `drop_after_ms` is expelled through `replay::LockstepSession::expel()`, which records the
decision with the declared policy: `RemoveParticipant` (its units stand) or `SubstituteAgent` (the
host's game submits for the slot with `submit_as`). A goodbye drops at once.

A dropped player returns by joining with its token. The host sends the start and every closed tick
reliably, schedules a `Rejoin` event `rejoin_lead_ticks` past the frontier, and waits on the slot
from that tick; the returning peer re-simulates the log, catching up, and issues from the tick
before its return. A peer the host dropped while it was still connected asks again with `rejoin()`.

## Detecting and narrowing a divergence

Every `hash_interval` ticks each peer builds its state into a `RecordedStateTree` the match keeps
(the last eight) and publishes the root. The host groups the roots it has for the tick; a peer
outside the largest group — or the host itself, when every client agrees with every other — has
diverged. The host then asks the diverging peer (or, when the host diverged, a peer of the
majority) for one node's children at a time — `(level, id, hash)` and, at a field leaf, the value —
compares them with its own tree in `StateHashTree::compare()`'s order, and goes down into the first
child that differs. A field reached on both sides is the answer; a child one side lacks, or children
that all agree under parents that do not, is a shape mismatch. The descent takes at most
`kHashDepth` round trips. The report — tick, slots, path, names, both hashes and both values — goes
to every peer; `Continue` plays on, `Disconnect` ends the match for everyone.

The RTS's tree is the state hash spelled out (`describe_state`): the clock, each unit's motion, path
and combat state, each structure, each projectile, every leaf a raw integer.

## Ownership

A slot plays a team. A team's armed units are dealt to the team's slots in enlistment order, one
each in turn — a 1v1 slot holds its whole army, a 2v2 slot every other unit. `OnlineLockstep` refuses
an order for another slot's unit at the sender (`PERMISSION_DENIED`), and the host's filter refuses
one that was forged past it.

## The RTS online

`--host` listens on a port, prints its static key and writes key and port to `--key-file`; `--join`
connects with the key. The frame's pacing becomes the match's: `RtsHost::frame` asks a
`TickSource` how many ticks to run — none while the next is not closed, more to catch up — and runs
`feed()` before the session's tick and `after_tick()` after it. The game reads its side from
`NetMatch`: a joiner plays red, its camera over red's army, its box and clicks picking red's units,
its result inverted; the map and the effects are drawn under the side's fog. An order is answered on
the ground the frame it is given, while the units move a turn delay later. P asks the host to pause
every peer. `--record` writes the session's log, which an offline `--replay` reproduces.
