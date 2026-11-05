# Online play: prediction, interpolation and lag compensation

Issue #82's second half: a game's players on one session, each a character controller the engine
moves; the local player **predicted** and **reconciled** with the server; everyone else
**interpolated** a configurable delay behind it; a hitscan shot **lag compensated** to what the
shooter saw; and the Swift API a game hosts, joins and plays through. The transport, replication
and hosts underneath are [the networking guide's](networking.md). The module is
[`src/game_backend/netplay/`](../../src/game_backend/netplay/include/cy/game_backend/netplay.h);
the ABI is 1.19's `net_*`; the sample is
[`samples/15-first-person`](../../samples/15-first-person/README.md#online).

- [Playing the arena online](#playing-the-arena-online)
- [What runs where](#what-runs-where)
- [The Swift API](#the-swift-api)
- [Prediction and reconciliation](#prediction-and-reconciliation)
- [Interpolation](#interpolation)
- [Lag compensation](#lag-compensation)
- [Inputs on the wire](#inputs-on-the-wire)
- [Testing under a bad network](#testing-under-a-bad-network)
- [What it costs](#what-it-costs)
- [Pitfalls](#pitfalls)
- [What is not built](#what-is-not-built)

## Playing the arena online

```sh
just play-fps --host                                        # a window, hosting on UDP 27016
#   fps net host port=27016 key=5c0f…e1a2
just play-fps --join 192.168.1.20:27016 --key 5c0f…e1a2     # another machine's window, joined
just play-fps --join 127.0.0.1:27016 --key-file host.key    # or this machine's, the host started
                                                            # with --key-file host.key
```

`--port <n>` and `--players <2..8>` are the host's. Without `--play` (`cy_sample_first-person
--host`) the run is headless, its hands scripted (`host/online_script.h`): what
`integration.first_person_online` plays. `just capture-play-online` films two windows playing each
other on one machine, each driven by its own input script (`play/online-host.input`,
`play/online-join.input`).

![Two windows: the host has just been shot down by the client](../design/images/first-person-online-duel.png)

The deathmatch is the game's (`game/Online.swift`): a hit is 25 health, a player at none is down for
three seconds — a death for it, a kill for the shooter, an event to everyone — and stands again at
the next spawn. The HUD shows health, the scoreboard, the kill feed and the link.

## What runs where

```
 THE HOST (a listen server: player 1)                 A CLIENT (players 2..8)
 each fixed tick                                      each fixed tick
   the game: the rules on last tick's inputs  ◄────     the game: its player's intent
     Network.input(of:) → hitscan(for:) → damage          Network.submit(input) ───► predicted now,
   the game: its own player's intent                                                sent, kept
     Network.submit(input)                              the session: snapshots heard
   the session's tick                                     own avatar → reconcile, replay
     every player's next input, one step each             everyone else → a frame to draw from
     the capsules recorded (the rewind's history)  ───►   capsules recorded for its own shots
     a snapshot every second tick                       each frame
 each frame: everyone drawn where they are              everyone drawn 100 ms behind, blended
```

Every player's character — the host's own included — is moved by **one function on both ends**,
`NetplaySession::apply_input()`: the stance (the capsule rebuilt to the height the input asks for,
taller only where it fits) and then the controller's move, a jump only from the ground. So a client
that replays the inputs the server applied, from the state the server reported, arrives where the
server did, to the bit.

## The Swift API

```swift
// onCreate — the same on every end, before hosting or joining
fighter = try Components.register(Fighter.self, in: world)
try Network.replicate(fighter, in: world, fields: [.init("health"), .init("kills"),
                                                   .init("ammo", to: .owner)])
// onReady — what the embedder was started to do
switch try Network.launchRequest() {
case .host(let port, let players):
    try Network.host(.init(avatar: entity, maxPlayers: players, height: 1.8, layer: 3,
                           mask: 0b111, interpolationDelay: 0.1, spawns: spawns, port: port))
case .join(let address, let key):
    try Network.join(address, key: key, .init(avatar: entity, height: 1.8, layer: 3, mask: 0b111))
case .offline: break
}
// onFixedUpdate — the intent, every step; a shot, as this screen saw it
try Network.submit(.init(velocity: wish, jumpSpeed: jump ? 5 : 0, height: crouched ? 1.1 : 1.8,
                         aimOrigin: eye, aimDirection: aim, fire: pulled))
if pulled { let hit = try Network.hitscan(range: 120, filter: shots) }
// onFixedUpdate, the host only — the rules
for player in try Network.players {
    if let input = try Network.input(of: player.id), input.fire {
        let hit = try Network.hitscan(for: player.id, range: 120, filter: shots)   // lag compensated
        if hit.kind == .player { /* hurt hit.player, Network.send(kill…), Network.setActive(…) */ }
    }
}
// anywhere
let status = try Network.status            // role, phase, local player, round trip, corrections
for event in try Network.events(from: next) { … }
```

| | ABI 1.19 | Phase |
|---|---|---|
| `Network.launchRequest()` | `net_launch` | any |
| `Network.replicate(_:in:fields:)` — which properties travel, to whom | `net_replicate` | N, before hosting or joining |
| `Network.host`, `Network.join`, `Network.leave` | `net_host`, `net_join`, `net_leave` | N |
| `Network.status` — connection state, local-player identity | `net_status` | any |
| `Network.players` — every player, where this end draws it | `net_players` | any |
| `Network.submit(_:)` — the local player's intent | `net_submit` | F |
| `Network.input(of:)` — what the server applied for a player | `net_input` | F |
| `Network.hitscan(for:range:filter:)` | `net_hitscan` | F |
| `Network.send(_:to:values:)`, `Network.events(from:)` — RPC-style events | `net_send`, `net_events` | any |
| `Network.respawn(_:at:)`, `Network.setActive(_:_:)` | `net_control` | F, the host |

Replicated fields are raw on the wire and on change, to everyone, to the owner, or to everyone but
the owner. The declaration is part of what a join is checked against: a client that declares
another set — or another capsule, tick or snapshot rate — is refused, `Network.Status.refusal ==
.components`, before it receives any state.

## Prediction and reconciliation

`net::ClientPredictor` (`predictor.h`) keeps every input the client issued and the state it
produced, keyed by the input's **sequence**. Each snapshot carries, to its owner only, the last
sequence the server applied for it and the state that produced — position, velocity, ground and
capsule height (`netplay::Avatar`). The client compares its kept state for that sequence:

| Verdict | When | What happens |
|---|---|---|
| Matched | within 10 µm | nothing: the kept inputs after it stand |
| Correct | further apart | the server's state is restored and every later input replayed through the same step |
| Correct (forced) | the server teleported the player (`teleports` moved) | the same, whatever the error |
| Resynchronise | the server acknowledges an input never kept | its state taken whole |

The character is corrected at once; what is **drawn** keeps where the prediction had it and blends
to the corrected place over a fifth of a second (`NetplaySession::local_correction()`, which
`Network.players` adds to the local player's position). A teleport is a snap, as it should look.

## Interpolation

A client draws everyone else from the frames it received — one per snapshot, every remote avatar's
position, aim, height, state and teleport count — at the server tick it has heard of less
`interpolation_delay` (100 ms by default; three snapshot intervals at 60 Hz with a snapshot every
second tick). `net::ServerClock` estimates the server's tick from arrivals: it keeps the freshest
offset, takes an earlier arrival a quarter at a time and a later one a hundredth at a time, and
never moves by more than a tenth of a tick per snapshot, so the moment drawn never jumps. Past the
newest frame the blend carries on for at most four ticks, then holds. A teleport between two frames
is taken from the later frame whole, never blended across the arena.

## Lag compensation

The server records every player's capsule every tick (`net::ProxyHistory`, a second of history).
Each input carries the **view** its client drew — the two snapshot ticks it was blending and the
weight between them, in 1/16384ths — and the server's `hitscan(for:)` rewinds the capsules to
exactly that: `rewind_between(from, to, weight)`, each capsule blended by `blend_proxy()` in
integer micrometres. The client's own `hitscan()` asks its record of the snapshots it drew the same
question with the same integers, so the two answers are the same bits. A view older than the shooter's
round trip, its jitter, the delay and the queue can explain — or than the window — hits nobody and
is counted (`shots_refused`). The world is tested as it is: it does not move.

`kProxyAccuracyNote` applies: a capsule per player, not its limbs.

## Inputs on the wire

An input is 46 bytes: its sequence, the walk, the jump, the height, the aim's origin and angles,
eight buttons, and the view. A client labels it with the server tick it should arrive for — the
tick heard, plus a round trip, two jitters and two ticks (`net::CommandClock`), slewed one tick at a
time and never backwards — and sends it on the **unreliable inputs channel**, again in every later
message until the server acknowledges it, four at most (`ClientHost::submit_input`). The server
keeps a peer's newest sequence and drops repeats; an input every copy of which was lost is counted
missed and the stream goes on. Each player's inputs then wait in a short queue on the server and
are applied **one a tick** — two while more than two wait — so a player whose inputs arrived
bunched still moves one step a tick on everyone's screen.

## Testing under a bad network

| Suite | What |
|---|---|
| `unit.networking_core` | the predictor's bookkeeping, the input clock, the server clock, the interpolator, capsule raycasts, the rewind blend, the proxy history across a player joining |
| `integration.networking_session` | sequenced inputs under 20 % loss, events to one peer and to all |
| `integration.game_backend_netplay` | a listen server and up to seven clients, each its own world and Jolt physics world, on the seeded simulated network; the ABI end to end |
| `unit.abi` | the `net_*` thunks: phases, arguments, `struct_size`, the resimulation drop |
| `integration.swift_package` | `NetworkTests`: the facade's marshalling |
| `integration.first_person_online` | two processes of the sample playing a deathmatch over the loopback |

## What it costs

Measured by `integration.game_backend_netplay` (Development, Linux x86-64, one core; the network
simulated at 100 ms round trip with 20 ms of jitter and 5 % loss):

| | |
|---|---|
| the predicted player against the server, every input, 100 and 200 ms | 0 m: exact; one correction in 896 inputs at 100 ms, for the one input every copy of which was lost |
| after the server held the player for a second and then teleported it | the last 200 inputs exact; drawn feet never moved more than 0.143 m in a frame |
| a remote player at 4 m/s, every frame, 100 and 200 ms | largest frame step 0.083 / 0.100 m (one frame's walk is 0.067 m); no snap over twice it |
| shots that hit on the shooter's screen, 100 and 200 ms | 75 of 75 and 73 of 73 hit the same player on the server, at the same distance to the bit |
| a match played twice from the same seeds | the same server digest every tick |
| **eight players**, all moving: bytes per second one client receives / sends | **15 770 / 21 723** |
| **eight players**: the server's tick (inputs, characters, history, snapshots, transport) | **60 µs mean, 94 µs p95** |

[The film](../design/videos/first-person-online.mp4): two windows on this machine, the host on the
left and the client on the right, each played by its own input script over the loopback.

## Pitfalls

- **Submit every fixed step**, including while down: the input still counts, and a client that
  stops sending stalls its own player on every screen.
- **Do not move the local character yourself online.** The session does — `submit` — and a move
  the server never saw is a misprediction every time.
- **Decide on the server.** `Network.status.isServer`: damage, kills and respawns are the host's;
  a client's `hitscan` is what its screen shows, never what happened.
- **Declare replication the same on every end, before hosting or joining.** Otherwise the join is
  refused by name.
- **The session assumes the server ticks in real time.** A host held to a fixed clock slower than
  real time (`--fixed-clock` while capturing) leaves its clients extrapolating, and their shots
  are refused as older than they can honestly be.

## What is not built

- Prediction of anything but the local player's character: crates are not pushed online, and the
  AI's targets stand aside.
- Player-against-player collision: capsules collide with the world, not with each other, so no
  prediction depends on where another player was.
- Hit boxes finer than a capsule; projectiles; a server browser or matchmaking; NAT traversal.
- Windows and macOS have compiled and tested these suites only in CI; the windows and the
  measurements above ran on Linux with Vulkan.
