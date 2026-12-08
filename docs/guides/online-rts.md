# Playing the RTS online: a lockstep match

The RTS (`samples/13-rts-api`) is a **lockstep** game: its battle is a fixed-point session that
every machine computes bit for bit from the same orders. Playing it online therefore sends orders,
never state. This guide covers how to play a match, how the match works — the relay, the turn
delay, drops and returns, the pause, divergence detection — what a Swift game sees through ABI
1.19's `NetMatch`, and what it costs on the wire.

![A 1v1 on one machine: blue's window on the left, red's on the right, at four moments](../design/images/rts-online.png)

[The video](../design/videos/rts-online.mp4) shows both windows of the match, side by side. Each was
played by its own written hand over the loopback.

## Playing a match

```
cy_sample_rts-api --play --host [--port 27182] [--slots 2|4] [--key-file <file>] [--name <name>]
cy_sample_rts-api --play --join <address[:port]> (--key <hex> | --key-file <file>) [--name <name>]
```

The host prints its address's port and its static public key (`rts online host port=… key=…`),
and writes both to `--key-file` when one is given. A joiner needs the key: `SecureTransport`
authenticates the host to the joiner, and a joiner given the wrong key never connects. On one
machine, `--port 0` and a shared `--key-file` are enough:

```
cy_sample_rts-api --play --host --port 0 --key-file /tmp/rts.key --name Blue
cy_sample_rts-api --play --join 127.0.0.1 --key-file /tmp/rts.key --name Red
```

| In the lobby | |
|---|---|
| R | ready (a joiner) |
| Enter | start, once every seat is filled and ready (the host) |

`--ready` and `--start` do the same from the command line. In a **1v1** the host plays blue and the
joiner red. With **`--slots 4`** (a 2v2) the slots alternate blue, red, blue, red, and each side's
units are dealt between its two players, every other unit. Everything else is the offline
skirmish's controls ([Playing the RTS](../../samples/13-rts-api/README.md#playing-the-rts)), from
the side the match gave you: a joiner's camera starts over red's army looking west, its box and
clicks pick red's units, and the map and its minimap are drawn under red's fog. **P** pauses the
match for everyone, and either player resumes it.

| Flag | |
|---|---|
| `--drop-ai` | a player who drops has their army played by the host's opponent instead of standing idle |
| `--record <file>` | write the match's command log, which `--replay <file>` plays offline to the same digest |
| `--inject-desync <tick>:<unit>` | take one point of health from one unit on THIS machine only: the divergence the hashes find |
| `--ticks <n>` | end once the session has run this many ticks |
| `--paced` | sixty frames a second even with a written hand (`--input`): a capture in real time |

`just capture-rts-online` films the two windows and makes the pictures in this guide.

## How a match works

```
 client ── Turn{through, commands, acks} ──▶ HOST ── Frames{closed ticks, events} ──▶ every client
 client ◀── Probe / Desync report ───────── HOST ◀── Hash{tick, root} ─────────────── every client
```

**A relay, not a mesh.** Every peer sends its turn to the host. A turn is "I will send nothing more
for any tick up to `through`, and here are my commands". The host CLOSES a tick once every
participant's `through` has reached it, and sends the closed tick to everyone, its own peer
included: the commands in slot order, each slot's in the order they arrived. A peer simulates only
closed ticks, so every machine runs one order. That single authority also decides everything a
mesh would have to agree about. Each decision is an **event** at a tick, and every peer meets it
when its simulation reaches that tick:

| Event | Effect |
|---|---|
| `Drop` | a slot gives no command from this tick on |
| `Rejoin` | a returning slot is a participant again from this tick |
| `Pause`, `Resume` | no tick from this one closes until the resume |
| `Delay` | the turn delay from this tick |

**Turns and frames are unreliable and repeated.** Every turn carries every command the host has not
closed yet. Every frames message carries every closed tick and event the client has not
acknowledged. A lost datagram is covered by the next one, a send interval (2 ticks) later. An
earlier version used a reliable ordered channel. A lost datagram there held every later turn
until it was retransmitted, and a minute of match took 62.6 s on two peers and 64.8 s on four at
5 % loss. It now takes 60.1–60.4 s.

**The turn delay follows the round trip.** A command given at local tick `n` runs at tick
`n + delay` on every peer. The host keeps the delay at

```
ceil((worst round trip + 2 × jitter) × 60 Hz) + 2 × send interval + margin
```

within the settings' bounds (4 to 45 ticks). The delay rises at once and falls only after a second
two ticks below. A change is scheduled at a future tick in `replay::LockstepSession`. No peer
issues for a tick it already declared complete, so a shrinking delay holds commands rather than
putting them in the past. **Input delay hiding:** the player's click is answered on the ground in
the frame it is made, and the units move when the tick comes.

**A silent player stalls the others for at most `drop_after_ms` (1.5 s).** The host times only a
participant the next tick is waiting on. A player who is merely waiting for that tick like everyone
else is ahead by the delay. A blocker silent for the deadline is expelled through
`replay::LockstepSession::expel()`, which records the decision. A goodbye drops the player at once.
The dropped player's units stand, or under `--drop-ai` the host's red opponent plays them.

**A dropped player can come back.** Joining with its slot's token (`LockstepMatch::rejoin_token()`)
gets the player the start and every closed tick, reliably. It re-simulates the match, catching up a
quarter of the gap a frame, and is a participant again from a `Rejoin` event placed two seconds past
the frontier.

**A host that leaves ends the match.** There is no host migration. Its clients run every tick it
closed, then end `HostLost`.

## Divergence: detected, then narrowed to a field

Every 30 ticks every peer builds its state into a hierarchical hash
(`cy::net::RecordedStateTree`) and sends the root. For the RTS the tree is the state hash spelled
out by `LockstepSession::describe_state`:

```
lockstep
  session      tick, events, projectiles
  units        unit 0 .. n
    motion     entity, active, x, z, height, vx, vz, heading, polygon
    path       cursor, length, moving
    combat     armed, alive, engaged, chasing, health, cooldown, kills, stance, target, ...
  structures   structure 0 .. n: health
  projectiles  one a projectile in flight
```

The host groups the roots it has for a tick. A peer outside the largest group has diverged. That
peer can be the host itself, when every client agrees with every other client and not with the
host. The host then asks for the diverging tree one node's children at a time and goes down into
the first child whose hash differs. It stops at a field, where both values are known, or at a child
one side lacks. That takes at most seven round trips and a few hundred bytes, whatever the size of
the state. It is the descent `determinism::localise()` performs in one process, and a test holds
the two to the same path. Every peer gets the report:

```
rts desync   slot 1 diverged from slot 0 at tick 120: entity 30, combat (3).health (5): 129 against 130, after 4 probes
```

That line is `--inject-desync 100:30` on the joiner: one point of health taken at tick 100, found at
the next exchange. The match plays on (`DesyncPolicy::Continue`) and the banner says so. With
`Disconnect`, the match ends for everyone.

## Who may order what

A slot plays a team, and a team's armed units are dealt to the team's slots in enlistment order.
`lockstep_order` refuses an order for another slot's unit with `PERMISSION_DENIED`. The host's
filter (`OnlineLockstep::host_filter`) refuses one that was forged past the game, and every peer
then runs nothing of it.

## The Swift API (ABI 1.19)

```swift
guard let match = try NetMatch.status else { return }      // nil: the game is offline
if match.phase == .lobby { try NetMatch.setReady(true) }   // a frame
if match.canStart { try NetMatch.start() }                 // the host
let mine = try NetMatch.owner(of: unit) == match.localSlot // anywhere, a fixed step included
try NetMatch.pause(!match.isPaused)                        // every peer meets it at one tick
if let report = try NetMatch.desync { print(report.componentName, report.fieldName) }
```

A game gives its orders as it does offline, with `Lockstep.order` from a fixed step. With a match
bound, the engine submits each order to the match, and the order runs a turn delay later on every
peer. `NetMatch.slots()` gives the lobby: kinds, teams, names, ready flags, dropped players and
seats the host's AI plays. `status` also carries the delay, the round trip, the frontier, the
traffic and each command's measured wait.

| Entry | Phase | |
|---|---|---|
| `net_match_status` | any | role, phase, end, slot, team, delay, round trip, tick, frontier, traffic, latency |
| `net_match_slot` | any | one slot |
| `net_match_set_ready`, `net_match_start`, `net_match_pause`, `net_match_leave` | none, frame | a person's requests |
| `net_match_desync` | any | the report; NOT_FOUND while there is none |
| `net_match_unit_owner` | any | the slot that may order a unit |

## What it costs

`cy_net_lockstep_bench` plays the RTS's fixed-point battle for a minute on the seeded simulated
network: 10 ms jitter, 5 % loss and 3 % reordering, every peer a scripted commander, every peer on
the RTS host's path. All numbers below are from that tool on Linux x86-64, Development build
(`-O2`):

| peers | round trip | seconds for 60 s of ticks | delay (ticks) | command wait, mean / worst | host B/s | client B/s |
|---:|---:|---:|---:|---:|---:|---:|
| 2 | 50 ms | 60.10 | 13 | 213 / 250 ms | 10 153 | 10 116 |
| 2 | 150 ms | 60.43 | 20 | 331 / 450 ms | 13 158 | 13 159 |
| 2 | 250 ms | 60.20 | 24 | 457 / 617 ms | 15 819 | 15 650 |
| 4 | 50 ms | 60.12 | 14 | 221 / 283 ms | 28 845 | 9 553 |
| 4 | 150 ms | 60.15 | 22 | 350 / 400 ms | 34 066 | 11 431 |
| 4 | 250 ms | 60.27 | 31 | 499 / 617 ms | 40 532 | 13 799 |

Bytes are both directions, from the transport's own counters: sealed packets, headers, tags,
acknowledgements and pings included. Every run ends with every peer in one digest. A client costs
about 10 to 14 KB/s whatever the population. The host relays, so its cost grows with the peers.

On this machine, over the loopback, the two-window match above ran 2 100 ticks in 41.9 s with a
10-tick delay, at 3.4 KB/s each way per peer. Both windows ended in digest `c0db27970c2aa2a9`.

## What is not here

- **No host migration and no resynchronisation online.** A divergence is reported. Sending the
  diverged peer the log again would reproduce a deterministic divergence, not cure it, and the RTS
  session has no state snapshot.
- **Not cross-platform.** The RTS session is integer arithmetic, and its digest agrees on the four
  CI legs. `networking-and-replication` still declines cross-platform lockstep, so a match refuses
  a peer of another platform, architecture or build at the join.
- **No NAT traversal, matchmaking or lobby browser.** A joiner is given the host's address and key.
- **Linux is where it ran.** The match, the sample and the tests ran on Linux x86-64 with Vulkan.
  The Winsock path of `UdpSocket`, Metal and D3D12 compile and run in the macOS and Windows CI legs.
